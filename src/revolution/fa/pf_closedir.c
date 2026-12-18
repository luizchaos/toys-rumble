#include <revolution/fa.h>

int pf2_closedir(PF_DIR* dir) {
    return PFAPI_convertReturnValue(PFDIR_closedir(dir));
}
