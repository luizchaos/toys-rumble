#include <revolution/fa.h>

int pf2_unregctx(void) {
    return PFAPI_convertReturnValue(PFVOL_unregctx());
}
