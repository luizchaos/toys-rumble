#ifndef REVOLUTION_MEM_H
#define REVOLUTION_MEM_H

#include "revolution/os/OSMutex.h"
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// Lists whose links are inside the objects, `offset` bytes from their start

typedef struct MEMLink {
    void* prev;
    void* next;
} MEMLink;

typedef struct MEMList {
    void* first;
    void* last;
    u16 count;
    u16 offset;
} MEMList;

void MEMInitList(MEMList* list, u16 offset);
void MEMAppendListObject(MEMList* list, void* object);
void MEMRemoveListObject(MEMList* list, void* object);

// Returns the first object when `object` is NULL
void* MEMGetNextListObject(MEMList* list, void* object);

// Heaps. The options go in the `options` argument of the functions that create them.

#define MEM_HEAP_OPT_CLEAR 0x1
#define MEM_HEAP_OPT_DEBUG_FILL 0x2
#define MEM_HEAP_OPT_THREAD_SAFE 0x4

// Start of the memory of every heap. The head of the specific type of heap follows it.
typedef struct MEMHeapHead {
    u32 signature;
    MEMLink link;
    MEMList children;
    void* start;
    void* end;
    OSMutex mutex;
    union {
        u32 value;
        struct {
            u32 reserved : 24;
            u32 options : 8;
        } bits;
    } attributes;
} MEMHeapHead;

typedef MEMHeapHead* MEMHeapHandle;

// The innermost heap that holds an address, or NULL
MEMHeapHandle MEMFindContainHeap(const void* address);

// Expanded heap: blocks can be freed in any order. A negative alignment allocates from the end.
MEMHeapHandle MEMCreateExpHeapEx(void* start, u32 size, u16 options);
void* MEMDestroyExpHeap(MEMHeapHandle heap);
void* MEMAllocFromExpHeapEx(MEMHeapHandle heap, u32 size, int alignment);
void MEMFreeToExpHeap(MEMHeapHandle heap, void* memory);
u32 MEMGetAllocatableSizeForExpHeapEx(MEMHeapHandle heap, int alignment);
u16 MEMSetGroupIDForExpHeap(MEMHeapHandle heap, u16 groupID);

// Frame heap: memory is taken from both ends, and each end is freed as a whole

#define MEM_FRMHEAP_FREE_HEAD 0x1
#define MEM_FRMHEAP_FREE_TAIL 0x2
#define MEM_FRMHEAP_FREE_ALL (MEM_FRMHEAP_FREE_HEAD | MEM_FRMHEAP_FREE_TAIL)

// The heads of a frame heap: the one of every heap, and the two ends and the saved states
#define MEM_FRM_HEAP_MIN_SIZE (sizeof(MEMHeapHead) + 3 * sizeof(void*))

MEMHeapHandle MEMCreateFrmHeapEx(void* start, u32 size, u16 options);
void* MEMDestroyFrmHeap(MEMHeapHandle heap);
void* MEMAllocFromFrmHeapEx(MEMHeapHandle heap, u32 size, int alignment);
void MEMFreeToFrmHeap(MEMHeapHandle heap, int mode);

static inline MEMHeapHandle MEMCreateFrmHeap(void* start, u32 size) {
    return MEMCreateFrmHeapEx(start, size, 0);
}

static inline void* MEMAllocFromFrmHeap(MEMHeapHandle heap, u32 size) {
    return MEMAllocFromFrmHeapEx(heap, size, 4);
}

// The same interface for any type of heap

static inline u32 MEMGetHeapTotalSize(MEMHeapHandle heap) {
    return (u8*)heap->end - (u8*)heap;
}

typedef struct MEMAllocator MEMAllocator;

typedef struct MEMAllocatorFuncs {
    void* (*alloc)(MEMAllocator* allocator, u32 size);
    void (*free)(MEMAllocator* allocator, void* memory);
} MEMAllocatorFuncs;

struct MEMAllocator {
    const MEMAllocatorFuncs* funcs;
    void* heap;
    u32 params[2];
};

void MEMInitAllocatorForExpHeap(MEMAllocator* allocator, MEMHeapHandle heap, int alignment);
void* MEMAllocFromAllocator(MEMAllocator* allocator, u32 size);
void MEMFreeToAllocator(MEMAllocator* allocator, void* memory);

#ifdef __cplusplus
}
#endif

#endif
