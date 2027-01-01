#include "revolution/fa_system.h"

int pf2_w_fstat(const u16* path, PF_STAT* stat) {
    s32 error;
    FaString pathString;
    error = FaStringInit(&pathString, (const s8*)path, FA_ENCODING_UNICODE);
    if (error == 0) {
        error = FaDirGetStat(&pathString, stat);
    } else {
        gFaVolumeSet.lastError = error;
    }
    return PFAPI_convertReturnValue(error);
}
