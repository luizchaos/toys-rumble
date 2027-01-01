#include "revolution/fa_system.h"

PF_FILE* pf2_w_fopen(const u16* path, const u16* mode) {
    u32 openMode;
    PF_FILE* file;
    FaString pathString;
    s32 error;
    openMode = FaParseWideMode(mode);
    if (openMode == 0) {
        gFaVolumeSet.lastError = FA_ERROR_PARAM;
        return NULL;
    }
    error = FaStringInit(&pathString, (const s8*)path, FA_ENCODING_UNICODE);
    if (error == 0) {
        error = FaFileOpen(&pathString, openMode, &file);
    } else {
        gFaVolumeSet.lastError = error;
    }
    return PFAPI_convertReturnValue2NULL(error, file);
}
