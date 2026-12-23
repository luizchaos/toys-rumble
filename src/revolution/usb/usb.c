#include "revolution/usb.h"
#include "revolution/ipc.h"
#include "revolution/os.h"
#include "stdarg.h"
#include "stdio.h"
#include "string.h"

#define USB_HEAP_SIZE 0x4000
#define USB_IPC_ALIGNMENT 32
#define USB_PATH_SIZE 64
#define USB_MAX_SHORT_TRANSFER 0xFFFF

#define USB_ROUND_UP(size) (((u32)(size) + USB_IPC_ALIGNMENT - 1) & ~(u32)(USB_IPC_ALIGNMENT - 1))
#define USB_SWAP16(value) ((u16)((((u16)(value) & (u16)0x00FF) << 8) | (((u16)(value) & (u16)0xFF00) >> 8)))

#define USB_IOCTLV_CONTROL 0
#define USB_IOCTLV_BULK 1
#define USB_IOCTLV_INTERRUPT 2
#define USB_IOCTL_SUSPEND 5
#define USB_IOCTL_RESUME 6
#define USB_IOCTLV_ISOCHRONOUS 9
#define USB_IOCTLV_LONG_BULK 10
#define USB_IOCTLV_DEVICE_LIST 12
#define USB_IOCTL_ROOT_HUB_DESCRIPTOR 15
#define USB_IOCTLV_GET_PORT_STATUS 20
#define USB_IOCTLV_SET_PORT_STATUS 25
#define USB_IOCTL_NOTIFY_REMOVAL 26
#define USB_IOCTLV_NOTIFY_INSERTION 27
#define USB_IOCTLV_NOTIFY_CLASS_INSERTION 28
#define USB_IOCTL_RESET 29

#define USB_REQUEST_FROM_DEVICE 0x80
#define USB_REQUEST_GET_DESCRIPTOR 6
#define USB_DESCRIPTOR_DEVICE 1
#define USB_DESCRIPTOR_STRING 3

typedef struct USBTransferInfo {
    char* data;
    u16 length;
} USBTransferInfo;

// One pending asynchronous request and the buffers to release when it completes
typedef struct USBRequest {
    USBCallback callback;
    USBIsoCallback isoCallback;
    void* arg;
    void* transfer;
    void* output;
    void* buffers[8];
    u32 bufferCount;

    union {
        char path[USB_ROUND_UP(USB_PATH_SIZE)];
        char descriptor[USB_ROUND_UP(sizeof(USBDeviceDescriptor))];
        char transferInfo[USB_ROUND_UP(sizeof(USBTransferInfo))];
    } u __attribute__((aligned(32)));
} USBRequest;

#define USB_TRANSFER_INFO(request) ((USBTransferInfo*)(request)->u.transferInfo)

static IOSHeapId sHeapId = -1;
void* lo = NULL;
void* hi = NULL;

static u8 sLogEnabled = FALSE;
static u8 sErrorsEnabled = TRUE;

void _usb_enable_log(void) {
    sLogEnabled = TRUE;
}

void _usb_disable_log(void) {
    sLogEnabled = FALSE;
}

void USB_LOG(const char* format, ...) {
    va_list args;

    if (sLogEnabled) {
        OSReport("USB: ");
        va_start(args, format);
        vprintf(format, args);
        va_end(args);
    }
}

void USB_ERR(const char* format, ...) {
    va_list args;

    if (sErrorsEnabled) {
        OSReport("USB ERR: ");
        va_start(args, format);
        vprintf(format, args);
        va_end(args);
    }
}

static void* AllocBuffer(u32 size) {
    void* buffer;

    if ((buffer = iosAllocAligned(sHeapId, size, USB_IPC_ALIGNMENT)) == NULL) {
        USB_ERR("iosAllocAligned(%d, %u) failed: %d\n", sHeapId, size, buffer);
    }

    return buffer;
}

static void FreeBuffer(void* buffer) {
    IOSError result;

    if (buffer) {
        if ((result = iosFree(sHeapId, buffer)) < 0) {
            USB_ERR("iosFree(%d, 0x%x) failed: %d\n", sHeapId, buffer, result);
        }
    }
}

