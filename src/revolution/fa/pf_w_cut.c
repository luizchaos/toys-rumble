#include "revolution/fa_system.h"

int pf2_w_cut(const u16* path, u32 index) {
    u32 deleted;
    FaString pathString;
    s32 error;
    error = FaStringInit(&pathString, (const s8*)path, FA_ENCODING_UNICODE);
    if (error == 0) {
        FaFileDelete(&pathString, index, 1, &deleted);
        if (deleted != 1) {
            error = -1;
        }
    } else {
        gFaVolumeSet.lastError = error;
    }
    return PFAPI_convertReturnValue(error);
}
