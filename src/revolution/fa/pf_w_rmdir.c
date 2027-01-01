#include "revolution/fa_system.h"

int pf2_w_rmdir(const u16* path) {
    s32 error;
    FaString pathString;
    error = FaStringInit(&pathString, (const s8*)path, FA_ENCODING_UNICODE);
    if (error == 0) {
        error = FaDirRemove(&pathString);
    } else {
        gFaVolumeSet.lastError = error;
    }
    return PFAPI_convertReturnValue(error);
}
