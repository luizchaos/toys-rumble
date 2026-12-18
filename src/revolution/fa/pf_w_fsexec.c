#include <revolution/fa.h>

s32 pf2_w_fsexec(PF_DTA* dta, u32 mode, u8 attr) {
    return PFAPI_convertReturnValue(PFDIR_fsexec(dta, mode, attr));
}
