#include "revolution/fa_system.h"

int pf2_attach(FADrvTbl** drivers, const FaNandFile* nandFile) {
    s32 error;
    if (drivers == NULL || *drivers == NULL) {
        error = FA_ERROR_PARAM;
        gFaVolumeSet.lastError = error;
    } else {
        while (*drivers != NULL) {
            if (nandFile != NULL) {
                error = FaVolumeAttach(*drivers, nandFile->path, nandFile->size);
            } else {
                error = FaVolumeAttach(*drivers, NULL, 0);
            }
            if (error != 0) {
                return PFAPI_convertReturnValue(error);
            }
            ++drivers;
        }
    }
    return PFAPI_convertReturnValue(error);
}
