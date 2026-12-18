#include <revolution/fa.h>

int pf2_readdir(PF_DIR* dir, PF_DIRENT* entry) {
    return PFAPI_convertReturnValue(PFDIR_readdir(dir, entry));
}
