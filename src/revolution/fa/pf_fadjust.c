#include <revolution/fa.h>

s32 pf2_fadjust(PF_FILE* file) {
    return PFAPI_convertReturnValue(PFFILE_fadjust(file));
}