IOSError IUSB_OpenLib(void) {
    IOSError result = IOS_ERROR_OK;
    u32 enabled = OSDisableInterrupts();

    if (sHeapId != -1) {
        USB_LOG("Library is already initialized. Heap Id = %d\n", sHeapId);
        goto done;
    }

    if (lo == NULL) {
        lo = IPCGetBufferLo();
        hi = IPCGetBufferHi();
        USB_LOG("iusb size: %d lo: %x hi: %x\n", sizeof(USBRequest), lo, hi);

        if ((u32)lo + USB_HEAP_SIZE > (u32)hi) {
            USB_ERR("Not enough IPC arena\n");
            result = IOS_ERROR_FAIL_ALLOC;
            goto done;
        }

        IPCSetBufferLo((void*)((u32)lo + USB_HEAP_SIZE));
    }

    sHeapId = iosCreateHeap(lo, USB_HEAP_SIZE);

    if (sHeapId < 0) {
        USB_ERR("Not enough heaps\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto done;
    }

done:
    OSRestoreInterrupts(enabled);
    return result;
}

IOSError IUSB_CloseLib(void) {
    return IOS_ERROR_OK;
}

IOSError _intrBlkCtrlIsoCb(IOSError result, void* arg) {
    u32 i;
    IOSError status = result;
    USBRequest* request = arg;

    USB_LOG("_intrBlkCtrlIsoCb returned: %d\n", status);
    USB_LOG("_intrBlkCtrlIsoCb: nclean = %d\n", request->bufferCount);

    if (request->bufferCount != 7 && request->bufferCount != 3 && request->bufferCount != 0 &&
        request->bufferCount != 4 && request->bufferCount != 2) {
        USB_ERR("__intrBlkCtrlIsoCb: got invalid nclean\n");
    } else {
        for (i = 0; i < request->bufferCount; i++) {
            USB_LOG("Freeing clean[%d] = %x\n", i, request->buffers[i]);
            FreeBuffer(request->buffers[i]);
        }
        request->bufferCount = 0;
    }

    USB_LOG("cb = %x cbArg = %x\n", request->callback, request->arg);

    if (request->callback) {
        request->callback(result, request->arg);
    } else if (request->isoCallback) {
        USB_LOG("calling iso callback\n");
        request->isoCallback(result, request->transfer, request->arg);
    }

    FreeBuffer(request);
    return status;
}

IOSError IUSB_OpenDeviceIds(const char* host, u16 vendorId, u16 productId, IOSFd* fd) {
    IOSError result = IOS_ERROR_OK;
    USBRequest* request = NULL;

    if (fd == NULL) {
        result = IOS_ERROR_INVALID;
        goto done;
    }

    request = AllocBuffer(USB_ROUND_UP(sizeof(USBRequest)));
    if (request == NULL) {
        USB_ERR("OpenDeviceIds: Not enough memory\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto done;
    }

    memset(request, 0, sizeof(USBRequest));
    snprintf(request->u.path, sizeof(request->u.path), "/dev/usb/%s/%x/%x", host, vendorId, productId);
    USB_LOG("OpenDevice - %s\n", request->u.path);
    result = IOS_Open(request->u.path, IOS_OPEN_NONE);
    USB_LOG("OpenDevice returned: %d\n", result);
    *fd = result;

done:
    FreeBuffer(request);
    return result;
}

IOSError IUSB_OpenDeviceIdsAsync(const char* host, u16 vendorId, u16 productId, USBCallback callback, void* arg) {
    IOSError result = IOS_ERROR_OK;
    USBRequest* request;

    USB_LOG("OpenDevice\n");

    request = AllocBuffer(USB_ROUND_UP(sizeof(USBRequest)));
    if (request == NULL) {
        USB_ERR("OpenDeviceIdsAsync: Not enough memory\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto done;
    }

    memset(request, 0, sizeof(USBRequest));
    request->callback = callback;
    request->arg = arg;
    request->bufferCount = 0;

    snprintf(request->u.path, sizeof(request->u.path), "/dev/usb/%s/%x/%x", host, vendorId, productId);
    USB_LOG("OpenDevice - %s\n", request->u.path);
    result = IOS_OpenAsync(request->u.path, IOS_OPEN_NONE, _intrBlkCtrlIsoCb, request);
    USB_LOG("OpenDevice returned: %d\n", result);
    if (result < 0) {
        FreeBuffer(request);
        goto done;
    }

done:
    return result;
}

IOSError IUSB_CloseDevice(IOSFd fd) {
    IOSError result = IOS_ERROR_OK;

    USB_LOG("CloseDevice\n");
    result = IOS_Close(fd);
    USB_LOG("CloseDevice returned: %d\n", result);
    return result;
}

IOSError IUSB_CloseDeviceAsync(IOSFd fd, USBCallback callback, void* arg) {
    IOSError result = IOS_ERROR_OK;
    USBRequest* request;

    USB_LOG("CloseDevice\n");

    request = AllocBuffer(USB_ROUND_UP(sizeof(USBRequest)));
    if (request == NULL) {
        USB_ERR("CloseDeviceAsync: Not enough memory\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto done;
    }

    memset(request, 0, sizeof(USBRequest));
    request->callback = callback;
    request->arg = arg;
    request->bufferCount = 0;

    result = IOS_CloseAsync(fd, _intrBlkCtrlIsoCb, request);
    USB_LOG("CloseDevice returned: %d\n", result);
    if (result < 0) {
        FreeBuffer(request);
        goto done;
    }

done:
    return result;
}

static IOSFd OpenPath(const char* path) {
    IOSFd fd;
    char* alignedPath;
    USBRequest* request = AllocBuffer(USB_ROUND_UP(sizeof(USBRequest)));

    if (request == NULL) {
        USB_ERR("openDevice: Not enough memory\n");
        fd = IOS_ERROR_FAIL_ALLOC;
        goto done;
    }

    alignedPath = request->u.path;
    strncpy(alignedPath, path, USB_PATH_SIZE);
    fd = IOS_Open(alignedPath, IOS_OPEN_NONE);
    FreeBuffer(request);

done:
    return fd;
}

IOSError IUSB_GetDeviceList(const char* path, USBDeviceInfo* list, u8 maxDevices, u8 deviceClass, u8* deviceCount) {
    IOSError result = IOS_ERROR_OK;
    IOSIoVector* vectors;
    u8* maxBuffer;
    u8* classBuffer;
    u8* countBuffer;
    IOSFd fd;

    if ((u32)list & (USB_IPC_ALIGNMENT - 1)) {
        result = IOS_ERROR_INVALID;
        goto done;
    }

    if ((fd = OpenPath(path)) < 0) {
        result = fd;
        goto done;
    }

    vectors = AllocBuffer(USB_ROUND_UP(sizeof(IOSIoVector)) * 4);
    maxBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u8)));
    classBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u8)));
    countBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u8)));
    if (maxBuffer == NULL || classBuffer == NULL || countBuffer == NULL || vectors == NULL) {
        USB_ERR("getDeviceList: Not enough memory\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto done;
    }

    *maxBuffer = maxDevices;
    *classBuffer = deviceClass;
    *countBuffer = 0;

    vectors[0].base = maxBuffer;
    vectors[0].length = sizeof(u8);
    vectors[1].base = classBuffer;
    vectors[1].length = sizeof(u8);
    vectors[2].base = countBuffer;
    vectors[2].length = sizeof(u8);
    vectors[3].base = list;
    vectors[3].length = sizeof(USBDeviceInfo) * maxDevices;

    DCInvalidateRange(list, sizeof(USBDeviceInfo) * maxDevices);
    DCInvalidateRange(countBuffer, USB_ROUND_UP(sizeof(u8)));
    DCFlushRange(classBuffer, USB_ROUND_UP(sizeof(u8)));
    DCFlushRange(maxBuffer, USB_ROUND_UP(sizeof(u8)));
    DCFlushRange(vectors, USB_ROUND_UP(sizeof(IOSIoVector)) * 4);

    result = IOS_Ioctlv(fd, USB_IOCTLV_DEVICE_LIST, 2, 2, vectors);
    *deviceCount = *countBuffer;
    IOS_Close(fd);

done:
    FreeBuffer(countBuffer);
    FreeBuffer(maxBuffer);
    FreeBuffer(classBuffer);
    FreeBuffer(vectors);
    return result;
}

