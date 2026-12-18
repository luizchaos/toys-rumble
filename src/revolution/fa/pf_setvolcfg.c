#include <revolution/fa.h>

int pf2_setvolcfg(char drive, PF_VOL_CFG* cfg) {
    return PFAPI_convertReturnValue(PFVOL_setvolcfg(drive, cfg));
}
