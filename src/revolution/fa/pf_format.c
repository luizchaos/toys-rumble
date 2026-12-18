#include <revolution/fa.h>

s32 pf2_format(s8 drive, const char* param) {
    return PFAPI_convertReturnValue(PFVOL_format(drive, (u8*)param));
}
