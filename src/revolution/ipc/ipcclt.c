#include "revolution/ipc.h"
#include "revolution/os/OSAddress.h"
#include "revolution/os/OSAlarm.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSContext.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSThread.h"
#include "string.h"

// Client side of the mailbox between the PowerPC and IOS, which runs on the ARM core.

#define REG_PPC_MESSAGE 0
#define REG_PPC_CONTROL 1
#define REG_ARM_MESSAGE 2

#define CONTROL_SEND 0x01
#define CONTROL_ACK 0x02
#define CONTROL_REPLY 0x04
#define CONTROL_NEXT 0x08
#define CONTROL_REPLY_INTERRUPT 0x10
#define CONTROL_ACK_INTERRUPT 0x20
#define CONTROL_INTERRUPTS (CONTROL_ACK_INTERRUPT | CONTROL_REPLY_INTERRUPT)

#define SET_CONTROL(bit) IPCWriteReg(REG_PPC_CONTROL, (IPCReadReg(REG_PPC_CONTROL) & CONTROL_INTERRUPTS) | (bit))

#define ACR_INTERRUPT_CAUSE (0x30 / 4)
#define ACR_INTERRUPT_IPC 0x40000000

#define INTERRUPT_IPC 27
#define INTERRUPT_MASK_IPC 0x10

#define REQUEST_COUNT 32
#define QUEUE_LENGTH 16
#define MAX_PATH 64

#define TO_PHYSICAL(ptr) ((void*)((u32)(ptr)-0x80000000))
#define TO_PHYSICAL_OR_NULL(ptr) ((ptr) ? TO_PHYSICAL(ptr) : 0)
#define TO_CACHED_OR_NULL(ptr) ((ptr) ? OSPhysicalToCached(ptr) : 0)

// The missing outer parentheses are in the original: a comparison after QUEUED() only applies to the second result.
#define QUEUED(written, read) ((written) < (read)) ? (0xFFFFFFFF - (read) + (written) + 1) : ((written) - (read))

typedef enum IPCCommand {
    IPC_OPEN = 1,
    IPC_CLOSE,
    IPC_READ,
    IPC_WRITE,
    IPC_SEEK,
    IPC_IOCTL,
    IPC_IOCTLV
} IPCCommand;

typedef struct IPCOpenArgs {
    u8* path;
    u32 flags;
    u32 uid;
    u16 gid;
} IPCOpenArgs;

typedef struct IPCReadArgs {
    u8* out;
    u32 outSize;
} IPCReadArgs;

typedef struct IPCWriteArgs {
    u8* in;
    u32 inSize;
} IPCWriteArgs;

typedef struct IPCSeekArgs {
    s32 offset;
    u32 whence;
} IPCSeekArgs;

typedef struct IPCIoctlArgs {
    u32 command;
    u8* in;
    u32 inSize;
    u8* out;
    u32 outSize;
} IPCIoctlArgs;

typedef struct IPCIoctlvArgs {
    u32 command;
    u32 inCount;
    u32 outCount;
    IOSIoVector* vectors;
} IPCIoctlvArgs;

// The part IOS reads. In a reply, `fd` holds the command that was answered.
typedef struct IPCMessage {
    u32 command;
    s32 status;
    u32 fd;
    union {
        IPCOpenArgs open;
        IPCReadArgs read;
        IPCWriteArgs write;
        IPCSeekArgs seek;
        IPCIoctlArgs ioctl;
        IPCIoctlvArgs ioctlv;
    } args;
} IPCMessage;

typedef struct IPCRequest {
    IPCMessage message;
    IOSIpcCallback callback __attribute__((aligned(32)));
    void* arg;
    u32 isReboot;
    OSThreadQueue queue;
} IPCRequest;

typedef struct IPCQueue {
    u32 read;
    u32 written;
    u32 readIndex;
    u32 writeIndex;
    IPCMessage* messages[QUEUE_LENGTH];
} IPCQueue;

volatile u32 __ACRRegs[] : 0xCD000000;

static s32 __mailboxAck = 1;
static u32 __relnchFl = 0;
static IPCRequest* __relnchRpc = NULL;
static IPCRequest* __relnchRpcSave = NULL;
static u8 __rpcBuf[OSRoundUp32B(sizeof(IPCRequest))] __attribute__((aligned(32)));
static IPCQueue __responses;
static OSAlarm __timeout_alarm;
static IOSHeapId hid = -1;

