#include <revolution/fa.h>

s32 pf2_fseek(PF_FILE* file, s32 offset, int origin) {
    return PFAPI_convertReturnValue(PFFILE_fseek(file, offset, origin));
}
