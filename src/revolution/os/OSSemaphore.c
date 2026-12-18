#include "revolution/os/OSSemaphore.h"
#include "revolution/os/OSInterrupt.h"

void OSInitSemaphore(OSSemaphore* sem, s32 count) {
    BOOL level = OSDisableInterrupts();
    OSInitThreadQueue(&sem->queue);
    sem->count = count;
    OSRestoreInterrupts(level);
}

s32 OSWaitSemaphore(OSSemaphore* sem) {
    BOOL level = OSDisableInterrupts();
    s32 count;

    while ((count = sem->count) <= 0) {
        OSSleepThread(&sem->queue);
    }
    sem->count--;

    OSRestoreInterrupts(level);
    return count;
}

s32 OSTryWaitSemaphore(OSSemaphore* sem) {
    BOOL level = OSDisableInterrupts();
    s32 count = sem->count;

    if (count > 0) {
        sem->count = count - 1;
    }

    OSRestoreInterrupts(level);
    return count;
}

s32 OSSignalSemaphore(OSSemaphore* sem) {
    BOOL level = OSDisableInterrupts();
    s32 count = sem->count;

    sem->count = count + 1;
    OSWakeupThread(&sem->queue);

    OSRestoreInterrupts(level);
    return count;
}
