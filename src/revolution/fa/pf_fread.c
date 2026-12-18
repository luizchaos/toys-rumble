#include <revolution/fa.h>

u32 pf2_fread(void* buf, u32 size, u32 count, PF_FILE* file) {
    u32 result;
    PFFILE_fread(buf, size, count, file, &result);
    return result;
}
