#include <revolution/fa.h>

s32 pf2_finfo(PF_FILE* file, PF_INFO* info) {
    return PFAPI_convertReturnValue(PFFILE_finfo(file, info));
}
