#include "revolution/bte_hid.h"

u8 hidd_conn_initiate(void) {
    HidConnection* connection = &gHidDevice.connection;

    HIDD_LOG(EVENT, LogMsg_0(HIDD_TRACE | BT_TRACE_EVENT, "HID - Originate started"));
    connection->control = 0;
    connection->interrupt = 0;
    connection->flags = HID_FLAG_IS_OUT;
    if ((connection->control = L2CA_ConnectReq(HID_SERVICE_CONTROL, gHidDevice.host)) == 0) {
        HIDD_LOG(WARNING, LogMsg_0(HIDD_TRACE | BT_TRACE_WARNING, "HID - Originate failed"));
        return HID_CHANNEL_FAILED;
    }

    connection->state = HID_STATE_CONTROL;
    return HID_OK;
}
