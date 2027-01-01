#include "revolution/bte_gap.h"

#include <string.h>

void GAP_Init(void) {
    memset(&gGap, 0, sizeof(gGap));
    gGap.managerCallbacks[0] = &gap_btm_cback0;
    gGap.managerCallbacks[1] = &gap_btm_cback1;
    gGap.traceLevel = BT_LEVEL_DEBUG;
    gap_conn_init();
}