u32 strnlen(const u8* str, u32 max) {
    const u8* end = str;

    while (*end && max-- > 0) {
        end++;
    }
    return end - str;
}

static inline IOSError ipcFree(IPCRequest* request) {
    IOSError result = IOS_ERROR_OK;

    iosFree(hid, request);
    return result;
}

static inline void __ipcSendRequest(void) {
    IPCRequest* request;

    if (QUEUED(__responses.written, __responses.read) <= 0) {
        return;
    }
    request = (IPCRequest*)__responses.messages[__responses.readIndex];
    if (request == 0) {
        return;
    }
    if (request->isReboot) {
        __mailboxAck--;
    }

    IPCWriteReg(REG_PPC_MESSAGE, (u32)TO_PHYSICAL(request));
    __responses.readIndex = (__responses.readIndex + 1) % QUEUE_LENGTH;
    __responses.read++;
    __mailboxAck--;
    SET_CONTROL(CONTROL_SEND);
}

static void IpcReplyHandler(__OSInterrupt interrupt, OSContext* context) {
    OSContext exceptionContext;
    IPCMessage* message;
    IPCRequest* request;
    u32 address;

    address = IPCReadReg(REG_ARM_MESSAGE);
    if (!address) {
        return;
    }
    request = OSPhysicalToCached(address);
    SET_CONTROL(CONTROL_REPLY);
    __ACRRegs[ACR_INTERRUPT_CAUSE] = ACR_INTERRUPT_IPC;

    message = &request->message;
    DCInvalidateRange(message, sizeof(*message));

    switch (message->fd) {
    case IPC_READ:
        message->args.read.out = TO_CACHED_OR_NULL(message->args.read.out);
        if (message->status > 0) {
            DCInvalidateRange(message->args.read.out, message->status);
        }
        break;
    case IPC_IOCTL:
        message->args.ioctl.out = TO_CACHED_OR_NULL(message->args.ioctl.out);
        DCInvalidateRange(message->args.ioctl.in, message->args.ioctl.inSize);
        DCInvalidateRange(message->args.ioctl.out, message->args.ioctl.outSize);
        break;
    case IPC_IOCTLV: {
        int i;
        IPCIoctlvArgs* args = &message->args.ioctlv;

        message->args.ioctlv.vectors = TO_CACHED_OR_NULL(message->args.ioctlv.vectors);
        DCInvalidateRange(&args->vectors[0],
                          (message->args.ioctlv.inCount + message->args.ioctlv.outCount) * sizeof(IOSIoVector));
        for (i = 0; i < message->args.ioctlv.inCount + message->args.ioctlv.outCount; i++) {
            args->vectors[i].base = TO_CACHED_OR_NULL(args->vectors[i].base);
            DCInvalidateRange(args->vectors[i].base, args->vectors[i].length);
        }

        if (__relnchFl && __relnchRpcSave == request) {
            __relnchFl = 0;
            if (__mailboxAck < 1) {
                __mailboxAck++;
            }
        }
        break;
    }
    default:
        break;
    }

    if (request->callback) {
        OSClearContext(&exceptionContext);
        OSSetCurrentContext(&exceptionContext);
        request->callback(message->status, request->arg);
        OSClearContext(&exceptionContext);
        OSSetCurrentContext(context);
        ipcFree(request);
    } else {
        OSWakeupThread(&request->queue);
    }

    SET_CONTROL(CONTROL_NEXT);
    IPCiProfReply(message, message->fd);
}

static void IpcAckHandler(__OSInterrupt interrupt, OSContext* context) {
    SET_CONTROL(CONTROL_ACK);
    __ACRRegs[ACR_INTERRUPT_CAUSE] = ACR_INTERRUPT_IPC;

    if (__mailboxAck < 1) {
        __mailboxAck++;
        IPCiProfAck();
    }
    if (__mailboxAck > 0) {
        if (__relnchFl) {
            IPCMessage* message = &__relnchRpc->message;

            message->status = IOS_ERROR_OK;
            __relnchFl = 0;
            OSWakeupThread(&__relnchRpc->queue);
            SET_CONTROL(CONTROL_NEXT);
        }
        __ipcSendRequest();
    }
}

