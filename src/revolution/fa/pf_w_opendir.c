#include "revolution/fa_system.h"

PF_DIR* pf2_w_opendir(const u16* path) {
    s32 error;
    FaString pathString;
    PF_DIR* dir;
    error = FaStringInit(&pathString, (const s8*)path, FA_ENCODING_UNICODE);
    if (error == 0) {
        error = FaDirOpen(&pathString, &dir);
    } else {
        gFaVolumeSet.lastError = error;
    }
    return PFAPI_convertReturnValue2NULL(error, dir);
}