static IOSError __LongBlkMsgInt(IOSFd fd, u32 endpoint, u32 length, void* data, USBCallback callback, void* arg,
                                u8 async) {
    IOSError result;
    IOSIoVector* vectors;
    u8* endpointBuffer;
    u32* lengthBuffer;
    USBRequest* request;

    vectors = AllocBuffer(USB_ROUND_UP(sizeof(IOSIoVector)) * 3);
    endpointBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u8)));
    lengthBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u32)));

    if (vectors == NULL || endpointBuffer == NULL || lengthBuffer == NULL) {
        USB_ERR("__LongBlkMsgInt: Not enough memory\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto cleanup;
    }

    *endpointBuffer = endpoint;
    *lengthBuffer = length;

    vectors[0].base = endpointBuffer;
    vectors[0].length = sizeof(u8);
    vectors[1].base = lengthBuffer;
    vectors[1].length = sizeof(u32);
    vectors[2].base = data;
    vectors[2].length = length;

    DCFlushRange(endpointBuffer, USB_ROUND_UP(sizeof(u8)));
    DCFlushRange(lengthBuffer, USB_ROUND_UP(sizeof(u32)));
    DCFlushRange(vectors, USB_ROUND_UP(sizeof(IOSIoVector)) * 3);

    if (!async) {
        result = IOS_Ioctlv(fd, USB_IOCTLV_LONG_BULK, 2, 1, vectors);
        USB_LOG("Long bulk ioctl returned: %d\n", result);
        goto cleanup;
    }

    request = AllocBuffer(sizeof(USBRequest));
    if (request == NULL) {
        USB_ERR("LongBlkMsgInt (async): Not enough memory\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto cleanup;
    }

    memset(request, 0, sizeof(USBRequest));
    request->callback = callback;
    request->arg = arg;
    USB_LOG("longblkmsg: cb = 0x%x cbArg = 0x%x\n", request->callback, request->arg);

    request->bufferCount = 3;
    request->buffers[0] = endpointBuffer;
    request->buffers[1] = lengthBuffer;
    request->buffers[2] = vectors;
    USB_TRANSFER_INFO(request)->data = data;
    USB_TRANSFER_INFO(request)->length = length;

    result = IOS_IoctlvAsync(fd, USB_IOCTLV_LONG_BULK, 2, 1, vectors, _intrBlkCtrlIsoCb, request);
    if (result >= IOS_ERROR_OK) {
        goto done;
    }
    if (result == IOS_ERROR_FAIL_ALLOC) {
        OSReport("%s: IoctlvAsync returned error %d\n", __FUNCTION__, result);
    }

    FreeBuffer(request);

cleanup:
    FreeBuffer(endpointBuffer);
    FreeBuffer(lengthBuffer);
    FreeBuffer(vectors);

done:
    return result;
}

static IOSError __IntrBlkMsgInt(IOSFd fd, u32 endpoint, u32 length, void* data, u8 command, USBCallback callback,
                                void* arg, u8 async) {
    IOSError result;
    IOSIoVector* vectors;
    u8* endpointBuffer;
    u16* lengthBuffer;
    USBRequest* request;

    vectors = AllocBuffer(USB_ROUND_UP(sizeof(IOSIoVector)) * 3);
    endpointBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u8)));
    lengthBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u16)));

    if (vectors == NULL || endpointBuffer == NULL || lengthBuffer == NULL) {
        USB_ERR("__IntrBlkMsgInt: Not enough memory\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto cleanup;
    }

    *endpointBuffer = endpoint;
    *lengthBuffer = length;

    vectors[0].base = endpointBuffer;
    vectors[0].length = sizeof(u8);
    vectors[1].base = lengthBuffer;
    vectors[1].length = sizeof(u16);
    vectors[2].base = data;
    vectors[2].length = length;

    DCFlushRange(endpointBuffer, USB_ROUND_UP(sizeof(u8)));
    DCFlushRange(lengthBuffer, USB_ROUND_UP(sizeof(u16)));
    DCFlushRange(vectors, USB_ROUND_UP(sizeof(IOSIoVector)) * 3);

    if (!async) {
        result = IOS_Ioctlv(fd, command, 2, 1, vectors);
        USB_LOG("intr/blk ioctl returned: %d\n", result);
        goto cleanup;
    }

    request = AllocBuffer(sizeof(USBRequest));
    if (request == NULL) {
        USB_ERR("IntBlkMsgInt (async): Not enough memory\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto cleanup;
    }

    memset(request, 0, sizeof(USBRequest));
    request->callback = callback;
    request->arg = arg;
    USB_LOG("intrblkmsg: cb = 0x%x cbArg = 0x%x\n", request->callback, request->arg);

    request->bufferCount = 3;
    request->buffers[0] = endpointBuffer;
    request->buffers[1] = lengthBuffer;
    request->buffers[2] = vectors;
    USB_TRANSFER_INFO(request)->data = data;
    USB_TRANSFER_INFO(request)->length = length;

    result = IOS_IoctlvAsync(fd, command, 2, 1, vectors, _intrBlkCtrlIsoCb, request);
    if (result >= IOS_ERROR_OK) {
        goto done;
    }
    if (result == IOS_ERROR_FAIL_ALLOC) {
        OSReport("%s: IoctlvAsync returned error %d\n", __FUNCTION__, result);
    }

    FreeBuffer(request);

cleanup:
    FreeBuffer(endpointBuffer);
    FreeBuffer(lengthBuffer);
    FreeBuffer(vectors);

done:
    return result;
}

IOSError IUSB_ReadIntrMsg(IOSFd fd, u32 endpoint, u32 length, void* data) {
    IOSError result;

    DCInvalidateRange(data, length);
    result = __IntrBlkMsgInt(fd, endpoint, length, data, USB_IOCTLV_INTERRUPT, NULL, NULL, FALSE);
    if (result < 0) {
        goto done;
    }

done:
    return result;
}

IOSError IUSB_ReadIntrMsgAsync(IOSFd fd, u32 endpoint, u32 length, void* data, USBCallback callback, void* arg) {
    DCInvalidateRange(data, length);
    return __IntrBlkMsgInt(fd, endpoint, length, data, USB_IOCTLV_INTERRUPT, callback, arg, TRUE);
}

IOSError IUSB_WriteIntrMsg(IOSFd fd, u32 endpoint, u32 length, void* data) {
    DCFlushRange(data, length);
    return __IntrBlkMsgInt(fd, endpoint, length, data, USB_IOCTLV_INTERRUPT, NULL, NULL, FALSE);
}

IOSError IUSB_WriteIntrMsgAsync(IOSFd fd, u32 endpoint, u32 length, void* data, USBCallback callback, void* arg) {
    DCFlushRange(data, length);
    return __IntrBlkMsgInt(fd, endpoint, length, data, USB_IOCTLV_INTERRUPT, callback, arg, TRUE);
}

// The game never calls this one, but its messages are still in the data section.
IOSError IUSB_ReadBlkMsg(IOSFd fd, u32 endpoint, u32 length, void* data) {
    DCInvalidateRange(data, length);

    if (length <= USB_MAX_SHORT_TRANSFER) {
        USB_LOG("calling short blk transfer fn: buflen = %u limit = %u\n", length, USB_MAX_SHORT_TRANSFER);
        return __IntrBlkMsgInt(fd, endpoint, length, data, USB_IOCTLV_BULK, NULL, NULL, FALSE);
    }

    USB_LOG("calling long blk transfer fn: buflen = %u limit = %u\n", length, USB_MAX_SHORT_TRANSFER);
    return __LongBlkMsgInt(fd, endpoint, length, data, NULL, NULL, FALSE);
}

IOSError IUSB_ReadBlkMsgAsync(IOSFd fd, u32 endpoint, u32 length, void* data, USBCallback callback, void* arg) {
    DCInvalidateRange(data, length);

    if (length <= USB_MAX_SHORT_TRANSFER) {
        return __IntrBlkMsgInt(fd, endpoint, length, data, USB_IOCTLV_BULK, callback, arg, TRUE);
    }

    return __LongBlkMsgInt(fd, endpoint, length, data, callback, arg, TRUE);
}

IOSError IUSB_WriteBlkMsgAsync(IOSFd fd, u32 endpoint, u32 length, void* data, USBCallback callback, void* arg) {
    DCFlushRange(data, length);

    if (length <= USB_MAX_SHORT_TRANSFER) {
        return __IntrBlkMsgInt(fd, endpoint, length, data, USB_IOCTLV_BULK, callback, arg, TRUE);
    }

    return __LongBlkMsgInt(fd, endpoint, length, data, callback, arg, TRUE);
}

static IOSError __CtrlMsgInt(IOSFd fd, u8 requestType, u8 request, u16 value, u16 index, u16 length, void* data,
                             USBCallback callback, void* arg, u8 async) {
    IOSError result;
    IOSIoVector* vectors;
    u8* requestTypeBuffer;
    u8* requestBuffer;
    u8* reservedBuffer;
    u16* valueBuffer;
    u16* indexBuffer;
    u16* lengthBuffer;
    USBRequest* pending;

    if ((data == NULL && length != 0) || (u32)data % USB_IPC_ALIGNMENT != 0) {
        result = IOS_ERROR_INVALID;
        USB_ERR("ctrlmsg: bad data buffer\n");
        goto done;
    }

    vectors = AllocBuffer(USB_ROUND_UP(sizeof(IOSIoVector)) * 7);
    requestTypeBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u8)));
    requestBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u8)));
    reservedBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u8)));
    valueBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u16)));
    indexBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u16)));
    lengthBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u16)));

    if (requestTypeBuffer == NULL || requestBuffer == NULL || reservedBuffer == NULL || valueBuffer == NULL ||
        indexBuffer == NULL || lengthBuffer == NULL || vectors == NULL) {
        USB_ERR("Ctrl Msg: Not enough memory\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto cleanup;
    }

    *requestTypeBuffer = requestType;
    *requestBuffer = request;
    *valueBuffer = USB_SWAP16(value);
    *indexBuffer = USB_SWAP16(index);
    *lengthBuffer = USB_SWAP16(length);
    *reservedBuffer = 0;

    vectors[0].base = requestTypeBuffer;
    vectors[0].length = sizeof(u8);
    vectors[1].base = requestBuffer;
    vectors[1].length = sizeof(u8);
    vectors[2].base = valueBuffer;
    vectors[2].length = sizeof(u16);
    vectors[3].base = indexBuffer;
    vectors[3].length = sizeof(u16);
    vectors[4].base = lengthBuffer;
    vectors[4].length = sizeof(u16);
    vectors[5].base = reservedBuffer;
    vectors[5].length = sizeof(u8);
    vectors[6].base = data;
    vectors[6].length = length;

    DCFlushRange(requestTypeBuffer, USB_ROUND_UP(sizeof(u8)));
    DCFlushRange(requestBuffer, USB_ROUND_UP(sizeof(u8)));
    DCFlushRange(reservedBuffer, USB_ROUND_UP(sizeof(u8)));
    DCFlushRange(valueBuffer, USB_ROUND_UP(sizeof(u16)));
    DCFlushRange(indexBuffer, USB_ROUND_UP(sizeof(u16)));
    DCFlushRange(lengthBuffer, USB_ROUND_UP(sizeof(u16)));
    DCFlushRange(vectors, USB_ROUND_UP(sizeof(IOSIoVector)) * 7);

    if (!async) {
        result = IOS_Ioctlv(fd, USB_IOCTLV_CONTROL, 6, 1, vectors);
        goto cleanup;
    }

    pending = AllocBuffer(sizeof(USBRequest));
    if (pending == NULL) {
        USB_ERR("CtrlMsgInt (async): Not enough memory\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto cleanup;
    }

    memset(pending, 0, sizeof(USBRequest));
    pending->callback = callback;
    pending->arg = arg;
    USB_LOG("ctrlmsgint: cb = 0x%x cbArg = 0x%x\n", pending->callback, pending->arg);

    pending->bufferCount = 7;
    pending->buffers[0] = requestTypeBuffer;
    pending->buffers[1] = requestBuffer;
    pending->buffers[2] = valueBuffer;
    pending->buffers[3] = indexBuffer;
    pending->buffers[4] = lengthBuffer;
    pending->buffers[5] = reservedBuffer;
    pending->buffers[6] = vectors;
    USB_TRANSFER_INFO(pending)->data = data;
    USB_TRANSFER_INFO(pending)->length = length;

    result = IOS_IoctlvAsync(fd, USB_IOCTLV_CONTROL, 6, 1, vectors, _intrBlkCtrlIsoCb, pending);
    USB_LOG("Ctrl Msg async returned: %d\n", result);
    if (result >= IOS_ERROR_OK) {
        goto done;
    }

    FreeBuffer(pending);

cleanup:
    FreeBuffer(requestTypeBuffer);
    FreeBuffer(requestBuffer);
    FreeBuffer(valueBuffer);
    FreeBuffer(indexBuffer);
    FreeBuffer(lengthBuffer);
    FreeBuffer(reservedBuffer);
    FreeBuffer(vectors);

done:
    return result;
}

IOSError IUSB_ReadCtrlMsg(IOSFd fd, u8 requestType, u8 request, u16 value, u16 index, u16 length, void* data) {
    DCInvalidateRange(data, length);
    return __CtrlMsgInt(fd, requestType, request, value, index, length, data, NULL, NULL, FALSE);
}

IOSError IUSB_ReadCtrlMsgAsync(IOSFd fd, u8 requestType, u8 request, u16 value, u16 index, u16 length, void* data,
                               USBCallback callback, void* arg) {
    DCInvalidateRange(data, length);
    return __CtrlMsgInt(fd, requestType, request, value, index, length, data, callback, arg, TRUE);
}

IOSError IUSB_WriteCtrlMsg(IOSFd fd, u8 requestType, u8 request, u16 value, u16 index, u16 length, void* data) {
    DCFlushRange(data, length);
    return __CtrlMsgInt(fd, requestType, request, value, index, length, data, NULL, NULL, FALSE);
}

IOSError IUSB_WriteCtrlMsgAsync(IOSFd fd, u8 requestType, u8 request, u16 value, u16 index, u16 length, void* data,
                                USBCallback callback, void* arg) {
    DCFlushRange(data, length);
    return __CtrlMsgInt(fd, requestType, request, value, index, length, data, callback, arg, TRUE);
}

// Converts a string descriptor (UTF-16LE after a two-byte header) in place; returns its length or -1.
static s8 DescriptorToAscii(char* text, int length) {
    char ascii[128];
    s8 out;
    s8 in;

    if (text[1] != USB_DESCRIPTOR_STRING) {
        out = -1;
        goto done;
    }

    for (out = 0, in = 2; in < text[0] && in < length; in += 2) {
        if (out >= sizeof(ascii) - 1) {
            break;
        }

        if (text[in + 1]) {
            ascii[out++] = '?';
        } else {
            ascii[out++] = text[in];
        }
    }

    ascii[out] = '\0';
    memcpy(text, ascii, out);

done:
    return out;
}

static void StringCallback(IOSError result, void* arg) {
    IOSError status = result;
    USBRequest* request = arg;
    char* text;
    u16 length;
    s8 converted;

    USB_LOG("GetStrCb returned: %d\n", status);
    if (status <= 0) {
        goto done;
    }

    text = USB_TRANSFER_INFO(request)->data;
    length = USB_TRANSFER_INFO(request)->length;
    USB_LOG("GetStrCb: buf = 0x%x buflen = %u\n", text, length);

    if ((converted = DescriptorToAscii(text, length)) < 0) {
        USB_ERR("Failed to convert buffer from unicode 2 ascii\n");
    } else {
        text[converted] = '\0';
    }

done:
    if (request->callback) {
        USB_LOG("calling cb 0x%x with arg 0x%x\n", request->callback, request->arg);
        request->callback(result, request->arg);
    }
    FreeBuffer(request);
}

IOSError IUSB_GetAsciiStr(IOSFd fd, u8 endpoint, u16 index, u16 language, char* text, u16 length) {
    IOSError result = IOS_ERROR_OK;
    s8 converted;

    USB_LOG("GetStr\n");

    DCInvalidateRange(text, length);
    result = __CtrlMsgInt(fd, USB_REQUEST_FROM_DEVICE, USB_REQUEST_GET_DESCRIPTOR,
                          (u16)((USB_DESCRIPTOR_STRING << 8) + index), language, length, text, NULL, NULL, FALSE);
    if (result <= 0) {
        USB_ERR("Failed __CtrlMsg: %d", result);
        goto done;
    }

    if ((converted = DescriptorToAscii(text, length)) < 0) {
        USB_ERR("Failed to convert unicode 2 ascii\n");
    } else {
        text[converted] = '\0';
    }

done:
    return result;
}

IOSError IUSB_GetAsciiStrAsync(IOSFd fd, u8 endpoint, u16 index, u16 language, char* text, u16 length,
                               USBCallback callback, void* arg) {
    IOSError result = IOS_ERROR_OK;
    USBRequest* request;

    USB_LOG("GetStr - _GetStrCb\n");

    request = AllocBuffer(USB_ROUND_UP(sizeof(USBRequest)));
    if (request == NULL) {
        USB_ERR(" GetAsciiStrAsync: Not enough memory\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto done;
    }

    memset(request, 0, sizeof(USBRequest));
    request->callback = callback;
    request->arg = arg;
    request->bufferCount = 0;
    USB_TRANSFER_INFO(request)->data = text;
    USB_TRANSFER_INFO(request)->length = length;

    DCInvalidateRange(text, length);
    result = __CtrlMsgInt(fd, USB_REQUEST_FROM_DEVICE, USB_REQUEST_GET_DESCRIPTOR,
                          (u16)((USB_DESCRIPTOR_STRING << 8) + index), language, length, text, StringCallback, request,
                          TRUE);
    if (result < 0) {
        USB_ERR("__CtrlMsgInt failed %d\n", result);
        FreeBuffer(request);
        goto done;
    }

done:
    return result;
}

static void DescriptorCallback(IOSError result, void* arg) {
    IOSError status = result;
    USBRequest* request = arg;

    USB_LOG("GetDescrCb returned: %d\n", status);
    if (status <= 0) {
        goto done;
    }

    *(USBDeviceDescriptor*)request->output = *(USBDeviceDescriptor*)request->u.descriptor;

done:
    if (request->callback) {
        request->callback(result, request->arg);
    }
    FreeBuffer(request);
}

IOSError IUSB_GetDevDescr(IOSFd fd, USBDeviceDescriptor* descriptor) {
    IOSError result = IOS_ERROR_OK;
    USBRequest* request = NULL;

    USB_LOG("GetDevDescr\n");

    request = AllocBuffer(USB_ROUND_UP(sizeof(USBRequest)));
    if (request == NULL) {
        USB_ERR("GetDevDescr: Not enough memory\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto done;
    }

    memset(request, 0, sizeof(USBRequest));
    DCInvalidateRange(request->u.descriptor, sizeof(USBDeviceDescriptor));
    result = __CtrlMsgInt(fd, USB_REQUEST_FROM_DEVICE, USB_REQUEST_GET_DESCRIPTOR, USB_SWAP16(USB_DESCRIPTOR_DEVICE),
                          0, sizeof(USBDeviceDescriptor), request->u.descriptor, NULL, NULL, FALSE);
    if (result < 0) {
        USB_ERR("Failed __CtrlMsg: %d", result);
        goto done;
    }

    USB_LOG("GetDevDescr: %d\n", result);
    *descriptor = *(USBDeviceDescriptor*)request->u.descriptor;

done:
    FreeBuffer(request);
    return result;
}

IOSError IUSB_GetDevDescrAsync(IOSFd fd, USBDeviceDescriptor* descriptor, USBCallback callback, void* arg) {
    IOSError result = IOS_ERROR_OK;
    USBRequest* request;

    USB_LOG("GetDevDescr - _GetDescrCb\n");

    request = AllocBuffer(USB_ROUND_UP(sizeof(USBRequest)));
    if (request == NULL) {
        USB_ERR("GetDevDescrAsync: Not enough memory\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto done;
    }

    memset(request, 0, sizeof(USBRequest));
    request->callback = callback;
    request->arg = arg;
    request->bufferCount = 0;
    request->output = descriptor;

    result = IUSB_ReadCtrlMsgAsync(fd, USB_REQUEST_FROM_DEVICE, USB_REQUEST_GET_DESCRIPTOR,
                                   USB_SWAP16(USB_DESCRIPTOR_DEVICE), 0, sizeof(USBDeviceDescriptor),
                                   request->u.descriptor, DescriptorCallback, request);
    if (result < 0) {
        FreeBuffer(request);
        goto done;
    }

done:
    return result;
}

IOSError IUSB_SuspendDevice(IOSFd fd) {
    return IOS_Ioctl(fd, USB_IOCTL_SUSPEND, NULL, 0, NULL, 0);
}

IOSError IUSB_ResumeDevice(IOSFd fd) {
    return IOS_Ioctl(fd, USB_IOCTL_RESUME, NULL, 0, NULL, 0);
}

IOSError IUSB_ResetDevice(IOSFd fd) {
    return IOS_Ioctl(fd, USB_IOCTL_RESET, NULL, 0, NULL, 0);
}

IOSError IUSB_GetRhDesca(IOSFd fd, u32* descriptor) {
    IOSError result = IOS_ERROR_OK;
    u32* buffer;

    if (descriptor == NULL) {
        result = IOS_ERROR_INVALID;
        goto done;
    }

    buffer = AllocBuffer(USB_ROUND_UP(sizeof(u32)));
    if (buffer == NULL) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto done;
    }

    result = IOS_Ioctl(fd, USB_IOCTL_ROOT_HUB_DESCRIPTOR, NULL, 0, buffer, sizeof(u32));
    *descriptor = *buffer;
    FreeBuffer(buffer);

done:
    return result;
}

static IOSError PortStatusIoctl(IOSFd fd, s32 command, void* port, u32 portSize, void* status, u32 statusSize,
                                u32 inCount, u32 outCount) {
    IOSError result;
    IOSIoVector* vectors;

    if (port == NULL || status == NULL) {
        result = IOS_ERROR_INVALID;
        goto done;
    }

    vectors = AllocBuffer(USB_ROUND_UP(sizeof(IOSIoVector)) * 2);
    if (vectors == NULL) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto done;
    }

    vectors[0].base = port;
    vectors[0].length = portSize;
    vectors[1].base = status;
    vectors[1].length = statusSize;

    result = IOS_Ioctlv(fd, command, inCount, outCount, vectors);
    FreeBuffer(vectors);

done:
    return result;
}

IOSError IUSB_GetRhPortStatus(IOSFd fd, u8 port, u32* status) {
    IOSError result;
    u8* portBuffer;
    u32* statusBuffer;

    portBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u8)));
    statusBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u32)));
    if (portBuffer == NULL || statusBuffer == NULL) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto done;
    }

    *portBuffer = port;
    result = PortStatusIoctl(fd, USB_IOCTLV_GET_PORT_STATUS, portBuffer, sizeof(u8), statusBuffer, sizeof(u32), 1, 1);
    *status = *statusBuffer;

