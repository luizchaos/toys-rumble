#include "revolution/fa_system.h"

int pf2_setvol(char drive, const char* name) {
    s32 error;
    FaString nameString;
    error = FaStringInit(&nameString, (const s8*)name, FA_ENCODING_NARROW);
    if (error == 0) {
        error = FaVolumeSetName(drive, &nameString);
    } else {
        gFaVolumeSet.lastError = error;
    }
    return PFAPI_convertReturnValue(error);
}
