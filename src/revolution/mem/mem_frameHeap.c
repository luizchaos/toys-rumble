#include "revolution/mem/MEMInternal.h"

#define FRAME_HEAP_SIGNATURE 'FRMH'

// Positions saved to go back to later. Nothing in this game saves them.
typedef struct FrameState {
    u32 tag;
    void* head;
    void* tail;
    struct FrameState* prev;
} FrameState;

// The free memory goes from `head` up to `tail`
typedef struct FrameHeapHead {
    void* head;
    void* tail;
    FrameState* states;
} FrameHeapHead;

static inline FrameHeapHead* frameHeadOf(MEMHeapHead* heap) {
    return (FrameHeapHead*)addBytes(heap, sizeof(MEMHeapHead));
}

static inline MEMHeapHead* heapOf(FrameHeapHead* frame) {
    return (MEMHeapHead*)subBytes(frame, sizeof(MEMHeapHead));
}

static inline MEMHeapHead* initFrameHeap(void* start, void* end, u16 options) {
    MEMHeapHead* heap = (MEMHeapHead*)start;
    FrameHeapHead* frame = frameHeadOf(heap);

    MEMiInitHeapHead(heap, FRAME_HEAP_SIGNATURE, addBytes(frame, sizeof(FrameHeapHead)), end, options);
    frame->head = heap->start;
    frame->tail = heap->end;
    frame->states = NULL;
    return heap;
}

static inline void* allocFromHead(FrameHeapHead* frame, u32 size, int alignment) {
    void* block = ROUND_UP_PTR(frame->head, alignment);
    void* end = addBytes(block, size);

    if (addressOf(end) > addressOf(frame->tail)) {
        return NULL;
    }

    clearNewMemory(heapOf(frame), frame->head, distance(frame->head, end));
    frame->head = end;
    return block;
}

static inline void* allocFromTail(FrameHeapHead* frame, u32 size, int alignment) {
    void* block = ROUND_DOWN_PTR(subBytes(frame->tail, size), alignment);

    if (addressOf(block) < addressOf(frame->head)) {
        return NULL;
    }

    clearNewMemory(heapOf(frame), block, distance(block, frame->tail));
    frame->tail = block;
    return block;
}

static inline void freeHead(MEMHeapHead* heap) {
    FrameHeapHead* frame = frameHeadOf(heap);

    frame->head = heap->start;
    frame->states = NULL;
}

static inline void freeTail(MEMHeapHead* heap) {
    FrameHeapHead* frame = frameHeadOf(heap);
    FrameState* state;

    for (state = frame->states; state != NULL; state = state->prev) {
        state->tail = heap->end;
    }
    frame->tail = heap->end;
}

MEMHeapHandle MEMCreateFrmHeapEx(void* start, u32 size, u16 options) {
    void* end = ROUND_DOWN_PTR(addBytes(start, size), 4);

    start = ROUND_UP_PTR(start, 4);
    if (addressOf(start) > addressOf(end) || distance(start, end) < sizeof(MEMHeapHead) + sizeof(FrameHeapHead)) {
        return NULL;
    }
    return initFrameHeap(start, end, options);
}

void* MEMDestroyFrmHeap(MEMHeapHandle heap) {
    MEMiFinalizeHeap(heap);
    return heap;
}

void* MEMAllocFromFrmHeapEx(MEMHeapHandle heap, u32 size, int alignment) {
    void* memory = NULL;
    FrameHeapHead* frame = frameHeadOf(heap);

    if (size == 0) {
        size = 1;
    }
    size = ROUND_UP(size, 4);

    lockHeap(heap);
    if (alignment >= 0) {
        memory = allocFromHead(frame, size, alignment);
    } else {
        memory = allocFromTail(frame, size, -alignment);
    }
    unlockHeap(heap);
    return memory;
}

void MEMFreeToFrmHeap(MEMHeapHandle heap, int mode) {
    lockHeap(heap);
    if (mode & MEM_FRMHEAP_FREE_HEAD) {
        freeHead(heap);
    }
    if (mode & MEM_FRMHEAP_FREE_TAIL) {
        freeTail(heap);
    }
    unlockHeap(heap);
}