done:
    FreeBuffer(portBuffer);
    FreeBuffer(statusBuffer);
    return result;
}

IOSError IUSB_SetRhPortStatus(IOSFd fd, u8 port, u32 status) {
    IOSError result;
    u8* portBuffer;
    u32* statusBuffer;

    portBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u8)));
    statusBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u32)));
    if (portBuffer == NULL || statusBuffer == NULL) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto done;
    }

    *portBuffer = port;
    *statusBuffer = status;
    result = PortStatusIoctl(fd, USB_IOCTLV_SET_PORT_STATUS, portBuffer, sizeof(u8), statusBuffer, sizeof(u32), 2, 0);

done:
    FreeBuffer(portBuffer);
    FreeBuffer(statusBuffer);
    return result;
}

IOSError IUSB_DeviceRemovalNotifyAsync(IOSFd fd, IOSIpcCallback callback, void* arg) {
    IOSError result;

    USB_LOG("DeviceRemovalNotifyAsync\n");
    result = IOS_IoctlAsync(fd, USB_IOCTL_NOTIFY_REMOVAL, NULL, 0, NULL, 0, callback, arg);
    return result;
}

static IOSError CheckIsoTransfer(USBIsoTransfer* transfer, u16* totalSize) {
    IOSError result = IOS_ERROR_INVALID;

    if (transfer == NULL || transfer->data == NULL || transfer->packetCount == 0 ||
        transfer->packetCount > USB_MAX_ISO_PACKETS || transfer->packetSizes == NULL) {
        goto done;
    }

    {
        u32 i;

        *totalSize = 0;
        for (i = 0; i < transfer->packetCount; i++) {
            if (transfer->packetSizes[i] > USB_MAX_ISO_PACKET_SIZE) {
                USB_ERR("packet %u too big: %u\n", i, transfer->packetSizes[i]);
                goto done;
            }
            *totalSize += transfer->packetSizes[i];
        }
    }

    result = IOS_ERROR_OK;

done:
    return result;
}

