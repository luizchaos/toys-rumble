#include <revolution/fa.h>

int pf2_seekdir(PF_DIR* dir, u32 offset) {
    return PFAPI_convertReturnValue(PFDIR_seekdir(dir, offset));
}
