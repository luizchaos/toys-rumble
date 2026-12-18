#include <revolution/fa.h>

s32 pf2_feof(PF_FILE* file) {
    return PFAPI_convertReturnValue4feof(PFFILE_feof(file));
}
