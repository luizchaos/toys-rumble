/*
 * Drive commands, sent to the DI module of IOS as ioctls of /dev/di. Every
 * command takes the next of four command buffers and callback contexts.
 */
#include "revolution/dvd.h"
#include "revolution/ios.h"
#include "revolution/os/OSError.h"
#include "string.h"

#define COMMAND_COUNT 4
#define CONTEXT_COUNT 4
#define CONTEXT_MAGIC 0xFEEBDAED

#define H3_HASH_SIZE 0x18000
#define SECTOR_SIZE 2048

#define DI_INQUIRY 0x12
#define DI_READ_DISK_ID 0x70
#define DI_READ 0x71
#define DI_WAIT_COVER_CLOSE 0x79
#define DI_GET_COVER_REGISTER 0x7A
#define DI_NOTIFY_RESET 0x7E
#define DI_READ_DVD_PHYSICAL 0x80
#define DI_READ_DVD_COPYRIGHT 0x81
#define DI_READ_DVD_DISC_KEY 0x82
#define DI_CLEAR_COVER_INTERRUPT 0x86
#define DI_GET_COVER_STATUS 0x88
#define DI_RESET 0x8A
#define DI_OPEN_PARTITION 0x8B
#define DI_CLOSE_PARTITION 0x8C
#define DI_UNENCRYPTED_READ 0x8D
#define DI_ENABLE_DVD_VIDEO 0x8E
#define DI_GET_NO_DISC_OPEN_PARTITION_PARAMS 0x90
#define DI_NO_DISC_OPEN_PARTITION 0x91
#define DI_GET_NO_DISC_BUFFER_SIZES 0x92
#define DI_OPEN_PARTITION_WITH_TMD_AND_TICKET 0x93
#define DI_OPEN_PARTITION_WITH_TMD_AND_TICKET_VIEW 0x94
#define DI_GET_STATUS_REGISTER 0x95
#define DI_GET_CONTROL_REGISTER 0x96
#define DI_REPORT_KEY 0xA4
#define DI_SEEK 0xAB
#define DI_READ_DVD 0xD0
#define DI_READ_DVD_CONFIG 0xD1
#define DI_STOP_LASER 0xD2
#define DI_OFFSET 0xD9
#define DI_READ_DISK_BCA 0xDA
#define DI_REQUEST_DISC_STATUS 0xDB
#define DI_REQUEST_RETRY_NUMBER 0xDC
#define DI_SET_MAXIMUM_ROTATION 0xDD
#define DI_SER_MEAS_CONTROL 0xDF
#define DI_REQUEST_ERROR 0xE0
#define DI_STOP_MOTOR 0xE3
#define DI_AUDIO_BUFFER_CONFIG 0xE4

#define IS_ALIGNED(address) (((u32)(address) & 0x1F) == 0)

