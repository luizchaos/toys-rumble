#include "revolution/fa_system.h"

u32 pf2_w_cinsert(const u16* path, u32 index, u32 count) {
    u32 done = 0;
    FaString pathString;
    s32 error;
    error = FaStringInit(&pathString, (const s8*)path, FA_ENCODING_UNICODE);
    if (error == 0) {
        FaFileInsert(&pathString, index, count, &done);
    } else {
        gFaVolumeSet.lastError = error;
    }
    return done;
}