static void IPCInterruptHandler(__OSInterrupt interrupt, OSContext* context) {
    if ((IPCReadReg(REG_PPC_CONTROL) & (CONTROL_REPLY_INTERRUPT | CONTROL_REPLY)) ==
        (CONTROL_REPLY_INTERRUPT | CONTROL_REPLY)) {
        IpcReplyHandler(interrupt, context);
    }
    if ((IPCReadReg(REG_PPC_CONTROL) & (CONTROL_ACK_INTERRUPT | CONTROL_ACK)) ==
        (CONTROL_ACK_INTERRUPT | CONTROL_ACK)) {
        IpcAckHandler(interrupt, context);
    }
}

IOSError IPCCltInit(void) {
    static u32 initialized = FALSE;
    u32 size;
    IOSError result = IOS_ERROR_OK;
    void* low;

    if (initialized) {
        goto out;
    }
    initialized = TRUE;

    IPCInit();
    size = OSRoundUp32B(REQUEST_COUNT * (OSRoundUp32B(sizeof(IPCRequest)) + 64));
    low = IPCGetBufferLo();
    if ((void*)((u8*)low + size) > IPCGetBufferHi()) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto out;
    }
    hid = iosCreateHeap(low, size);
    IPCSetBufferLo((u8*)low + size);

    __OSSetInterruptHandler(INTERRUPT_IPC, IPCInterruptHandler);
    __OSUnmaskInterrupts(INTERRUPT_MASK_IPC);
    IPCWriteReg(REG_PPC_CONTROL, CONTROL_INTERRUPTS | CONTROL_NEXT);
    IPCiProfInit();
    OSCreateAlarm(&__timeout_alarm);

out:
    return result;
}

IOSError IPCCltReInit(void) {
    u32 size;
    IOSError result = IOS_ERROR_OK;
    void* low;

    size = OSRoundUp32B(REQUEST_COUNT * OSRoundUp32B(sizeof(IPCRequest)));
    low = IPCGetBufferLo();
    if ((void*)((u8*)low + size) > IPCGetBufferHi()) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto out;
    }
    hid = iosCreateHeap(low, size);
    IPCSetBufferLo((u8*)low + size);

out:
    return result;
}

static inline IPCRequest* ipcAllocReq(void) {
    IPCRequest* request = NULL;

    request = iosAllocAligned(hid, OSRoundUp32B(sizeof(IPCRequest)), 32);
    return request;
}

static inline IOSError __ipcQueueRequest(IPCMessage* message) {
    IOSError result = IOS_ERROR_OK;

    if (QUEUED(__responses.written, __responses.read) >= QUEUE_LENGTH) {
        result = IOS_ERROR_QFULL;
    } else {
        __responses.messages[__responses.writeIndex] = message;
        __responses.writeIndex = (__responses.writeIndex + 1) % QUEUE_LENGTH;
        __responses.written++;
        IPCiProfQueueReq(message, message->fd);
    }
    return result;
}

static inline IOSError __ios_Open(IPCRequest* request, const char* path, u32 flags) {
    IOSError result = IOS_ERROR_OK;
    IPCMessage* message;

    if (!request) {
        result = IOS_ERROR_INVALID;
        goto out;
    }
    message = &request->message;
    DCFlushRange((void*)path, strnlen((const u8*)path, MAX_PATH) + 1);
    message->args.open.path = TO_PHYSICAL(path);
    message->args.open.flags = flags;

out:
    return result;
}

// Allocates a request. Every IOS_* function calls this, fills in the arguments, then calls __ios_Ipc2.
static inline IOSError __ios_Ipc1(IOSFd fd, u32 command, IOSIpcCallback callback, void* arg, IPCRequest** request) {
    IOSError result = IOS_ERROR_OK;
    IPCMessage* message;

    if (request == 0) {
        result = IOS_ERROR_INVALID;
        goto out;
    }
    *request = ipcAllocReq();
    if (*request == 0) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto out;
    }
    message = &(*request)->message;
    (*request)->callback = callback;
    (*request)->arg = arg;
    (*request)->isReboot = FALSE;
    message->command = command;
    message->fd = fd;

out:
    return result;
}

