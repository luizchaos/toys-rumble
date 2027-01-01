#include "revolution/fa_system.h"

PF_FILE* pf2_w_create(const u16* path, int mode) {
    PF_FILE* file;
    FaString pathString;
    s32 error;
    error = FaStringInit(&pathString, (const s8*)path, FA_ENCODING_UNICODE);
    if (error == 0) {
        error = FaFileOpen(&pathString, FA_OPEN_WRITE | FA_OPEN_UPDATE | FA_OPEN_NEW, &file);
    } else {
        gFaVolumeSet.lastError = error;
    }
    return PFAPI_convertReturnValue2NULL(error, file);
}
