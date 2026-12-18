#include <revolution/fa.h>

int pf2_setclstlink(char drive, u32 mode, PF_CLUSTER_LINK* link) {
    return PFAPI_convertReturnValue(PFVOL_setclstlink(drive, mode, link));
}