IOSError IUSB_IsoMsgAsync(IOSFd fd, u8 endpoint, USBIsoTransfer* transfer, USBIsoCallback callback, void* arg) {
    IOSError result = IOS_ERROR_OK;
    u8* endpointBuffer;
    u8* countBuffer;
    u16* sizeBuffer;
    IOSIoVector* vectors;
    USBRequest* request;
    u16 totalSize;

    if (endpoint == 0 || callback == NULL || CheckIsoTransfer(transfer, &totalSize) < 0) {
        USB_ERR("Invalid parameters for ISO transfer request\n");
        result = IOS_ERROR_INVALID;
        goto done;
    }

    vectors = AllocBuffer(USB_ROUND_UP(sizeof(IOSIoVector)) * 5);
    endpointBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u8)));
    sizeBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u16)));
    countBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u8)));
    request = AllocBuffer(USB_ROUND_UP(sizeof(USBRequest)));
    if (vectors == NULL || endpointBuffer == NULL || sizeBuffer == NULL || request == NULL) {
        USB_ERR("IUSB_IsoMsgAsync: Not enough memory\n");
        result = IOS_ERROR_FAIL_ALLOC;
        FreeBuffer(request);
        goto cleanup;
    }

    memset(request, 0, sizeof(USBRequest));
    *endpointBuffer = endpoint;
    *sizeBuffer = totalSize;
    *countBuffer = transfer->packetCount;

    vectors[0].base = endpointBuffer;
    vectors[0].length = sizeof(u8);
    vectors[1].base = sizeBuffer;
    vectors[1].length = sizeof(u16);
    vectors[2].base = countBuffer;
    vectors[2].length = sizeof(u8);
    vectors[3].base = transfer->packetSizes;
    vectors[3].length = sizeof(u16) * transfer->packetCount;
    vectors[4].base = transfer->data;
    vectors[4].length = totalSize;

    DCFlushRange(endpointBuffer, USB_ROUND_UP(sizeof(u8)));
    DCFlushRange(sizeBuffer, USB_ROUND_UP(sizeof(u16)));
    DCFlushRange(countBuffer, USB_ROUND_UP(sizeof(u8)));
    DCFlushRange(vectors, USB_ROUND_UP(sizeof(IOSIoVector)) * 5);

    request->isoCallback = callback;
    request->transfer = transfer;
    request->arg = arg;
    request->bufferCount = 4;
    request->buffers[0] = endpointBuffer;
    request->buffers[1] = sizeBuffer;
    request->buffers[2] = countBuffer;
    request->buffers[3] = vectors;

    result = IOS_IoctlvAsync(fd, USB_IOCTLV_ISOCHRONOUS, 3, 2, vectors, _intrBlkCtrlIsoCb, request);
    if (result < 0) {
        FreeBuffer(request);
        goto cleanup;
    }
    goto done;

