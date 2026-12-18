#include <revolution/fa.h>

s32 pf2_fsnext(PF_DTA* dta) {
    return PFAPI_convertReturnValue(PFDIR_fsnext(dta));
}
