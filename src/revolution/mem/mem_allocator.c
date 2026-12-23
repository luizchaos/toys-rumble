#include "revolution/mem.h"

static void* allocFromExpHeap(MEMAllocator* allocator, u32 size) {
    return MEMAllocFromExpHeapEx(allocator->heap, size, (int)allocator->params[0]);
}

static void freeToExpHeap(MEMAllocator* allocator, void* memory) {
    MEMFreeToExpHeap(allocator->heap, memory);
}

void* MEMAllocFromAllocator(MEMAllocator* allocator, u32 size) {
    return allocator->funcs->alloc(allocator, size);
}

void MEMFreeToAllocator(MEMAllocator* allocator, void* memory) {
    allocator->funcs->free(allocator, memory);
}

void MEMInitAllocatorForExpHeap(MEMAllocator* allocator, MEMHeapHandle heap, int alignment) {
    static const MEMAllocatorFuncs sFuncs = { allocFromExpHeap, freeToExpHeap };

    allocator->funcs = &sFuncs;
    allocator->heap = heap;
    allocator->params[0] = (u32)alignment;
    allocator->params[1] = 0;
}
