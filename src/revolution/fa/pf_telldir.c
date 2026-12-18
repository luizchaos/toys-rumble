#include <revolution/fa.h>

int pf2_telldir(PF_DIR* dir, u32* offset) {
    return PFAPI_convertReturnValue(PFDIR_telldir(dir, offset));
}
