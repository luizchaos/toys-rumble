#include <revolution/fa.h>

int pf2_setupfsi(char drive, u32 flags) {
    return PFAPI_convertReturnValue(PFVOL_setupfsi(drive, flags));
}
