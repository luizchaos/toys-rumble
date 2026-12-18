#include <revolution/fa.h>

s32 pf2_getvol(s8 drive, PF_VOL_INF* info) {
    return PFAPI_convertReturnValue(PFVOL_getvol(drive, info));
}
