#include "revolution/bte_internal.h"
#include "revolution/bte_l2cap.h"
#include "revolution/ipc.h"
#include "revolution/os.h"
#include "revolution/usb.h"
#include <string.h>

// The Bluetooth module of the console, on the USB port. The callbacks run the stack in stacks of their own.

#define VENDOR_NINTENDO 0x057E
#define PRODUCT_MODULE 0x0305

#define REQUEST_CLASS_DEVICE 0x20
#define MAX_PENDING 5
#define RESERVED_SIZE 0x28

#define ALIGN_DATA(message) ((u8*)(((u32)((message) + 1) + 32 - 1) & ~(32 - 1)))

enum {
    STATE_CLOSED = 0,
    STATE_OPEN = 2,
    STATE_REGISTERED = 4,
    STATE_UNREGISTERED = 5,
};

typedef struct Usb {
    IOSFd fd;
    u8 _4[12];
    u8 bulkOut;
    u8 bulkIn;
    u8 interruptIn;
    u8 interruptOut;
    u32 vendor;
    u32 product;
    u8 commandPool;
    u8 aclPool;
    UusbCallback callback;
    UusbConfig* config;
    u8 traceState;
    u8 state;
    u8 _2A;
    u8 isReadingEvents;
    BtQueue bulkQueue;
    u8 bulkPending;
    BtQueue controlQueue;
    u8 controlPending;
} Usb;

static Usb sUsb;
u8 gBtUsbStack1[0x1000] __attribute__((aligned(32)));
u8 gBtUsbStack2[0x1000] __attribute__((aligned(32)));
volatile u32 gBtIsWaitingUsb = TRUE;
static IOSFd sFd = -1;
static u32 sOtherProduct;
static u32 sOtherVendor;
static u8 sHasOtherIds;
u32 gBtHasOtherPort;
u32 gBtOtherPort;
static u8 sIsTraceReady;
static u8 sIsDeviceFound;

static void OnEventRead(IOSError result, void* arg);
static void OnBulkRead(IOSError result, void* arg);

static void SetTraceState(u8 state) {
    sUsb.traceState = state;
    sIsTraceReady = TRUE;
}

static void DeleteCommandPool(void) {
    GKI_delete_pool(sUsb.commandPool);
    sUsb.commandPool = GKI_NO_POOL;
}

static void DeleteAclPool(void) {
    GKI_delete_pool(sUsb.aclPool);
    sUsb.aclPool = GKI_NO_POOL;
}

static void OnClosed(IOSError result, void* arg) {
    sUsb.fd = 0;
    sUsb.bulkOut = 0;
    sUsb.bulkIn = 0;
    sUsb.interruptIn = 0;
    sUsb.interruptOut = 0;
    sIsDeviceFound = FALSE;
    IUSB_CloseLib();
    GKI_disable();
    sUsb.state = STATE_UNREGISTERED;
    sUsb.traceState = 0;
    sIsTraceReady = FALSE;
    GKI_enable();
    if (sUsb.callback) {
        sUsb.callback(UUSB_ON_CLOSE, (s8)result);
    }
}

static void ReadEvents(void) {
    BT_HDR* message;
    u8* data;
    IOSError error;
    do {
        message = (BT_HDR*)GKI_getpoolbuf(sUsb.commandPool);
    } while (!message);
    message->event = BT_EVENT_HCI;
    message->len = 0;
    data = ALIGN_DATA(message);
    message->offset = (u16)(data - (u8*)(message + 1));
    error = IUSB_ReadIntrMsgAsync(sUsb.fd, sUsb.interruptIn,
                                  GKI_get_buf_size(message) - RESERVED_SIZE - message->offset, (char*)data, OnEventRead,
                   message);
    if (error != 0) {
        GKI_freebuf(message);
    }
    sUsb.isReadingEvents = TRUE;
}

static void ReadBulk(void) {
    BT_HDR* message;
    u8* data;
    IOSError error;
    do {
        message = (BT_HDR*)GKI_getpoolbuf(sUsb.aclPool);
    } while (!message);
    message->event = BT_EVENT_ACL_DATA;
    message->len = 0;
    data = ALIGN_DATA(message);
    message->offset = (u16)(data - (u8*)(message + 1));
    error = IUSB_ReadBlkMsgAsync(sUsb.fd, sUsb.bulkIn, GKI_get_buf_size(message) - RESERVED_SIZE - message->offset,
                                 (char*)data, OnBulkRead,
                   message);
    if (error != 0) {
        GKI_freebuf(message);
    }
}

