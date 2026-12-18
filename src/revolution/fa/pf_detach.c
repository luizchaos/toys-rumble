#include <revolution/fa.h>

int pf2_detach(s8 drive) {
    return PFAPI_convertReturnValue(PFVOL_detach(drive));
}
