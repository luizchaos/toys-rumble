#include <revolution/fa.h>

int pf2_rmvvol(char drive) {
    return PFAPI_convertReturnValue(PFVOL_rmvvol(drive));
}
