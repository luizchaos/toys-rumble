#include "revolution/fa_system.h"

int pf2_w_createdir(const u16* path, s32 mode, PF_DTA* dta) {
    s32 error;
    FaString pathString;
    error = FaStringInit(&pathString, (const s8*)path, FA_ENCODING_UNICODE);
    if (error == 0) {
        error = FaDirCreate(&pathString, mode, dta);
    } else {
        gFaVolumeSet.lastError = error;
    }
    return PFAPI_convertReturnValue(error);
}
