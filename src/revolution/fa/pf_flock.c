#include <revolution/fa.h>

s32 pf2_flock(PF_FILE* file, u32 mode) {
    return PFAPI_convertReturnValue(PFFILE_flock(file, mode | 8));
}
