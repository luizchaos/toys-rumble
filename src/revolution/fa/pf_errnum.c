#include <revolution/fa.h>

int pf2_errnum(void) {
    return PFAPI_convertError(PFVOL_errnum());
}
