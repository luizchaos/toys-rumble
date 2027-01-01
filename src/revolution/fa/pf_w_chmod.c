#include "revolution/fa_system.h"

int pf2_w_chmod(const u16* path, int attributes) {
    s32 error;
    FaString pathString;
    error = FaStringInit(&pathString, (const s8*)path, FA_ENCODING_UNICODE);
    if (error == 0) {
        error = FaDirChmodFile(&pathString, attributes);
    } else {
        gFaVolumeSet.lastError = error;
    }
    return PFAPI_convertReturnValue(error);
}
