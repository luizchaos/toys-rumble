#include "revolution/fa_system.h"

int pf2_w_insert(const u16* path, u32 count) {
    s32 error;
    FaString pathString;
    u32 inserted;
    u32 deleted;
    error = FaStringInit(&pathString, (const s8*)path, FA_ENCODING_UNICODE);
    if (error == 0) {
        FaFileInsert(&pathString, 0, count, &inserted);
        if (count != inserted || count == 0) {
            if (inserted != 0) {
                FaStringInit(&pathString, (const s8*)path, FA_ENCODING_UNICODE);
                FaFileDelete(&pathString, 0, inserted, &deleted);
            }
            error = -1;
        }
    } else {
        gFaVolumeSet.lastError = error;
    }
    return PFAPI_convertReturnValue(error);
}
