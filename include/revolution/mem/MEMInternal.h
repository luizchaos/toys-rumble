#ifndef REVOLUTION_MEM_MEMINTERNAL_H
#define REVOLUTION_MEM_MEMINTERNAL_H

#include "revolution/mem.h"
#include "string.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ROUND_UP(value, alignment) (((value) + ((alignment) - 1)) & ~((alignment) - 1))
#define ROUND_DOWN(value, alignment) ((value) & ~((alignment) - 1))
#define ROUND_UP_PTR(ptr, alignment) ((void*)ROUND_UP(addressOf(ptr), alignment))
#define ROUND_DOWN_PTR(ptr, alignment) ((void*)ROUND_DOWN(addressOf(ptr), alignment))

void MEMiInitHeapHead(MEMHeapHead* heap, u32 signature, void* start, void* end, u16 options);
void MEMiFinalizeHeap(MEMHeapHead* heap);

static inline u32 addressOf(const void* ptr) {
    return (u32)ptr;
}

static inline void* addBytes(void* ptr, u32 count) {
    return (void*)(addressOf(ptr) + count);
}

static inline void* subBytes(void* ptr, u32 count) {
    return (void*)(addressOf(ptr) - count);
}

static inline u32 distance(const void* start, const void* end) {
    return addressOf(end) - addressOf(start);
}

static inline void setHeapOptions(MEMHeapHead* heap, u16 options) {
    heap->attributes.bits.options = (u8)options;
}

static inline u16 getHeapOptions(const MEMHeapHead* heap) {
    return (u16)heap->attributes.bits.options;
}

static inline void lockHeap(MEMHeapHead* heap) {
    if (getHeapOptions(heap) & MEM_HEAP_OPT_THREAD_SAFE) {
        OSLockMutex(&heap->mutex);
    }
}

static inline void unlockHeap(MEMHeapHead* heap) {
    if (getHeapOptions(heap) & MEM_HEAP_OPT_THREAD_SAFE) {
        OSUnlockMutex(&heap->mutex);
    }
}

static inline void clearNewMemory(MEMHeapHead* heap, void* start, u32 size) {
    if (getHeapOptions(heap) & MEM_HEAP_OPT_CLEAR) {
        memset(start, 0, size);
    }
}

#ifdef __cplusplus
}
#endif

#endif
