#include "revolution/fa_system.h"

#define MAX_SEMAPHORES 12

#define ERROR_PARAM (-5)
#define ERROR_FULL (-24)

typedef struct UsbSemaphore {
    OSSemaphore* semaphore;
    s32 count;
    s32 attribute;
} UsbSemaphore;

typedef struct UsbSemaphoreSet {
    UsbSemaphore semaphores[MAX_SEMAPHORES];
    u32 usedCount;
    OSSemaphore* lock;
    u32 _98[4];
} UsbSemaphoreSet;

static UsbSemaphoreSet sSet;
static OSSemaphore sSemaphores[MAX_SEMAPHORES];
static s32 sIsLockReady;

static int Lock(void) {
    if (sIsLockReady != TRUE || sSet.lock == NULL) {
        return -1;
    }
    OSWaitSemaphore(sSet.lock);
    return 0;
}

static void Unlock(void) {
    if (sIsLockReady == TRUE && sSet.lock != NULL) {
        OSSignalSemaphore(sSet.lock);
    }
}

s32 FaUsbCreateSemaphore(u32 count, int attribute) {
    int i;
    int waits;
    OSSemaphore* semaphore;
    if (count > 1) {
        return ERROR_PARAM;
    }
    if (attribute != 0) {
        return ERROR_PARAM;
    }
    if (Lock() != 0) {
        return ERROR_PARAM;
    }
    if (sSet.usedCount == MAX_SEMAPHORES) {
        Unlock();
        return ERROR_FULL;
    }
    for (i = 0; i < MAX_SEMAPHORES; i++) {
        if (sSet.semaphores[i].semaphore == NULL) {
            semaphore = &sSemaphores[i];
            OSInitSemaphore(semaphore, 1);
            for (waits = 1 - count; waits > 0; waits--) {
                OSWaitSemaphore(semaphore);
            }
            sSet.semaphores[i].semaphore = semaphore;
            sSet.semaphores[i].count = count;
            sSet.semaphores[i].attribute = attribute;
            sSet.usedCount++;
            Unlock();
            return i + 1;
        }
    }
    Unlock();
    return ERROR_FULL;
}

s32 FaUsbDeleteSemaphore(int semaphore) {
    UsbSemaphore* slot;
    if (semaphore == 0 || semaphore > MAX_SEMAPHORES) {
        return ERROR_PARAM;
    }
    if (Lock() != 0) {
        return ERROR_PARAM;
    }
    slot = &sSet.semaphores[semaphore - 1];
    if (slot->semaphore == NULL) {
        Unlock();
        return ERROR_PARAM;
    }
    slot->semaphore = NULL;
    slot->count = 0;
    slot->attribute = 0;
    sSet.usedCount--;
    Unlock();
    return 0;
}

s32 FaUsbWaitSemaphore(int semaphore) {
    if (semaphore == 0 || semaphore > MAX_SEMAPHORES) {
        return ERROR_PARAM;
    }
    if (sSet.semaphores[semaphore - 1].semaphore == NULL) {
        return ERROR_PARAM;
    }
    OSWaitSemaphore(sSet.semaphores[semaphore - 1].semaphore);
    return 0;
}
