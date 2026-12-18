#include <revolution/fa.h>

int pf2_settailbuf(char drive, u32 size, PF_TAIL_BUF* buf) {
    return PFAPI_convertReturnValue(PFVOL_settailbuf(drive, size, buf));
}
