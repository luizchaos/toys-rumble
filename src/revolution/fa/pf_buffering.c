#include <revolution/fa.h>

int pf2_buffering(s8 drive, int mode) {
    return PFAPI_convertReturnValue(PFVOL_buffering(drive, mode));
}
