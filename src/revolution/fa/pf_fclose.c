#include <revolution/fa.h>

s32 pf2_fclose(PF_FILE* file) {
    return PFAPI_convertReturnValue(PFFILE_fclose(file));
}
