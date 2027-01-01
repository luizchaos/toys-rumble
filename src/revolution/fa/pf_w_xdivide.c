#include "revolution/fa_system.h"

int pf2_w_xdivide(const u16* path, const u16* newPath, u32 offset) {
    s32 error;
    FaString pathString;
    FaString newPathString;
    error = FaStringInit(&pathString, (const s8*)path, FA_ENCODING_UNICODE);
    error |= FaStringInit(&newPathString, (const s8*)newPath, FA_ENCODING_UNICODE);
    if (error == 0) {
        error = FaFileDivide(&pathString, &newPathString, offset);
    } else {
        gFaVolumeSet.lastError = error;
    }
    return PFAPI_convertReturnValue(error);
}
