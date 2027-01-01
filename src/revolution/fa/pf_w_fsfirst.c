#include "revolution/fa_system.h"

int pf2_w_fsfirst(const u16* path, u8 attributes, PF_DTA* dta) {
    s32 error;
    FaString pathString;
    error = FaStringInit(&pathString, (const s8*)path, FA_ENCODING_UNICODE);
    if (error == 0) {
        error = FaSearchFirst(&pathString, attributes, dta);
    } else {
        gFaVolumeSet.lastError = error;
    }
    return PFAPI_convertReturnValue(error);
}
