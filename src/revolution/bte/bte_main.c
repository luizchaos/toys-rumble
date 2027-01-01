#include "revolution/bte_internal.h"
#include "revolution/os.h"
#include "revolution/os/OSAlarm.h"
#include "revolution/os/OSTime.h"

u8 gBtStack[0x1000] __attribute__((aligned(32)));
OSAlarm gBtAlarm __attribute__((aligned(8)));
void (*gBtCloseCallback)(tBTA_STATUS status);
volatile u8 gBtHasNoLog;
BtUsbIds gBtUsbIds = {0x0A5C, 0x2101}; // Nothing uses them

u8 BTA_DmIsDeviceUp(void);

void BTUInterruptHandler(OSAlarm* alarm, OSContext* context) {
    OSSwitchFiber((u32)btu_task_msg_handler, (u32)gBtStack + sizeof(gBtStack));
}

u8 BTA_Init(void) {
    gBtCloseCallback = NULL;
    GKI_init();
    GKI_enable();
    BTE_Init();
    gBtTransport = (BtTransport*)&gBtUsbTransport;
    gBtTransportIds = &gBtUsbIds;
    bte_hcisu_task(0);
    while (gBtIsWaitingUsb) {
        GKI_delay(100);
    }
    btu_task_init();
    OSCreateAlarm(&gBtAlarm);
    OSSetPeriodicAlarm(&gBtAlarm, OSGetTime(), OSMillisecondsToTicks(2), BTUInterruptHandler);
    GKI_run(NULL);
    while (!BTA_DmIsDeviceUp()) {
        GKI_delay(2000);
    }
    return 0;
}

void BTA_CleanUp(void (*p_cb)(tBTA_STATUS status)) {
    gBtCloseCallback = p_cb;
    OSCancelAlarm(&gBtAlarm);
    bte_hcisu_close();
    GKI_shutdown();
}

void bta_usb_close_evt(s8 status) {
    if (gBtCloseCallback) {
        if (status >= 0) {
            gBtCloseCallback(BTA_SUCCESS);
        } else {
            gBtCloseCallback(BTA_FAILURE);
        }
    }
}
