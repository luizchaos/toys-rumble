#include "revolution/fa_system.h"

void FaFileLockInit(void) {
    gFaSystem.fileLocks = 0;
}

s32 FaFileLock(PF_FILE* file, PF_FILE* owner) {
    s32 result = -1;
    if (file->file->lock.count == 0 && file->file->lock.semaphore == NULL) {
        if (gFaSystem.fileLocks < 0xFFFFFFFF) {
            FaSemaphoreParam param;
            param.count = 1;
            param.maxCount = 1;
            param.semaphore = &file->file->lock.semaphoreData;
            file->file->lock.semaphore = FaCreateSemaphore(&param);
            gFaSystem.fileLocks++;
            result = 0;
        } else {
            result = -1;
        }
    }
    FaWaitSemaphore(file->file->lock.semaphore);
    return result;
}

s32 FaFileUnlock(PF_FILE* file) {
    FaSignalSemaphore(file->file->lock.semaphore);
    if (file->file->lock.count == 0 && file->file->lock.waitCount == 0 && gFaSystem.fileLocks != 0) {
        FaDeleteSemaphore(file->file->lock.semaphore);
        file->file->lock.semaphore = NULL;
        gFaSystem.fileLocks--;
    }
    return 0;
}
