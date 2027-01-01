#include "revolution/fa_system.h"

int pf2_iswriteprotected(s8 drive) {
    u32 isProtected = 0;
    s32 error = FaVolumeIsProtected(drive, &isProtected);
    if (error == 0) {
        return isProtected;
    }
    return PFAPI_convertReturnValue(error);
}
