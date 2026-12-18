#include <revolution/fa.h>

int pf2_setcode(PF_CHARCODE* code) {
    return PFAPI_convertReturnValue(PFVOL_setcode(code));
}
