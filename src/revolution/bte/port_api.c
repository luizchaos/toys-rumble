#include "revolution/bte_serial.h"

#include <string.h>

// The start of the serial ports

void RFCOMM_Init(void) {
    memset(&gRfc, 0, sizeof(gRfc));
    gRfc.lastLink = RFC_LINKS;
    gRfc.traceLevel = BT_LEVEL_DEBUG;
    rfcomm_l2cap_if_init();
}
