#include "revolution/ipc.h"
#include "revolution/os/OSInterrupt.h"

// Small heaps in the IPC arena for buffers shared with IOS. Blocks are multiples of 32 bytes.

#define HEAP_COUNT 8
#define BLOCK_ALIGN 32

#define CHUNK_FREE 0xBABE0000
#define CHUNK_USED 0xBABE0001
#define CHUNK_ALIGNED 0xBABE0002 // stand-in header in front of an aligned block; prev is the real one

typedef struct IOSChunk {
    u32 status;
    u32 size;
    struct IOSChunk* prev;
    struct IOSChunk* next;
} IOSChunk;

typedef struct IOSHeap {
    void* base;
    u32 owner;
    u32 size;
    IOSChunk* freeList;
} IOSHeap;

#define IS_VALID_HEAP(id) ((id) >= 0 && (id) < HEAP_COUNT && __heaps[id].base != 0)

// Bytes to skip after the chunk header so that the block starts aligned.
#define ALIGN_PADDING(chunk, alignment)                                                                                \
    (((alignment) - (((u32)(chunk) + sizeof(IOSChunk)) & ((alignment)-1))) & ((alignment)-1))

static IOSHeap __heaps[HEAP_COUNT];

IOSHeapId iosCreateHeap(void* base, u32 size) {
    IOSError result = IOS_ERROR_INVALID;
    BOOL enabled;
    s32 i;
    IOSHeap* heap;

    enabled = OSDisableInterrupts();
    if ((u32)base & (BLOCK_ALIGN - 1)) {
        goto out;
    }

    for (i = 0; i < sizeof(__heaps) / sizeof(__heaps[0]); i++) {
        if (__heaps[i].base == 0) {
            break;
        }
    }
    if (i == HEAP_COUNT) {
        result = IOS_ERROR_MAX;
        goto out;
    }

    heap = &__heaps[i];
    heap->base = base;
    heap->size = size;
    heap->freeList = base;
    heap->freeList->status = CHUNK_FREE;
    heap->freeList->size = size - sizeof(IOSChunk);
    heap->freeList->prev = NULL;
    heap->freeList->next = NULL;
    result = i;

out:
    OSRestoreInterrupts(enabled);
    return result;
}

static void __iosCoalesceChunk(IOSChunk* chunk) {
    if (chunk && (u32)chunk->next == (u32)chunk + chunk->size + sizeof(IOSChunk)) {
        IOSChunk* next = chunk->next;

        chunk->next = next->next;
        if (chunk->next != NULL) {
            chunk->next->prev = chunk;
        }
        chunk->size += next->size + sizeof(IOSChunk);
    }
}

void* __iosAlloc(IOSHeapId id, u32 size, u32 alignment) {
    BOOL enabled;
    IOSChunk* chunk;
    IOSChunk* best;
    IOSHeap* heap;
    void* block = NULL;

    enabled = OSDisableInterrupts();
    if (!size) {
        goto out;
    }
    if (!alignment || (alignment & (alignment - 1))) {
        goto out;
    }
    if (alignment < BLOCK_ALIGN) {
        alignment = BLOCK_ALIGN;
    }
    size = (size + BLOCK_ALIGN - 1) & ~(BLOCK_ALIGN - 1);
    if (!IS_VALID_HEAP(id)) {
        block = NULL;
        goto out;
    }
    heap = &__heaps[id];

    best = NULL;
    for (chunk = heap->freeList; chunk != NULL; chunk = chunk->next) {
        u32 padding = ALIGN_PADDING(chunk, alignment);

        if (chunk->size == size && !padding) {
            best = chunk;
            break;
        } else if (chunk->size >= size + padding && (!best || chunk->size < best->size)) {
            best = chunk;
        }
    }

    chunk = best;
    if (chunk != NULL) {
        u32 padding = ALIGN_PADDING(chunk, alignment);

        if (chunk->size > size + padding + sizeof(IOSChunk)) {
            IOSChunk* rest = (IOSChunk*)((u8*)chunk + size + padding + sizeof(IOSChunk));

            rest->status = CHUNK_FREE;
            rest->size = chunk->size - size - padding - sizeof(IOSChunk);
            rest->next = chunk->next;
            if (rest->next) {
                rest->next->prev = rest;
            }
            chunk->next = rest;
            chunk->size = size + padding;
        }

        chunk->status = CHUNK_USED;
        if (chunk->prev) {
            chunk->prev->next = chunk->next;
        } else {
            heap->freeList = chunk->next;
        }
        if (chunk->next) {
            chunk->next->prev = chunk->prev;
        }
        chunk->prev = chunk->next = NULL;

        block = (u8*)chunk + padding + sizeof(IOSChunk);
        if (padding) {
            IOSChunk* header = (IOSChunk*)block - 1;

            header->status = CHUNK_ALIGNED;
            header->prev = chunk;
        }
    }

out:
    OSRestoreInterrupts(enabled);
    return block;
}

void* iosAlloc(IOSHeapId id, u32 size) {
    return __iosAlloc(id, size, BLOCK_ALIGN);
}

void* iosAllocAligned(IOSHeapId id, u32 size, u32 alignment) {
    return __iosAlloc(id, size, alignment);
}

IOSError iosFree(IOSHeapId id, void* ptr) {
    BOOL enabled;
    IOSChunk* chunk;
    IOSHeap* heap;
    IOSError result = IOS_ERROR_INVALID;
    IOSChunk* prev;

    enabled = OSDisableInterrupts();
    if (!ptr) {
        goto out;
    }
    if (!IS_VALID_HEAP(id)) {
        result = IOS_ERROR_INVALID;
        goto out;
    }
    heap = &__heaps[id];
    if ((u32)ptr < (u32)heap->base + sizeof(IOSChunk) || (u32)ptr > (u32)heap->base + heap->size) {
        goto out;
    }

    chunk = (IOSChunk*)ptr - 1;
    if (chunk->status == CHUNK_ALIGNED) {
        chunk = chunk->prev;
    }
    if (chunk->status != CHUNK_USED) {
        goto out;
    }
    chunk->status = CHUNK_FREE;

    prev = heap->freeList;
    while (prev != NULL) {
        if (!prev->next || prev->next > chunk) {
            break;
        }
        prev = prev->next;
    }

    if (prev && chunk > prev) {
        chunk->prev = prev;
        chunk->next = prev->next;
        prev->next = chunk;
        if (chunk->next) {
            chunk->next->prev = chunk;
        }
    } else {
        chunk->next = heap->freeList;
        heap->freeList = chunk;
        chunk->prev = NULL;
        if (chunk->next) {
            chunk->next->prev = chunk;
        }
    }

    __iosCoalesceChunk(chunk);
    __iosCoalesceChunk(chunk->prev);
    result = IOS_ERROR_OK;

out:
    OSRestoreInterrupts(enabled);
    return result;
}