// Queues the request. Without a callback, sleeps until IOS replies and frees it.
static IOSError __ios_Ipc2(IPCRequest* request, IOSIpcCallback callback) {
    IOSError result = IOS_ERROR_OK;
    BOOL enabled;
    IPCMessage* message;

    if (request == NULL) {
        result = IOS_ERROR_INVALID;
    } else {
        message = &request->message;
        if (!callback) {
            OSInitThreadQueue(&request->queue);
        }
        DCFlushRange(message, sizeof(*message));

        enabled = OSDisableInterrupts();
        result = __ipcQueueRequest(message);
        if (result != IOS_ERROR_OK) {
            OSRestoreInterrupts(enabled);
            if (callback) {
                ipcFree(request);
            }
        } else {
            if (__mailboxAck > 0) {
                __ipcSendRequest();
            }
            if (!callback) {
                OSSleepThread(&request->queue);
            }
            OSRestoreInterrupts(enabled);
            if (!callback) {
                result = message->status;
            }
        }
    }

    if (request && !callback) {
        ipcFree(request);
    }
    return result;
}

IOSError IOS_OpenAsync(const char* path, u32 flags, IOSIpcCallback callback, void* arg) {
    IPCRequest* request;
    IOSError result = __ios_Ipc1(0, IPC_OPEN, callback, arg, &request);

    if (result == IOS_ERROR_OK) {
        result = __ios_Open(request, path, flags);
        if (result == IOS_ERROR_OK) {
            result = __ios_Ipc2(request, callback);
        }
    }
    return result;
}

IOSFd IOS_Open(const char* path, u32 flags) {
    IPCRequest* request;
    IOSError result = __ios_Ipc1(0, IPC_OPEN, NULL, NULL, &request);

    if (result == IOS_ERROR_OK) {
        result = __ios_Open(request, path, flags);
        if (result == IOS_ERROR_OK) {
            result = __ios_Ipc2(request, NULL);
        }
    }
    return result;
}

IOSError IOS_CloseAsync(IOSFd fd, IOSIpcCallback callback, void* arg) {
    IPCRequest* request;
    IOSError result = __ios_Ipc1(fd, IPC_CLOSE, callback, arg, &request);

    if (result == IOS_ERROR_OK) {
        result = __ios_Ipc2(request, callback);
    }
    return result;
}

IOSError IOS_Close(IOSFd fd) {
    IPCRequest* request;
    IOSError result = __ios_Ipc1(fd, IPC_CLOSE, NULL, NULL, &request);

    if (result == IOS_ERROR_OK) {
        result = __ios_Ipc2(request, NULL);
    }
    return result;
}

static IOSError __ios_Read(IPCRequest* request, void* buf, u32 length) {
    IOSError result = IOS_ERROR_OK;
    IPCMessage* message;

    if (!request) {
        result = IOS_ERROR_INVALID;
        goto out;
    }
    message = &request->message;
    DCInvalidateRange(buf, length);
    message->args.read.out = TO_PHYSICAL_OR_NULL(buf);
    message->args.read.outSize = length;

out:
    return result;
}

IOSError IOS_ReadAsync(IOSFd fd, void* buf, u32 length, IOSIpcCallback callback, void* arg) {
    IPCRequest* request;
    IOSError result = __ios_Ipc1(fd, IPC_READ, callback, arg, &request);

    if (result == IOS_ERROR_OK) {
        result = __ios_Read(request, buf, length);
        if (result == IOS_ERROR_OK) {
            result = __ios_Ipc2(request, callback);
        }
    }
    return result;
}

IOSError IOS_Read(IOSFd fd, void* buf, u32 length) {
    IPCRequest* request;
    IOSError result = __ios_Ipc1(fd, IPC_READ, NULL, NULL, &request);

    if (result == IOS_ERROR_OK) {
        result = __ios_Read(request, buf, length);
        if (result == IOS_ERROR_OK) {
            result = __ios_Ipc2(request, NULL);
        }
    }
    return result;
}

static IOSError __ios_Write(IPCRequest* request, void* buf, u32 length) {
    IOSError result = IOS_ERROR_OK;
    IPCMessage* message;

    if (!request) {
        result = IOS_ERROR_INVALID;
        goto out;
    }
    message = &request->message;
    message->args.write.in = TO_PHYSICAL_OR_NULL(buf);
    message->args.write.inSize = length;
    DCFlushRange(buf, length);

out:
    return result;
}

