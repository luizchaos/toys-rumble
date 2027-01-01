#include "revolution/fa_system.h"

int pf2_fstat(const char* path, PF_STAT* stat) {
    s32 error;
    FaString pathString;
    error = FaStringInit(&pathString, (const s8*)path, FA_ENCODING_NARROW);
    if (error == 0) {
        error = FaDirGetStat(&pathString, stat);
    } else {
        gFaVolumeSet.lastError = error;
    }
    return PFAPI_convertReturnValue(error);
}
