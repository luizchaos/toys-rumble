#include "revolution/fa_system.h"
#include "revolution/mem.h"

void* FaUsbAlloc(void* heap, u32 size, int alignment) {
    if (heap == NULL || size == 0) {
        return NULL;
    } else {
        return MEMAllocFromExpHeapEx((MEMHeapHandle)heap, size, alignment);
    }
}

s32 FaUsbFree(void* heap, void* block) {
    if (heap == NULL || block == NULL) {
        return -1;
    } else {
        MEMFreeToExpHeap((MEMHeapHandle)heap, block);
        return 0;
    }
}

BOOL FaUsbCanTransfer(const void* data) {
    return TRUE;
}
