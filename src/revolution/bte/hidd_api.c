#include "revolution/bte_hid.h"

#include <string.h>

void HID_DevInit(void) {
    memset(&gHidDevice, 0, sizeof(gHidDevice));
    gHidDevice.controlConfig.hasMtu = TRUE;
    gHidDevice.controlConfig.mtu = 64;
    gHidDevice.interruptConfig.hasMtu = TRUE;
    gHidDevice.interruptConfig.mtu = 64;
    gHidDevice.connection.timer.param = (u32)&hidd_proc_repage_timeout;
    gHidDevice.traceLevel = BT_LEVEL_NONE;
}
