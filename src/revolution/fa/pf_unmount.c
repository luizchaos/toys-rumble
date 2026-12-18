#include <revolution/fa.h>

int pf2_unmount(char drive, u32 mode) {
    return PFAPI_convertReturnValue4unmount(PFVOL_unmount(drive, mode));
}
