#include <revolution/fa.h>

int pf2_derrnum(s8 drive) {
    return PFAPI_convertDriverError(PFVOL_derrnum(drive));
}
