#include <revolution/fa.h>

int pf2_regctx(void) {
    return PFAPI_convertReturnValue(PFVOL_regctx());
}
