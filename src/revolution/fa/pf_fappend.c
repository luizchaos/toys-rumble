#include <revolution/fa.h>

u32 pf2_fappend(PF_FILE* file, u32 count) {
    u32 result;
    PFFILE_fappend(file, count, &result);
    return result;
}