IOSError IOS_WriteAsync(IOSFd fd, void* buf, u32 length, IOSIpcCallback callback, void* arg) {
    IPCRequest* request;
    IOSError result = __ios_Ipc1(fd, IPC_WRITE, callback, arg, &request);

    if (result == IOS_ERROR_OK) {
        result = __ios_Write(request, buf, length);
        if (result == IOS_ERROR_OK) {
            result = __ios_Ipc2(request, callback);
        }
    }
    return result;
}

IOSError IOS_Write(IOSFd fd, void* buf, u32 length) {
    IPCRequest* request;
    IOSError result = __ios_Ipc1(fd, IPC_WRITE, NULL, NULL, &request);

    if (result == IOS_ERROR_OK) {
        result = __ios_Write(request, buf, length);
        if (result == IOS_ERROR_OK) {
            result = __ios_Ipc2(request, NULL);
        }
    }
    return result;
}

static IOSError __ios_Seek(IPCRequest* request, s32 offset, u32 whence) {
    IOSError result = IOS_ERROR_OK;
    IPCMessage* message;

    if (!request) {
        result = IOS_ERROR_INVALID;
        goto out;
    }
    message = &request->message;
    message->args.seek.offset = offset;
    message->args.seek.whence = whence;

out:
    return result;
}

IOSError IOS_SeekAsync(IOSFd fd, s32 offset, u32 whence, IOSIpcCallback callback, void* arg) {
    IPCRequest* request;
    IOSError result = __ios_Ipc1(fd, IPC_SEEK, callback, arg, &request);

    if (result == IOS_ERROR_OK) {
        result = __ios_Seek(request, offset, whence);
        if (result == IOS_ERROR_OK) {
            result = __ios_Ipc2(request, callback);
        }
    }
    return result;
}

IOSError IOS_Seek(IOSFd fd, s32 offset, u32 whence) {
    IPCRequest* request;
    IOSError result = __ios_Ipc1(fd, IPC_SEEK, NULL, NULL, &request);

    if (result == IOS_ERROR_OK) {
        result = __ios_Seek(request, offset, whence);
        if (result == IOS_ERROR_OK) {
            result = __ios_Ipc2(request, NULL);
        }
    }
    return result;
}

static IOSError __ios_Ioctl(IPCRequest* request, s32 command, void* in, u32 inSize, void* out, u32 outSize) {
    IOSError result = IOS_ERROR_OK;
    IPCMessage* message;

    if (!request) {
        result = IOS_ERROR_INVALID;
        goto out;
    }
    message = &request->message;
    message->args.ioctl.command = command;
    message->args.ioctl.out = TO_PHYSICAL_OR_NULL(out);
    message->args.ioctl.outSize = outSize;
    message->args.ioctl.in = TO_PHYSICAL_OR_NULL(in);
    message->args.ioctl.inSize = inSize;
    DCFlushRange(in, inSize);
    DCFlushRange(out, outSize);

out:
    return result;
}

IOSError IOS_IoctlAsync(IOSFd fd, s32 command, void* in, u32 inSize, void* out, u32 outSize, IOSIpcCallback callback,
                        void* arg) {
    IPCRequest* request;
    IOSError result = __ios_Ipc1(fd, IPC_IOCTL, callback, arg, &request);

    if (result == IOS_ERROR_OK) {
        result = __ios_Ioctl(request, command, in, inSize, out, outSize);
        if (result == IOS_ERROR_OK) {
            result = __ios_Ipc2(request, callback);
        }
    }
    return result;
}

IOSError IOS_Ioctl(IOSFd fd, s32 command, void* in, u32 inSize, void* out, u32 outSize) {
    IPCRequest* request;
    IOSError result = __ios_Ipc1(fd, IPC_IOCTL, NULL, NULL, &request);

    if (result == IOS_ERROR_OK) {
        result = __ios_Ioctl(request, command, in, inSize, out, outSize);
        if (result == IOS_ERROR_OK) {
            result = __ios_Ipc2(request, NULL);
        }
    }
    return result;
}

