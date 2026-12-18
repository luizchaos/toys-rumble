#include <revolution/fa.h>

s32 pf2_getvolcfg(s8 drive, PF_VOL_CFG* cfg) {
    return PFAPI_convertReturnValue(PFVOL_getvolcfg(drive, cfg));
}