static void OnEventRead(IOSError result, void* arg) {
    u32 _unused = 0;
    u32 size;
    void* copy = NULL;
    BT_HDR* message = (BT_HDR*)arg;
    size = 0;
    sUsb.isReadingEvents = FALSE;
    if (sUsb.state != STATE_OPEN) {
        GKI_freebuf(message);
        DeleteCommandPool();
        return;
    }
    if (message == NULL) {
        goto end;
    }
    if (result <= 0) {
        GKI_freebuf(message);
        goto end;
    }
    copy = GKI_getpoolbuf(GKI_POOL_COMMAND);
    if (!copy) {
        GKI_freebuf(message);
        goto end;
    }
    message->event = BT_EVENT_HCI;
    message->len = (u16)result;
    size = sizeof(BT_HDR) + message->len + message->offset;
    size = (size >> 2 << 2) + 4;
    memcpy(copy, message, size);
    OSSwitchFiberEx((u32)copy, 0, 0, 0, (u32)bta_ci_hci_msg_handler, (u32)(gBtUsbStack1 + sizeof(gBtUsbStack1)));
    GKI_freebuf(message);
end:
    ReadEvents();
}

static void OnBulkRead(IOSError result, void* arg) {
    u32 size;
    void* copy = NULL;
    BT_HDR* message = (BT_HDR*)arg;
    size = 0;
    if (sUsb.state != STATE_OPEN) {
        GKI_freebuf(message);
        DeleteAclPool();
        return;
    }
    if (result <= 0) {
        GKI_freebuf(message);
        goto end;
    }
    message->len = (u16)result;
    copy = GKI_getpoolbuf(GKI_POOL_ACL);
    if (!copy) {
        GKI_freebuf(message);
        goto end;
    }
    size = sizeof(BT_HDR) + message->len + message->offset;
    size = (size >> 2 << 2) + 4;
    memcpy(copy, message, size);
    copy = l2cap_link_chk_pkt_start((BT_HDR*)copy);
    if (copy != NULL && l2cap_link_chk_pkt_end()) {
        OSSwitchFiberEx((u32)copy, 0, 0, 0, (u32)bta_ci_hci_msg_handler, (u32)(gBtUsbStack2 + sizeof(gBtUsbStack2)));
    }
    GKI_freebuf(message);
end:
    ReadBulk();
}

static void OnControlWritten(IOSError result, void* arg) {
    BT_HDR* message;
    IOSError error;
    if (arg != NULL) {
        GKI_freebuf(arg);
        GKI_disable();
        sUsb.controlPending--;
        GKI_enable();
    }
    if (sUsb.controlPending >= MAX_PENDING) {
        return;
    }
    if (sUsb.controlQueue.count == 0) {
        return;
    }
    message = (BT_HDR*)GKI_dequeue(&sUsb.controlQueue);
    error = IUSB_WriteCtrlMsgAsync(sUsb.fd, REQUEST_CLASS_DEVICE, 0, 0, 0, message->len,
                                   (char*)(message + 1) + message->offset, OnControlWritten, message);
    if (error < 0) {
        GKI_enqueue_head(&sUsb.controlQueue, message);
    } else {
        GKI_disable();
        sUsb.controlPending++;
        GKI_enable();
    }
}

static void OnBulkWritten(IOSError result, void* arg) {
    BT_HDR* message;
    IOSError error;
    if (arg != NULL) {
        GKI_freebuf(arg);
        GKI_disable();
        sUsb.bulkPending--;
        GKI_enable();
    }
    if (sUsb.bulkPending >= MAX_PENDING) {
        return;
    }
    if (sUsb.bulkQueue.count == 0) {
        return;
    }
    message = (BT_HDR*)GKI_dequeue(&sUsb.bulkQueue);
    error = IUSB_WriteBlkMsgAsync(sUsb.fd, sUsb.bulkOut, message->len, (char*)(message + 1) + message->offset,
                                  OnBulkWritten, message);
    if (error < 0) {
        GKI_enqueue_head(&sUsb.bulkQueue, message);
    } else {
        GKI_disable();
        sUsb.bulkPending++;
        GKI_enable();
    }
}

static IOSError OpenDevice(u32 vendor, u32 product) {
    IOSError error;
    if (gBtHasOtherPort == TRUE) {
        if (gBtOtherPort == 0) {
            error = IUSB_OpenDeviceIds("oh0", (u16)vendor, (u16)product, &sUsb.fd);
        } else if (gBtOtherPort == 1) {
            error = IUSB_OpenDeviceIds("oh1", (u16)vendor, (u16)product, &sUsb.fd);
        }
    } else {
        error = IUSB_OpenDeviceIds("oh1", (u16)vendor, (u16)product, &sUsb.fd);
    }
    if (error >= 0) {
        sFd = error;
    }
    return error;
}

