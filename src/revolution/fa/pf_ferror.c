#include <revolution/fa.h>

s32 pf2_ferror(PF_FILE* file) {
    return PFAPI_convertError(PFFILE_ferror(file));
}
