#include <revolution/fa.h>

int pf2_mount(char drive) {
    return PFAPI_convertReturnValue(PFVOL_mount(drive));
}
