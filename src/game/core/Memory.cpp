#include "game/core/Memory.h"

#include "revolution/os/OSArena.h"
#include <stddef.h>

#define HEAP_OPTIONS (MEM_HEAP_OPT_CLEAR | MEM_HEAP_OPT_DEBUG_FILL | MEM_HEAP_OPT_THREAD_SAFE)
#define MEM1_END ((void*)0x81800000)

namespace Memory {

static MEMHeapHandle sHeap1;
static MEMHeapHandle sHeap2;

static inline void* AllocAligned(u32 size) throw() {
    return Alloc(size, MEMORY_ALIGNMENT);
}

static void* AllocatorAlloc(MEMAllocator* allocator, u32 size) throw() {
    return AllocAligned(size);
}

static void AllocatorFree(MEMAllocator* allocator, void* memory) throw() {
    Free(memory);
}

static MEMAllocatorFuncs sAllocatorFuncs = {AllocatorAlloc, AllocatorFree};
static MEMAllocator sAllocator = {&sAllocatorFuncs, NULL, {0, 0}};

void Init() throw() {
    if (OSGetMEM1ArenaHi() == MEM1_END) {
        OSSetMEM1ArenaHi((u8*)OSGetMEM1ArenaHi() - 32);
    }

    u8* start1 = (u8*)OSGetMEM1ArenaLo();
    u32 size1 = (u8*)OSGetMEM1ArenaHi() - start1;
    sHeap1 = MEMCreateExpHeapEx(OSAllocFromMEM1ArenaHi(size1, 32), size1, HEAP_OPTIONS);

    u32 end2 = (u32)OSGetMEM2ArenaHi() & ~63;
    u32 start2 = ((u32)OSGetMEM2ArenaLo() + 63) & ~63;
    sHeap2 = MEMCreateExpHeapEx((void*)start2, end2 - start2, HEAP_OPTIONS);

    OSSetMEM2ArenaHi(NULL);
    OSSetMEM2ArenaLo(NULL);
}

void* Alloc(u32 size, int alignment) throw() {
    void* memory = MEMAllocFromExpHeapEx(sHeap1, size, alignment);
    if (memory != NULL) {
        return memory;
    }
    return MEMAllocFromExpHeapEx(sHeap2, size, alignment);
}

void Free(void* memory) throw() {
    if (memory != NULL) {
        MEMFreeToExpHeap(MEMFindContainHeap(memory), memory);
    }
}

void* AllocFromMEM1(u32 size, int alignment) throw() {
    return MEMAllocFromExpHeapEx(sHeap1, size, alignment);
}

void* TryAllocFromMEM1(u32 size, int alignment) throw() {
    void* memory = MEMAllocFromExpHeapEx(sHeap1, size, alignment);
    if (memory != NULL) {
        return memory;
    }
    return NULL;
}

void* AllocFromMEM2(u32 size, int alignment) throw() {
    return MEMAllocFromExpHeapEx(sHeap2, size, alignment);
}

void* TryAllocFromMEM2(u32 size, int alignment) throw() {
    void* memory = MEMAllocFromExpHeapEx(sHeap2, size, alignment);
    if (memory != NULL) {
        return memory;
    }
    return NULL;
}

} // namespace Memory

MEMAllocator* GetGameAllocator() {
    return &Memory::sAllocator;
}

// The C library takes the memory of malloc from these

extern "C" void* __sys_alloc(size_t size) {
    return Memory::Alloc(size, MEMORY_ALIGNMENT);
}

extern "C" void __sys_free(void* memory) {
    Memory::Free(memory);
}
