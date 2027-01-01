#include "revolution/bte_hid.h"

HiddControl gHidDevice;

void hidd_proc_repage_timeout(void) {
    HIDD_LOG(DEBUG, LogMsg_0(HIDD_TRACE | BT_TRACE_DEBUG, "hidd_proc_repage_timeout"));
    gHidDevice.tries++;
    if (hidd_conn_initiate() != HID_OK) {
        if (gHidDevice.tries > 15) {
            gHidDevice.isConnected = FALSE;
            (*gHidDevice.callback)(HIDD_EVENT_CLOSE, 0, NULL);
        } else {
            btu_start_timer(&gHidDevice.connection.timer, BTU_TIMER_USER, 1);
        }
    } else {
        (*gHidDevice.callback)(HIDD_EVENT_RETRY, gHidDevice.tries, NULL);
    }
}
