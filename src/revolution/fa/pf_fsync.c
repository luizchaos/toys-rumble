#include <revolution/fa.h>

s32 pf2_fsync(PF_FILE* file) {
    return PFAPI_convertReturnValue(PFFILE_fsync(file));
}
