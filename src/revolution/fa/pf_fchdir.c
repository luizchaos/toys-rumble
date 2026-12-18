#include <revolution/fa.h>

s32 pf2_fchdir(PF_DIR* dir) {
    return PFAPI_convertReturnValue(PFDIR_fchdir(dir));
}