static IOSError __ios_Ioctlv(IPCRequest* request, s32 command, u32 inCount, u32 outCount, IOSIoVector* vectors) {
    IOSError result = IOS_ERROR_OK;
    IPCMessage* message;
    IPCIoctlvArgs* args;
    u32 i, first;

    if (!request) {
        result = IOS_ERROR_INVALID;
        goto out;
    }
    message = &request->message;
    message->args.ioctlv.command = command;
    message->args.ioctlv.inCount = inCount;
    message->args.ioctlv.outCount = outCount;
    message->args.ioctlv.vectors = vectors;

    args = &message->args.ioctlv;
    for (i = 0, first = args->inCount; i < message->args.ioctlv.outCount; i++) {
        DCFlushRange(args->vectors[first + i].base, args->vectors[first + i].length);
        args->vectors[first + i].base = TO_PHYSICAL_OR_NULL(args->vectors[first + i].base);
    }
    for (i = 0; i < message->args.ioctlv.inCount; i++) {
        DCFlushRange(args->vectors[i].base, args->vectors[i].length);
        args->vectors[i].base = TO_PHYSICAL_OR_NULL(args->vectors[i].base);
    }
    DCFlushRange(&args->vectors[0], (args->inCount + args->outCount) * sizeof(IOSIoVector));
    message->args.ioctlv.vectors = TO_PHYSICAL_OR_NULL(vectors);

out:
    return result;
}

IOSError IOS_IoctlvAsync(IOSFd fd, s32 command, u32 inCount, u32 outCount, IOSIoVector* vectors,
                         IOSIpcCallback callback, void* arg) {
    IPCRequest* request;
    IOSError result = __ios_Ipc1(fd, IPC_IOCTLV, callback, arg, &request);

    if (result == IOS_ERROR_OK) {
        result = __ios_Ioctlv(request, command, inCount, outCount, vectors);
        if (result == IOS_ERROR_OK) {
            result = __ios_Ipc2(request, callback);
        }
    }
    return result;
}

IOSError IOS_Ioctlv(IOSFd fd, s32 command, u32 inCount, u32 outCount, IOSIoVector* vectors) {
    IPCRequest* request;
    IOSError result = __ios_Ipc1(fd, IPC_IOCTLV, NULL, NULL, &request);

    if (result == IOS_ERROR_OK) {
        result = __ios_Ioctlv(request, command, inCount, outCount, vectors);
        if (result == IOS_ERROR_OK) {
            result = __ios_Ipc2(request, NULL);
        }
    }
    return result;
}

// For commands that restart IOS: the reply may never come, so the acknowledgement also wakes the caller.
IOSError IOS_IoctlvReboot(IOSFd fd, s32 command, u32 inCount, u32 outCount, IOSIoVector* vectors) {
    IPCRequest* request;
    IOSError result = IOS_ERROR_OK;
    BOOL enabled;
    IPCMessage* message;

    enabled = OSDisableInterrupts();
    if (__relnchFl) {
        OSRestoreInterrupts(enabled);
        result = IOS_ERROR_NOTREADY;
        goto out;
    }
    __relnchFl = 1;
    OSRestoreInterrupts(enabled);

    result = __ios_Ipc1(fd, IPC_IOCTLV, NULL, NULL, &request);
    if (result != IOS_ERROR_OK) {
        goto done;
    }
    __relnchRpcSave = request;
    request->isReboot = TRUE;
    result = __ios_Ioctlv(request, command, inCount, outCount, vectors);
    if (result != IOS_ERROR_OK) {
        goto done;
    }

    memcpy(&__rpcBuf, request, sizeof(IPCRequest));
    __relnchRpc = (IPCRequest*)&__rpcBuf;
    message = &request->message;
    OSInitThreadQueue(&__relnchRpc->queue);
    DCFlushRange(message, sizeof(*message));

    enabled = OSDisableInterrupts();
    result = __ipcQueueRequest(message);
    if (result != IOS_ERROR_OK) {
        OSRestoreInterrupts(enabled);
        goto done;
    }
    if (__mailboxAck > 0) {
        __ipcSendRequest();
    }
    OSSleepThread(&__relnchRpc->queue);
    OSRestoreInterrupts(enabled);
    result = __relnchRpc->message.status;

done:
    __relnchFl = 0;
    __relnchRpcSave = NULL;
    if (request && result != IOS_ERROR_OK) {
        ipcFree(request);
    }

out:
    return result;
}
