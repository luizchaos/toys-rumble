#include <revolution/fa.h>

int pf2_setencode(u32 mode) {
    return PFAPI_convertReturnValue(PFVOL_setencode(mode));
}