cleanup:
    FreeBuffer(endpointBuffer);
    FreeBuffer(sizeBuffer);
    FreeBuffer(countBuffer);
    FreeBuffer(vectors);

done:
    return result;
}

IOSError IUSB_DeviceInsertionNotifyAsync(const char* path, u16 vendorId, u16 productId, USBCallback callback,
                                         void* arg) {
    IOSError result;
    IOSFd fd;
    IOSIoVector* vectors;
    u16* vendorBuffer;
    u16* productBuffer;
    USBRequest* request;

    if (path == NULL || vendorId == 0 || productId == 0) {
        result = IOS_ERROR_INVALID;
        goto done;
    }

    if ((fd = IOS_Open(path, IOS_OPEN_NONE)) < 0) {
        result = fd;
        USB_ERR("Open(%s) failed\n", path);
        goto done;
    }

    vectors = AllocBuffer(USB_ROUND_UP(sizeof(IOSIoVector)) * 2);
    productBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u16)));
    vendorBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u16)));
    request = AllocBuffer(USB_ROUND_UP(sizeof(USBRequest)));
    if (vectors == NULL || productBuffer == NULL || vendorBuffer == NULL || request == NULL) {
        USB_ERR("getDeviceList: Not enough memory\n");
        result = IOS_ERROR_FAIL_ALLOC;
        goto cleanup;
    }

    // The original clears the request twice
    memset(request, 0, sizeof(USBRequest));
    memset(request, 0, sizeof(USBRequest));
    *vendorBuffer = vendorId;
    *productBuffer = productId;

    vectors[0].base = vendorBuffer;
    vectors[0].length = sizeof(u16);
    vectors[1].base = productBuffer;
    vectors[1].length = sizeof(u16);

    DCFlushRange(vendorBuffer, USB_ROUND_UP(sizeof(u16)));
    DCFlushRange(productBuffer, USB_ROUND_UP(sizeof(u16)));
    DCFlushRange(vectors, USB_ROUND_UP(sizeof(IOSIoVector)) * 2);

    request->callback = callback;
    request->arg = arg;
    request->bufferCount = 3;
    request->buffers[0] = vendorBuffer;
    request->buffers[1] = productBuffer;
    request->buffers[2] = vectors;

    result = IOS_IoctlvAsync(fd, USB_IOCTLV_NOTIFY_INSERTION, 2, 0, vectors, _intrBlkCtrlIsoCb, request);
    if (result < 0) {
        goto cleanup;
    }

    IOS_Close(fd);
    goto done;

