#include <revolution/fa.h>

s32 pf2_devinf(s8 drive, PF_DEV_INF* info) {
    return PFAPI_convertReturnValue(PFVOL_getdev(drive, info));
}
