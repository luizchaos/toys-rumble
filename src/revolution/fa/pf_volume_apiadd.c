#include "revolution/fa_system.h"

s32 FaVolumeIsProtected(s8 drive, u32* isProtected) {
    FaVolume* volume = FaVolumeFromLetter(drive);
    if ((volume->flags & FA_VOLUME_MOUNTED) == 0) {
        gFaVolumeSet.lastError = FA_ERROR_NO_ACCESS;
        volume->lastError = FA_ERROR_NO_ACCESS;
        return FA_ERROR_NO_ACCESS;
    }
    if ((volume->flags & FA_VOLUME_PROTECTED) != 0) {
        *isProtected = TRUE;
    } else {
        *isProtected = FALSE;
    }
    return 0;
}
