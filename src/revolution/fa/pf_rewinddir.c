#include <revolution/fa.h>

int pf2_rewinddir(PF_DIR* dir) {
    return PFAPI_convertReturnValue(PFDIR_seekdir(dir, 0));
}
