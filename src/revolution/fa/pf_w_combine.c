#include "revolution/fa_system.h"

int pf2_w_combine(const u16* path, const u16* addedPath) {
    s32 error;
    FaString pathString;
    FaString addedPathString;
    error = FaStringInit(&pathString, (const s8*)path, FA_ENCODING_UNICODE);
    error |= FaStringInit(&addedPathString, (const s8*)addedPath, FA_ENCODING_UNICODE);
    if (error == 0) {
        error = FaFileCombine(&pathString, &addedPathString);
    } else {
        gFaVolumeSet.lastError = error;
    }
    return PFAPI_convertReturnValue(error);
}
