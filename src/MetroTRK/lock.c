#include "revolution/os/OSInterrupt.h"
#include "trk_util.h"

void TRKInitLock(unsigned int* lock) {}

void TRKLock(unsigned int* lock) {
    *lock = OSDisableInterrupts();
}

void TRKUnlock(unsigned int* lock) {
    OSRestoreInterrupts(*lock);
}