void UUSB_Register(UusbConfig* config) {
    memset(&sUsb, 0, sizeof(sUsb));
    GKI_disable();
    sUsb.state = STATE_UNREGISTERED;
    GKI_enable();
    if (!sIsTraceReady) {
        SetTraceState(0);
    }
    if (IPCCltInit() != 0) {
        return;
    }
    if (IUSB_OpenLib() != 0) {
        return;
    }
    sUsb.config = config;
    if (sHasOtherIds == TRUE) {
        sUsb.vendor = sOtherVendor;
        sUsb.product = sOtherProduct;
    } else {
        sUsb.vendor = VENDOR_NINTENDO;
        sUsb.product = PRODUCT_MODULE;
    }
    sUsb.bulkOut = 0;
    sUsb.bulkIn = 0;
    sUsb.interruptIn = 0;
    sUsb.interruptOut = 0;
    if (OpenDevice(sUsb.vendor, sUsb.product) < 0) {
        return;
    }
    sUsb.bulkOut = 0x02;
    sUsb.bulkIn = 0x82;
    sUsb.interruptIn = 0x81;
    sUsb.interruptOut = 0;
    GKI_init_q(&sUsb.bulkQueue);
    sUsb.bulkPending = 0;
    GKI_init_q(&sUsb.controlQueue);
    sUsb.controlPending = 0;
    sUsb.commandPool = GKI_create_pool(GKI_COMMAND_SIZE, GKI_COMMAND_COUNT, GKI_RESTRICTED, NULL);
    sUsb.aclPool = GKI_create_pool(GKI_ACL_SIZE, GKI_ACL_COUNT, GKI_RESTRICTED, NULL);
    if (sUsb.commandPool == GKI_NO_POOL || sUsb.aclPool == GKI_NO_POOL) {
        return;
    }
    GKI_disable();
    sUsb.state = STATE_REGISTERED;
    GKI_enable();
    gBtIsWaitingUsb = TRUE;
}

void UUSB_Open(UusbConfig* config, UusbCallback callback) {
    if (sUsb.state != STATE_REGISTERED) {
        return;
    }
    if (sUsb.commandPool == GKI_NO_POOL || sUsb.aclPool == GKI_NO_POOL) {
        return;
    }
    GKI_disable();
    sUsb.callback = callback;
    sUsb.state = STATE_OPEN;
    GKI_enable();
    ReadEvents();
    ReadBulk();
    gBtIsWaitingUsb = FALSE;
}

u16 UUSB_Read(u8 port, void* data, u16 size) {
    return 0;
}

u16 UUSB_Write(u8 port, void* data, u16 size, void* arg) {
    u16 _unused = 0;
    IOSError error = 0;
    u8* buffer = NULL;
    BT_HDR* message = NULL;
    if (sUsb.state != STATE_OPEN) {
        return 0;
    }
    switch (port) {
    case UUSB_COMMAND:
        message = (BT_HDR*)GKI_getpoolbuf(sUsb.commandPool);
        if (message == NULL) {
            return 0;
        }
        message->len = size;
        buffer = ALIGN_DATA(message);
        message->offset = (u16)(buffer - (u8*)(message + 1));
        memcpy(buffer, data, size);
        if (sUsb.controlPending < MAX_PENDING && sUsb.controlQueue.count == 0) {
            error = IUSB_WriteCtrlMsgAsync(sUsb.fd, REQUEST_CLASS_DEVICE, 0, 0, 0, size, (char*)buffer,
                                           OnControlWritten, message);
        } else {
            GKI_enqueue(&sUsb.controlQueue, message);
            return 0;
        }
        if (error != 0) {
            GKI_freebuf(message);
        } else {
            GKI_disable();
            sUsb.controlPending++;
            GKI_enable();
        }
        break;
    case UUSB_ACL:
        message = (BT_HDR*)GKI_getpoolbuf(sUsb.aclPool);
        if (message == NULL) {
            return 0;
        }
        message->len = size;
        buffer = ALIGN_DATA(message);
        message->offset = (u16)(buffer - (u8*)(message + 1));
        memcpy(buffer, data, size);
        if (sUsb.bulkPending < MAX_PENDING && sUsb.bulkQueue.count == 0) {
            error = IUSB_WriteBlkMsgAsync(sUsb.fd, sUsb.bulkOut, size, (char*)buffer, OnBulkWritten, message);
        } else {
            GKI_enqueue(&sUsb.bulkQueue, message);
            return 0;
        }
        if (error != 0) {
            GKI_freebuf(message);
        } else {
            GKI_disable();
            sUsb.bulkPending++;
            GKI_enable();
        }
        break;
    case UUSB_SCO:
        break;
    }
    return (u16)error;
}

void UUSB_Close(void) {
    GKI_disable();
    sUsb.state = STATE_CLOSED;
    GKI_enable();
    if (sUsb.bulkQueue.count) {
        while (sUsb.bulkQueue.count) {
            GKI_freebuf(GKI_dequeue(&sUsb.bulkQueue));
        }
    }
    if (sUsb.controlQueue.count) {
        while (sUsb.controlQueue.count) {
            GKI_freebuf(GKI_dequeue(&sUsb.controlQueue));
        }
    }
    IUSB_CloseDeviceAsync(sUsb.fd, OnClosed, NULL);
}

void UUSB_Unregister(void) {
    IUSB_CloseLib();
    GKI_disable();
    sUsb.state = STATE_UNREGISTERED;
    sUsb.traceState = 0;
    sIsTraceReady = FALSE;
    GKI_enable();
}