#define RETURN_RESULT(label)                                                                                           \
    if (error != IOS_ERROR_OK) {                                                                                       \
        OSReport("@@@ " #label " returned error: %d\n", error);                                                        \
        context->inUse = false;                                                                                        \
        return false;                                                                                                  \
    }                                                                                                                  \
    return true

#define RETURN_RESULT_FUNCTION(call)                                                                                   \
    if (error != IOS_ERROR_OK) {                                                                                       \
        OSReport("@@@ (%s) " #call " returned error: %d\n", __FUNCTION__, error);                                      \
        context->inUse = false;                                                                                        \
        return false;                                                                                                  \
    }                                                                                                                  \
    return true

typedef struct DICommand {
    u8 command;
    u8 padding0[3];
    u32 args[5];
    u32 padding1[2];
} DICommand;

typedef struct DIRegisters {
    u32 immediate;
    u32 cover;
    u32 padding[6];
} DIRegisters;

typedef enum CallbackType {
    CALLBACK_NONE,
    CALLBACK_TRANSACTION,
    CALLBACK_COVER
} CallbackType;

typedef struct DVDContext {
    DVDLowCallback callback;
    CallbackType type;
    bool inUse;
    u32 magic;
    u32 number;
    u32 padding[3];
} DVDContext;

s32 IPCCltInit(void);
void* IPCGetBufferLo(void);
void* IPCGetBufferHi(void);
void IPCSetBufferLo(void* lo);

static volatile bool requestInProgress = false;
static bool breakRequested;
static bool callbackInProgress = false;
IOSFd DiFD = -1;
static int freeCommandBuf = 0;
static int freeDvdContext = 0;
static bool dvdContextsInited = false;
static bool DVDLowInitCalled = false;
static DICommand* diCommand;
static char* pathBuf;
static u32 readLength;
static u32 spinUpValue;

static DVDContext dvdContexts[CONTEXT_COUNT] __attribute__((aligned(32)));
static DIRegisters diRegValCache __attribute__((aligned(32)));
static u32 registerBuf[8] __attribute__((aligned(32)));
static u32 coverRegister[8] __attribute__((aligned(32)));
static u32 coverStatus[8] __attribute__((aligned(32)));
static u32 statusRegister[8] __attribute__((aligned(32)));
static u32 controlRegister[8] __attribute__((aligned(32)));
static s32 lastTicketError[8] __attribute__((aligned(32)));
static IOSIoVector ioVectors[10] __attribute__((aligned(32)));

static void* ddrAllocAligned32(const int size) {
    void *low, *high;

    if ((size & 0x1F) != 0) {
        return NULL;
    }

    low = IPCGetBufferLo();
    high = IPCGetBufferHi();
    if (((u32)low & 0x1F) != 0) {
        // Meant to round up, but the mask is wrong
        low = (void*)(((u32)low + 31) & 0x1F);
    }
    if ((u32)low + size > (u32)high) {
        OSReport("(ddrAllocAligned32) Not enough space to allocate %d bytes\n", size);
    }
    IPCSetBufferLo((void*)((u32)low + size));
    return low;
}

static bool AllocateStructures(void) {
    if ((diCommand = ddrAllocAligned32(sizeof(DICommand) * COMMAND_COUNT)) == 0) {
        OSReport("Allocation of diCommand blocks failed\n");
        return false;
    }
    if ((pathBuf = ddrAllocAligned32(32)) == 0) {
        OSReport("Allocation of pathBuf failed\n");
        return false;
    }
    return true;
}

void InitContexts(void) {
    u32 i;

    for (i = 0; i < CONTEXT_COUNT; i++) {
        dvdContexts[i].callback = NULL;
        dvdContexts[i].type = CALLBACK_NONE;
        dvdContexts[i].inUse = false;
        dvdContexts[i].magic = CONTEXT_MAGIC;
        dvdContexts[i].number = i;
    }
    freeDvdContext = 0;
}

static inline DVDContext* NewContext(const DVDLowCallback callback, const CallbackType type) {
    int index;
    bool inUse = dvdContexts[freeDvdContext].inUse != 0;

    if (inUse == true) {
        OSReport("(newContext) ERROR: freeDvdContext.inUse (#%d) is true\n", freeDvdContext);
        OSReport("(newContext) Now spinning in infinite loop\n");
        while (1) {
        }
    }
    if (dvdContexts[freeDvdContext].magic != CONTEXT_MAGIC) {
        OSReport("(newContext) Something overwrote the context magic - spinning \n");
        while (1) {
        }
    }

    dvdContexts[freeDvdContext].callback = callback;
    dvdContexts[freeDvdContext].type = type;
    dvdContexts[freeDvdContext].inUse = true;
    index = freeDvdContext;
    freeDvdContext++;
    if (freeDvdContext >= CONTEXT_COUNT) {
        freeDvdContext = 0;
    }
    return dvdContexts + index;
}

static inline void NextCommandBuf(int* index) {
    (*index)++;
    if (*index >= COMMAND_COUNT) {
        *index = 0;
    }
}

static IOSError doTransactionCallback(IOSError result, void* arg) {
    DVDContext* context = arg;

    if (context->magic != CONTEXT_MAGIC) {
        OSReport("(doTransactionCallback) Error - context mangled!\n");
        context->magic = CONTEXT_MAGIC;
        goto out;
    }

    requestInProgress = false;
    if (context->callback) {
        int intType;

        callbackInProgress = true;
        intType = result;
        if (breakRequested == true) {
            breakRequested = false;
            intType |= DVD_LOW_INT_BREAK;
        }
        if (intType & DVD_LOW_INT_TC) {
            readLength = 0;
        }
        context->callback((u32)intType);
        callbackInProgress = false;
    }

out:
    context->inUse = false;
    return IOS_ERROR_OK;
}

static IOSError doCoverCallback(IOSError result, void* arg) {
    DVDContext* context;

    requestInProgress = false;
    context = (DVDContext*)arg;
    if (context->magic != CONTEXT_MAGIC) {
        OSReport("(doCoverCallback) Error - context mangled!\n");
        context->magic = CONTEXT_MAGIC;
        goto out;
    }

    if (context->callback) {
        s32 intType;

        callbackInProgress = true;
        intType = result;
        if (breakRequested == true) {
            breakRequested = false;
            intType |= DVD_LOW_INT_BREAK;
        }
        context->callback((u32)intType);
        callbackInProgress = false;
    }

out:
    context->inUse = false;
    return IOS_ERROR_OK;
}

IOSError doPrepareCoverRegisterCallback(IOSError result, void* arg) {
    DVDContext* context;

    requestInProgress = false;
    diRegValCache.cover = registerBuf[0];
    context = (DVDContext*)arg;
    if (context->magic != CONTEXT_MAGIC) {
        OSReport("(doTransactionCallback) Error - context mangled!\n");
        context->magic = CONTEXT_MAGIC;
    } else {
        if (context->callback) {
            callbackInProgress = true;
            if (breakRequested == true) {
                breakRequested = false;
                result |= DVD_LOW_INT_BREAK;
            }
            context->callback(result);
            callbackInProgress = false;
        }
    }
    context->inUse = false;
    return IOS_ERROR_OK;
}

bool DVDLowFinalize(void) {
    IOSError error = IOS_Close(DiFD);

    if (error != IOS_ERROR_OK) {
        OSReport("(DVDLowFinish) Error: IOS_Close failed\n");
        return false;
    }
    DVDLowInitCalled = false;
    return true;
}

bool DVDLowInit(void) {
    IOSError error;

    if (DVDLowInitCalled == false) {
        DVDLowInitCalled = true;
        error = IPCCltInit();
        if (error != IOS_ERROR_OK) {
            OSReport("IPCCltInit returned error: %d\n", error);
            return false;
        }
        if (AllocateStructures() == false) {
            return false;
        }
        if (dvdContextsInited == false) {
            InitContexts();
            dvdContextsInited = true;
        }
    }

    strncpy(pathBuf, "/dev/di", 32);
    DiFD = IOS_Open(pathBuf, IOS_OPEN_NONE);
    if (DiFD >= 0) {
        return true;
    } else {
        switch (DiFD) {
            case IOS_ERROR_NOEXISTS:
                OSReport("(DVDLowInit) Error: IOS_Open failed - pathname '/dev/di' does not exist\n");
                return false;
            case IOS_ERROR_ACCESS:
                OSReport("(DVDLowInit) Error: IOS_Open failed - calling thread lacks permission\n");
                return false;
            case IOS_ERROR_MAX:
                OSReport("(DVDLowInit) Error: IOS_Open failed - connection limit has been reached\n");
                return false;
            default:
                OSReport("(DVDLowInit) IOS_Open failed, errorcode = %d\n", DiFD);
                return false;
        }
    }
}

bool DVDLowReadDiskID(DVDDiskID* id, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    if (!id) {
        OSReport("@@@@@@ WARNING - Calling DVDLowReadDiskId with NULL ptr\n");
    }
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_READ_DISK_ID;
    error = IOS_IoctlAsync(DiFD, DI_READ_DISK_ID, &diCommand[freeCommandBuf], sizeof(DICommand), id, sizeof(DVDDiskID),
                           doTransactionCallback, context);
    RETURN_RESULT((DVDLowReadDiskID) IOS_IoctlAsync);
}

bool DVDLowOpenPartition(const u32 offset, const ESTicket* const ticket, const u32 certificateSize,
                         const u8* const certificates, ESTitleMeta* tmd, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    if (ticket && !IS_ALIGNED(ticket)) {
        OSReport("(DVDLowOpenPartition) eTicket memory is unaligned\n");
        return false;
    }
    if (certificates && !IS_ALIGNED(certificates)) {
        OSReport("(DVDLowOpenPartition) certificates memory is unaligned\n");
        return false;
    }
    if (tmd && !IS_ALIGNED(tmd)) {
        OSReport("(DVDLowOpenPartition) certificates memory is unaligned\n");
        return false;
    }

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_OPEN_PARTITION;
    diCommand[freeCommandBuf].args[0] = offset;

    ioVectors[0].base = (u8*)&diCommand[freeCommandBuf];
    ioVectors[0].length = sizeof(DICommand);
    ioVectors[1].base = (u8*)ticket;
    if (!ticket) {
        ioVectors[1].length = 0;
    } else {
        ioVectors[1].length = sizeof(ESTicket);
    }
    ioVectors[2].base = (u8*)certificates;
    if (!certificates) {
        ioVectors[2].length = 0;
    } else {
        ioVectors[2].length = certificateSize;
    }
    ioVectors[3].base = (u8*)tmd;
    ioVectors[3].length = sizeof(ESTitleMeta);
    ioVectors[4].base = (u8*)&lastTicketError[0];
    ioVectors[4].length = sizeof(lastTicketError);

    error = IOS_IoctlvAsync(DiFD, DI_OPEN_PARTITION, 3, 2, ioVectors, doTransactionCallback, context);
    RETURN_RESULT((DVDLowOpenPartition) IOS_IoctlvAsync);
}

bool DVDLowOpenPartitionWithTmdAndTicket(const u32 offset, const ESTicket* const ticket, const u32 tmdSize,
                                         const ESTitleMeta* const tmd, const u32 certificateSize,
                                         const u8* const certificates, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    if (ticket && !IS_ALIGNED(ticket)) {
        OSReport("(%s) eTicket memory is unaligned\n", __FUNCTION__);
        return false;
    }
    if (certificates && !IS_ALIGNED(certificates)) {
        return false;
    }
    if (!tmd) {
        OSReport("(%s) tmd parameter cannot be NULL\n", __FUNCTION__);
        return false;
    } else if (!IS_ALIGNED(tmd)) {
        OSReport("(%s) tmd memory is unaligned\n", __FUNCTION__);
        return false;
    }
    if (!ticket) {
        OSReport("(%s) eTicket parameter cannot be NULL\n", __FUNCTION__);
        return false;
    } else if (!IS_ALIGNED(ticket)) {
        OSReport("(%s) eTicket memory is unaligned\n", __FUNCTION__);
        return false;
    }

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_OPEN_PARTITION_WITH_TMD_AND_TICKET;
    diCommand[freeCommandBuf].args[0] = offset;

    ioVectors[0].base = (u8*)&diCommand[freeCommandBuf];
    ioVectors[0].length = sizeof(DICommand);
    ioVectors[1].base = (u8*)ticket;
    ioVectors[1].length = sizeof(ESTicket);
    ioVectors[2].base = (u8*)tmd;
    ioVectors[2].length = tmdSize;
    ioVectors[3].base = (u8*)certificates;
    if (!certificates) {
        ioVectors[3].length = 0;
    } else {
        ioVectors[3].length = certificateSize;
    }
    ioVectors[4].base = (u8*)&lastTicketError[0];
    ioVectors[4].length = sizeof(lastTicketError);

    error = IOS_IoctlvAsync(DiFD, DI_OPEN_PARTITION_WITH_TMD_AND_TICKET, 4, 1, ioVectors, doTransactionCallback,
                            context);
    RETURN_RESULT((DVDLowOpenPartition) IOS_IoctlvAsync);
}

bool DVDLowOpenPartitionWithTmdAndTicketView(const u32 offset, const ESTicketView* const view, const u32 tmdSize,
                                             const ESTitleMeta* const tmd, const u32 certificateSize,
                                             const u8* const certificates, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    if (certificates && !IS_ALIGNED(certificates)) {
        return false;
    }
    if (!tmd) {
        OSReport("(%s) tmd parameter cannot be NULL\n", __FUNCTION__);
        return false;
    } else if (!IS_ALIGNED(tmd)) {
        OSReport("(%s) tmd memory is unaligned\n", __FUNCTION__);
        return false;
    }
    if (!view) {
        OSReport("(%s) eTicketView parameter cannot be NULL\n", __FUNCTION__);
        return false;
    } else if (!IS_ALIGNED(view)) {
        OSReport("(%s) eTicketView memory is unaligned\n", __FUNCTION__);
        return false;
    }

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_OPEN_PARTITION_WITH_TMD_AND_TICKET_VIEW;
    diCommand[freeCommandBuf].args[0] = offset;

    ioVectors[0].base = (u8*)&diCommand[freeCommandBuf];
    ioVectors[0].length = sizeof(DICommand);
    ioVectors[1].base = (u8*)view;
    ioVectors[1].length = sizeof(ESTicketView);
    ioVectors[2].base = (u8*)tmd;
    ioVectors[2].length = tmdSize;
    ioVectors[3].base = (u8*)certificates;
    if (!certificates) {
        ioVectors[3].length = 0;
    } else {
        ioVectors[3].length = certificateSize;
    }
    ioVectors[4].base = (u8*)&lastTicketError[0];
    ioVectors[4].length = sizeof(lastTicketError);

    error = IOS_IoctlvAsync(DiFD, DI_OPEN_PARTITION_WITH_TMD_AND_TICKET_VIEW, 4, 1, ioVectors, doTransactionCallback,
                            context);
    RETURN_RESULT((DVDLowOpenPartition) IOS_IoctlvAsync);
}

bool DVDLowGetNoDiscBufferSizes(const u32 offset, u32* tmdSize, u32* certificateSize, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    if (!tmdSize || !certificateSize) {
        OSReport("(%s) Error: NULL pointer argument\n", __FUNCTION__);
        return false;
    }
    if (!IS_ALIGNED(tmdSize)) {
        OSReport("(%s) numTmdBytes memory is unaligned\n", __FUNCTION__);
        return false;
    }
    if (!IS_ALIGNED(certificateSize)) {
        OSReport("(%s) certificates memory is unaligned\n", __FUNCTION__);
        return false;
    }

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_GET_NO_DISC_BUFFER_SIZES;
    diCommand[freeCommandBuf].args[0] = offset;

    ioVectors[0].base = (u8*)&diCommand[freeCommandBuf];
    ioVectors[0].length = sizeof(DICommand);
    ioVectors[1].base = (u8*)tmdSize;
    ioVectors[1].length = sizeof(u32);
    ioVectors[2].base = (u8*)certificateSize;
    ioVectors[2].length = sizeof(u32);

    error = IOS_IoctlvAsync(DiFD, DI_GET_NO_DISC_BUFFER_SIZES, 1, 2, ioVectors, doTransactionCallback, context);
    RETURN_RESULT_FUNCTION(IOS_IoctlvAsync);
}

bool DVDLowGetNoDiscOpenPartitionParams(const u32 offset, ESTicket* ticket, u32* tmdSize, ESTitleMeta* tmd,
                                        u32* certificateSize, u8* certificates, u32* dataOffset, u8* h3Hash,
                                        DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    if (!ticket || !tmdSize || !tmd || !certificateSize || !certificates ||
        !dataOffset || !h3Hash) {
        OSReport("(%s) Error: NULL pointer argument\n", __FUNCTION__);
        return false;
    }
    if (!IS_ALIGNED(ticket) || !IS_ALIGNED(tmdSize) || !IS_ALIGNED(tmd) || !IS_ALIGNED(certificateSize) ||
        !IS_ALIGNED(certificates) || !IS_ALIGNED(dataOffset) || !IS_ALIGNED(h3Hash)) {
        OSReport("(%s) pointer argument is unaligned\n", __FUNCTION__);
        return false;
    }

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_GET_NO_DISC_OPEN_PARTITION_PARAMS;
    diCommand[freeCommandBuf].args[0] = offset;

    ioVectors[0].base = (u8*)&diCommand[freeCommandBuf];
    ioVectors[0].length = sizeof(DICommand);
    ioVectors[1].base = (u8*)tmdSize;
    ioVectors[1].length = sizeof(u32);
    ioVectors[2].base = (u8*)certificateSize;
    ioVectors[2].length = sizeof(u32);
    ioVectors[3].base = (u8*)ticket;
    ioVectors[3].length = sizeof(ESTicket);
    ioVectors[4].base = (u8*)tmdSize;
    ioVectors[4].length = sizeof(u32);
    ioVectors[5].base = (u8*)tmd;
    ioVectors[5].length = *tmdSize;
    ioVectors[6].base = (u8*)certificateSize;
    ioVectors[6].length = sizeof(u32);
    ioVectors[7].base = (u8*)certificates;
    ioVectors[7].length = *certificateSize;
    ioVectors[8].base = (u8*)dataOffset;
    ioVectors[8].length = sizeof(u32);
    ioVectors[9].base = (u8*)h3Hash;
    ioVectors[9].length = H3_HASH_SIZE;

    error = IOS_IoctlvAsync(DiFD, DI_GET_NO_DISC_OPEN_PARTITION_PARAMS, 3, 7, ioVectors, doTransactionCallback,
                            context);
    RETURN_RESULT_FUNCTION(IOS_IoctlvAsync);
}

bool DVDLowNoDiscOpenPartition(const ESTicket* const ticket, const u32 tmdSize, const ESTitleMeta* const tmd,
                               const u32 certificateSize, const u8* const certificates, const u32 dataOffset,
                               const u8* const h3Hash, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    if (!ticket || !tmd || !certificates) {
        OSReport("(%s) Error: NULL pointer argument\n", __FUNCTION__);
        return false;
    }
    if (!IS_ALIGNED(ticket) || !IS_ALIGNED(tmd) || !IS_ALIGNED(certificates) || !IS_ALIGNED(dataOffset) ||
        !IS_ALIGNED(h3Hash)) {
        OSReport("(%s) pointer argument is unaligned\n", __FUNCTION__);
        return false;
    }

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_NO_DISC_OPEN_PARTITION;
    diCommand[freeCommandBuf].args[0] = dataOffset;

    ioVectors[0].base = (u8*)&diCommand[freeCommandBuf];
    ioVectors[0].length = sizeof(DICommand);
    ioVectors[1].base = (u8*)ticket;
    ioVectors[1].length = sizeof(ESTicket);
    ioVectors[2].base = (u8*)tmd;
    ioVectors[2].length = tmdSize;
    ioVectors[3].base = (u8*)certificates;
    ioVectors[3].length = certificateSize;
    ioVectors[4].base = (u8*)h3Hash;
    ioVectors[4].length = H3_HASH_SIZE;
    ioVectors[5].base = (u8*)&lastTicketError[0];
    ioVectors[5].length = sizeof(u32);

    error = IOS_IoctlvAsync(DiFD, DI_NO_DISC_OPEN_PARTITION, 5, 1, ioVectors, doTransactionCallback, context);
    RETURN_RESULT_FUNCTION(IOS_IoctlvAsync);
}

bool DVDLowClosePartition(DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_CLOSE_PARTITION;
    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    error = IOS_IoctlAsync(DiFD, DI_CLOSE_PARTITION, &diCommand[freeCommandBuf], sizeof(DICommand), NULL, 0,
                           doTransactionCallback, context);
    RETURN_RESULT((DVDLowClosePartition) IOS_IoctlAsync);
}

bool DVDLowUnencryptedRead(void* addr, u32 length, u32 offset, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    readLength = length;
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_UNENCRYPTED_READ;
    diCommand[freeCommandBuf].args[0] = length;
    diCommand[freeCommandBuf].args[1] = offset;
    error = IOS_IoctlAsync(DiFD, DI_UNENCRYPTED_READ, &diCommand[freeCommandBuf], sizeof(DICommand), addr, length,
                           doTransactionCallback, context);
    RETURN_RESULT((DVDLowUnencryptedRead) IOS_IoctlAsync);
}

bool DVDLowStopMotor(bool eject, bool saving, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_STOP_MOTOR;
    diCommand[freeCommandBuf].args[0] = eject;
    diCommand[freeCommandBuf].args[1] = saving;
    error = IOS_IoctlAsync(DiFD, DI_STOP_MOTOR, &diCommand[freeCommandBuf], sizeof(DICommand), &diRegValCache,
                           sizeof(DIRegisters), doTransactionCallback, context);
    RETURN_RESULT((DVDLowStopMotor) IOS_IoctlAsync);
}

bool DVDLowWaitForCoverClose(DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_COVER);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_WAIT_COVER_CLOSE;
    error = IOS_IoctlAsync(DiFD, DI_WAIT_COVER_CLOSE, &diCommand[freeCommandBuf], sizeof(DICommand), NULL, 0,
                           doCoverCallback, context);
    RETURN_RESULT((DVDLowWaitForCoverClose) IOS_IoctlAsync);
}

bool DVDLowInquiry(DVDDriveInfo* info, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_INQUIRY;
    error = IOS_IoctlAsync(DiFD, DI_INQUIRY, &diCommand[freeCommandBuf], sizeof(DICommand), info, sizeof(DVDDriveInfo),
                           doTransactionCallback, context);
    RETURN_RESULT((DVDLowInquiry) IOS_IoctlAsync);
}

bool DVDLowRequestError(DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_REQUEST_ERROR;
    error = IOS_IoctlAsync(DiFD, DI_REQUEST_ERROR, &diCommand[freeCommandBuf], sizeof(DICommand), &diRegValCache,
                           sizeof(DIRegisters), doTransactionCallback, context);
    RETURN_RESULT((DVDLowRequestError) IOS_IoctlAsync);
}

bool DVDLowSetSpinupFlag(u32 spinup) {
    spinUpValue = spinup;
    return true;
}

bool DVDLowNotifyReset(void) {
    IOSError error;

    if (callbackInProgress == true) {
        OSReport("(DVDLowSetSpinupFlag): Synch functions can't be called in callbacks\n");
        return false;
    }

    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_NOTIFY_RESET;
    error = IOS_Ioctl(DiFD, DI_NOTIFY_RESET, &diCommand[freeCommandBuf], sizeof(DICommand), NULL, 0);
    if (error != IOS_ERROR_OK) {
        OSReport("@@@ (DVDLowNotifyReset) IOS_IoctlAsync returned error: %d\n", error);
        return false;
    }
    return true;
}

bool DVDLowReset(DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_RESET;
    diCommand[freeCommandBuf].args[0] = spinUpValue;
    error = IOS_IoctlAsync(DiFD, DI_RESET, &diCommand[freeCommandBuf], sizeof(DICommand), NULL, 0,
                           doTransactionCallback, context);
    RETURN_RESULT((DVDLowReset) IOS_IoctlAsync);
}

bool DVDLowAudioBufferConfig(BOOL enable, u32 size, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_AUDIO_BUFFER_CONFIG;
    diCommand[freeCommandBuf].args[0] = enable;
    diCommand[freeCommandBuf].args[1] = size;
    error = IOS_IoctlAsync(DiFD, DI_AUDIO_BUFFER_CONFIG, &diCommand[freeCommandBuf], sizeof(DICommand), &diRegValCache,
                           sizeof(DIRegisters), doTransactionCallback, context);
    RETURN_RESULT((DVDLowAudioBufferConfig) IOS_IoctlAsync);
}

u32 DVDLowGetCoverStatus(void) {
    IOSError error;

    if (callbackInProgress == true) {
        OSReport("(DVDLowGetCoverStatus): Synch functions can't be called in callbacks\n");
        return false;
    }

    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_GET_COVER_STATUS;
    error = IOS_Ioctl(DiFD, DI_GET_COVER_STATUS, &diCommand[freeCommandBuf], sizeof(DICommand), coverStatus,
                      sizeof(coverStatus));
    if (error != IOS_ERROR_OK) {
        OSReport("@@@ (DVDLowGetCoverStatus) IOS_Ioctl returned error: %d\n", error);
        return 0xDEADDEAD;
    }
    return coverStatus[0];
}

bool DVDLowReadDvd(u32 stream, u32 retry, void* addr, u32 sectorCount, u32 sector, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_READ_DVD;
    if (stream == 0) {
        diCommand[freeCommandBuf].args[0] = 0;
    } else {
        diCommand[freeCommandBuf].args[0] = 1;
    }
    if (retry == 0) {
        diCommand[freeCommandBuf].args[1] = 0;
    } else {
        diCommand[freeCommandBuf].args[1] = 1;
    }
    diCommand[freeCommandBuf].args[2] = sectorCount;
    diCommand[freeCommandBuf].args[3] = sector;
    readLength = sectorCount * SECTOR_SIZE;
    error = IOS_IoctlAsync(DiFD, DI_READ_DVD, &diCommand[freeCommandBuf], sizeof(DICommand), addr,
                           sectorCount * SECTOR_SIZE, doTransactionCallback, context);
    RETURN_RESULT((DVDLowReadDVD) IOS_IoctlAsync);
}

bool DVDLowReadDvdConfig(bool set, u32 type, u32 config, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_READ_DVD_CONFIG;
    diCommand[freeCommandBuf].args[0] = set;
    diCommand[freeCommandBuf].args[1] = type;
    diCommand[freeCommandBuf].args[2] = config;
    error = IOS_IoctlAsync(DiFD, DI_READ_DVD_CONFIG, &diCommand[freeCommandBuf], sizeof(DICommand), &diRegValCache,
                           sizeof(DIRegisters), doTransactionCallback, context);
    RETURN_RESULT((DVDLowReadDVDConfig) IOS_IoctlAsync);
}

bool DVDLowReadDvdCopyright(u32 layer, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_READ_DVD_COPYRIGHT;
    diCommand[freeCommandBuf].args[0] = layer;
    error = IOS_IoctlAsync(DiFD, DI_READ_DVD_COPYRIGHT, &diCommand[freeCommandBuf], sizeof(DICommand), &diRegValCache,
                           sizeof(DIRegisters), doTransactionCallback, context);
    RETURN_RESULT((DVDLowReadDvdCopyright) IOS_IoctlAsync);
}

bool DVDLowReadDvdPhysical(DVDVideoPhysical* physical, u32 layer, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_READ_DVD_PHYSICAL;
    diCommand[freeCommandBuf].args[0] = layer;
    if ((sizeof(DVDVideoPhysical) & 0x1F) != 0) {
        OSReport("Size of DVDVideoPhysical is not a multiple of 32!\n");
        return false;
    }
    error = IOS_IoctlAsync(DiFD, DI_READ_DVD_PHYSICAL, &diCommand[freeCommandBuf], sizeof(DICommand), physical,
                           sizeof(DVDVideoPhysical), doTransactionCallback, context);
    RETURN_RESULT((DVDLowReadDvdPhysical) IOS_IoctlAsync);
}

bool DVDLowReadDvdDiscKey(DVDVideoDiscKey* key, u32 layer, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_READ_DVD_DISC_KEY;
    diCommand[freeCommandBuf].args[0] = layer;
    error = IOS_IoctlAsync(DiFD, DI_READ_DVD_DISC_KEY, &diCommand[freeCommandBuf], sizeof(DICommand), key,
                           sizeof(DVDVideoDiscKey), doTransactionCallback, context);
    RETURN_RESULT((DVDLowReadDvdDiscKey) IOS_IoctlAsync);
}

bool DVDLowReportKey(DVDVideoReportKey* key, u32 format, u32 sector, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_REPORT_KEY;
    diCommand[freeCommandBuf].args[0] = format >> 16;
    diCommand[freeCommandBuf].args[1] = sector;
    error = IOS_IoctlAsync(DiFD, DI_REPORT_KEY, &diCommand[freeCommandBuf], sizeof(DICommand), key,
                           sizeof(DVDVideoReportKey), doTransactionCallback, context);
    RETURN_RESULT((DVDLowReportKey) IOS_IoctlAsync);
}

bool DVDLowOffset(u32 subcommand, u32 offset, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_OFFSET;
    if (subcommand == 0) {
        diCommand[freeCommandBuf].args[0] = 0;
    } else {
        diCommand[freeCommandBuf].args[0] = 1;
    }
    diCommand[freeCommandBuf].args[1] = offset;
    error = IOS_IoctlAsync(DiFD, DI_OFFSET, &diCommand[freeCommandBuf], sizeof(DICommand), &diRegValCache,
                           sizeof(DIRegisters), doTransactionCallback, context);
    RETURN_RESULT((DVDLowOffset) IOS_IoctlAsync);
}

bool DVDLowStopLaser(DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_STOP_LASER;
    error = IOS_IoctlAsync(DiFD, DI_STOP_LASER, &diCommand[freeCommandBuf], sizeof(DICommand), &diRegValCache,
                           sizeof(DIRegisters), doTransactionCallback, context);
    RETURN_RESULT((DVDLowStopLaser) IOS_IoctlAsync);
}

bool DVDLowReadDiskBca(DVDDiskBca* bca, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_READ_DISK_BCA;
    error = IOS_IoctlAsync(DiFD, DI_READ_DISK_BCA, &diCommand[freeCommandBuf], sizeof(DICommand), bca,
                           sizeof(DVDDiskBca), doTransactionCallback, context);
    RETURN_RESULT((DVDLowReadDiskBca) IOS_IoctlAsync);
}

bool DVDLowSerMeasControl(DVDLowDriveSer* ser, bool clear, bool enable, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_SER_MEAS_CONTROL;
    diCommand[freeCommandBuf].args[0] = clear;
    diCommand[freeCommandBuf].args[1] = enable;
    error = IOS_IoctlAsync(DiFD, DI_SER_MEAS_CONTROL, &diCommand[freeCommandBuf], sizeof(DICommand), ser,
                           sizeof(DVDLowDriveSer), doTransactionCallback, context);
    RETURN_RESULT((DVDLowSerMeasControl) IOS_IoctlAsync);
}

bool DVDLowRequestDiscStatus(DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_REQUEST_DISC_STATUS;
    error = IOS_IoctlAsync(DiFD, DI_REQUEST_DISC_STATUS, &diCommand[freeCommandBuf], sizeof(DICommand), &diRegValCache,
                           sizeof(DIRegisters), doTransactionCallback, context);
    RETURN_RESULT((DVDLowRequestDiscStatus) IOS_IoctlAsync);
}

bool DVDLowRequestRetryNumber(DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_REQUEST_RETRY_NUMBER;
    error = IOS_IoctlAsync(DiFD, DI_REQUEST_RETRY_NUMBER, &diCommand[freeCommandBuf], sizeof(DICommand), &diRegValCache,
                           sizeof(DIRegisters), doTransactionCallback, context);
    RETURN_RESULT((DVDLowRequestRetryNumber) IOS_IoctlAsync);
}

bool DVDLowSetMaximumRotation(u32 speed, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_SET_MAXIMUM_ROTATION;
    diCommand[freeCommandBuf].args[0] = (speed >> 16) & 3;
    error = IOS_IoctlAsync(DiFD, DI_SET_MAXIMUM_ROTATION, &diCommand[freeCommandBuf], sizeof(DICommand), NULL, 0,
                           doTransactionCallback, context);
    RETURN_RESULT((DVDLowSetMaxRotation) IOS_IoctlAsync);
}

bool DVDLowRead(void* addr, u32 length, u32 offset, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    if (((u32)addr & 0x1F) != 0) {
        OSReport("(DVDLowRead): ERROR - destAddr buffer is not 32 byte aligned\n");
        return false;
    }

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    readLength = length;
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_READ;
    diCommand[freeCommandBuf].args[0] = length;
    diCommand[freeCommandBuf].args[1] = offset;
    error = IOS_IoctlAsync(DiFD, DI_READ, &diCommand[freeCommandBuf], sizeof(DICommand), addr, length,
                           doTransactionCallback, context);
    RETURN_RESULT((DVDLowRead) IOS_IoctlAsync);
}

bool DVDLowSeek(u32 offset, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_SEEK;
    diCommand[freeCommandBuf].args[0] = offset;
    error = IOS_IoctlAsync(DiFD, DI_SEEK, &diCommand[freeCommandBuf], sizeof(DICommand), NULL, 0, doTransactionCallback,
                           context);
    RETURN_RESULT((DVDLowSeek) IOS_IoctlAsync);
}

u32 DVDLowGetCoverReg(void) {
    IOSError error;

    if (callbackInProgress == true) {
        OSReport("(DVDLowGetCoverReg): Synch functions can't be called in callbacks\n");
        return false;
    }

    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_GET_COVER_REGISTER;
    error = IOS_Ioctl(DiFD, DI_GET_COVER_REGISTER, &diCommand[freeCommandBuf], sizeof(DICommand), coverRegister,
                      sizeof(coverRegister));
    if (error != IOS_ERROR_OK) {
        OSReport("@@@ (DVDLowGetCoverReg) IOS_Ioctl returned error: %d\n", error);
        return false;
    }
    return coverRegister[0];
}

u32 DVDLowGetCoverRegister(void) {
    return diRegValCache.cover;
}

u32 DVDLowGetStatusRegister(void) {
    return statusRegister[0];
}

u32 DVDLowGetControlRegister(void) {
    return controlRegister[0];
}

bool DVDLowPrepareCoverRegister(DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_GET_COVER_REGISTER;
    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    error = IOS_IoctlAsync(DiFD, DI_GET_COVER_REGISTER, &diCommand[freeCommandBuf], sizeof(DICommand), registerBuf,
                           sizeof(registerBuf), doPrepareCoverRegisterCallback, context);
    RETURN_RESULT((DVDLowPrepareCoverRegsiter) IOS_IoctlAsync);
}

BOOL DVDLowPrepareStatusRegister(DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_GET_STATUS_REGISTER;
    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    error = IOS_IoctlAsync(DiFD, DI_GET_STATUS_REGISTER, &diCommand[freeCommandBuf], sizeof(DICommand), statusRegister,
                           sizeof(statusRegister), doTransactionCallback, context);
    RETURN_RESULT((DVDLowPrepareStatusRegsiter) IOS_IoctlAsync);
}

BOOL DVDLowPrepareControlRegister(DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_GET_CONTROL_REGISTER;
    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    error = IOS_IoctlAsync(DiFD, DI_GET_CONTROL_REGISTER, &diCommand[freeCommandBuf], sizeof(DICommand),
                           controlRegister, sizeof(controlRegister), doTransactionCallback, context);
    RETURN_RESULT((DVDLowPrepareControlRegister) IOS_IoctlAsync);
}

u32 DVDLowGetImmBufferReg(void) {
    return diRegValCache.immediate;
}

// IOS owns the interrupts of the drive
bool DVDLowUnmaskStatusInterrupts(void) {
    return true;
}

bool DVDLowMaskCoverInterrupt(void) {
    return true;
}

bool DVDLowClearCoverInterrupt(DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_CLEAR_COVER_INTERRUPT;
    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    error = IOS_IoctlAsync(DiFD, DI_CLEAR_COVER_INTERRUPT, &diCommand[freeCommandBuf], sizeof(DICommand), NULL, 0,
                           doTransactionCallback, context);
    RETURN_RESULT((DVDLowClearCoverInterrupt) IOS_IoctlAsync);
}

BOOL __DVDLowTestAlarm(const OSAlarm* alarm) {
    return FALSE;
}

bool DVDLowEnableDvdVideo(const bool enable, DVDLowCallback callback) {
    DVDContext* context;
    IOSError error;

    NextCommandBuf(&freeCommandBuf);
    diCommand[freeCommandBuf].command = DI_ENABLE_DVD_VIDEO;
    diCommand[freeCommandBuf].args[0] = enable;
    requestInProgress = true;
    context = NewContext(callback, CALLBACK_TRANSACTION);
    error = IOS_IoctlAsync(DiFD, DI_ENABLE_DVD_VIDEO, &diCommand[freeCommandBuf], sizeof(DICommand), NULL, 0,
                           doTransactionCallback, context);
    RETURN_RESULT((DVDLowEnableDvdVideo) IOS_IoctlAsync);
}