cleanup:
    FreeBuffer(vendorBuffer);
    FreeBuffer(productBuffer);
    FreeBuffer(vectors);
    FreeBuffer(request);

done:
    return result;
}

IOSError IUSB_DeviceClassInsertionNotifyAsync(const char* path, u8 deviceClass, USBCallback callback, void* arg) {
    IOSError result;
    IOSFd fd;
    IOSIoVector* vectors;
    u8* classBuffer;
    USBRequest* request;

    if (path == NULL || deviceClass == 0) {
        OSReport("Invalid path or devClass in insertion notification call\n");
        result = IOS_ERROR_INVALID;
        goto done;
    }

    if ((fd = IOS_Open(path, IOS_OPEN_NONE)) < 0) {
        result = fd;
        OSReport("Open(%s) failed\n", path);
        goto done;
    }

    vectors = AllocBuffer(USB_ROUND_UP(sizeof(IOSIoVector)) * 2);
    classBuffer = AllocBuffer(USB_ROUND_UP(sizeof(u8)));
    request = AllocBuffer(USB_ROUND_UP(sizeof(USBRequest)));
    *classBuffer = deviceClass;

    vectors[0].base = classBuffer;
    vectors[0].length = sizeof(u8);

    DCFlushRange(classBuffer, USB_ROUND_UP(sizeof(u8)));
    DCFlushRange(vectors, USB_ROUND_UP(sizeof(IOSIoVector)) * 2);

    request->callback = callback;
    request->arg = arg;
    request->bufferCount = 2;
    request->buffers[0] = classBuffer;
    request->buffers[1] = vectors;

    result = IOS_IoctlvAsync(fd, USB_IOCTLV_NOTIFY_CLASS_INSERTION, 1, 0, vectors, _intrBlkCtrlIsoCb, request);
    IOS_Close(fd);

done:
    return result;
}

// Unused in the game: only its messages remain, so the body is a reconstruction.
IOSError IUSB_RegisterInsertionNotifyWithIdAsync(const char* path, u16 vendorId, u16 productId, USBCallback callback,
                                                 void* arg) {
    IOSFd fd;
    USBRequest* request = AllocBuffer(USB_ROUND_UP(sizeof(USBRequest)));

    if (request == NULL) {
        USB_ERR("%s: Not enough memory\n", __FUNCTION__);
        return IOS_ERROR_FAIL_ALLOC;
    }
    FreeBuffer(request);

    fd = OpenPath(path);
    if (fd < 0) {
        USB_ERR("Failed to open %s: %d\n", path, fd);
        return fd;
    }
    IOS_Close(fd);

    return IUSB_DeviceInsertionNotifyAsync(path, vendorId, productId, callback, arg);
}
