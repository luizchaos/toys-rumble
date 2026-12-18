#include <revolution/fa.h>

int pf2_sync(char drive, u32 mode) {
    return PFAPI_convertReturnValue(PFVOL_sync(drive, mode));
}
