#include "math.h"
#include "revolution/mem/MEMInternal.h"
#include "revolution/os/OSInterrupt.h"

#define EXP_HEAP_SIGNATURE 'EXPH'
#define FREE_BLOCK_SIGNATURE 'FR'
#define USED_BLOCK_SIGNATURE 'UD'

#define MIN_BLOCK_SIZE 4

#define ALLOC_FROM_HEAD 0
#define ALLOC_FROM_TAIL 1

#define ALLOC_FIRST_FIT 0
#define ALLOC_BEST_FIT 1

// Start of each block. The memory given to the caller follows it.
typedef struct Block {
    u16 signature;
    union {
        u16 value;
        struct {
            u16 direction : 1;
            u16 padding : 7; // Bytes before this head that belong to the block
            u16 groupID : 8;
        } bits;
    } attributes;
    u32 size;
    struct Block* prev;
    struct Block* next;
} Block;

typedef struct BlockList {
    Block* first;
    Block* last;
} BlockList;

typedef struct ExpHeapHead {
    BlockList free; // In address order
    BlockList used;
    u16 groupID;
    union {
        u16 value;
        struct {
            u16 reserved : 14;
            u16 reuseMargins : 1;
            u16 fit : 1;
        } bits;
    } features;
} ExpHeapHead;

typedef struct Region {
    void* start;
    void* end;
} Region;

static inline ExpHeapHead* expHeadOf(MEMHeapHead* heap) {
    return (ExpHeapHead*)addBytes(heap, sizeof(MEMHeapHead));
}

static inline MEMHeapHead* heapOf(ExpHeapHead* exp) {
    return (MEMHeapHead*)subBytes(exp, sizeof(MEMHeapHead));
}

static inline void* memoryOf(Block* block) {
    return addBytes(block, sizeof(Block));
}

static inline Block* blockOf(void* memory) {
    return (Block*)subBytes(memory, sizeof(Block));
}

static inline void* endOf(Block* block) {
    return addBytes(memoryOf(block), block->size);
}

static inline u16 getFit(ExpHeapHead* exp) {
    return exp->features.bits.fit;
}

static inline void setFit(ExpHeapHead* exp, u16 fit) {
    exp->features.bits.fit = fit;
}

static inline BOOL reusesMargins(ExpHeapHead* exp) {
    return exp->features.bits.reuseMargins;
}

static inline void setDirection(Block* block, u16 direction) {
    block->attributes.bits.direction = direction;
}

static inline u16 getPadding(const Block* block) {
    return block->attributes.bits.padding;
}

static inline void setPadding(Block* block, u16 padding) {
    block->attributes.bits.padding = padding;
}

static inline void setGroupID(Block* block, u16 groupID) {
    block->attributes.bits.groupID = (u8)groupID;
}

static inline void getRegion(Region* region, Block* block) {
    region->start = subBytes(block, getPadding(block));
    region->end = endOf(block);
}

// Returns the block before the one that was removed
static inline Block* removeBlock(BlockList* list, Block* block) {
    Block* const prev = block->prev;
    Block* const next = block->next;

    if (prev != NULL) {
        prev->next = next;
    } else {
        list->first = next;
    }

    if (next != NULL) {
        next->prev = prev;
    } else {
        list->last = prev;
    }
    return prev;
}

static inline Block* insertBlock(BlockList* list, Block* block, Block* prev) {
    Block* next;

    block->prev = prev;
    if (prev != NULL) {
        next = prev->next;
        prev->next = block;
    } else {
        next = list->first;
        list->first = block;
    }

    block->next = next;
    if (next != NULL) {
        next->prev = block;
    } else {
        list->last = block;
    }
    return block;
}

static inline void appendBlock(BlockList* list, Block* block) {
    insertBlock(list, block, list->last);
}

static inline Block* initBlock(Region* region, u16 signature) {
    Block* block = (Block*)region->start;

    block->signature = signature;
    block->attributes.value = 0;
    block->size = distance(memoryOf(block), region->end);
    block->prev = NULL;
    block->next = NULL;
    return block;
}

static inline Block* initFreeBlock(Region* region) {
    return initBlock(region, FREE_BLOCK_SIGNATURE);
}

static inline MEMHeapHead* initExpHeap(void* start, void* end, u16 options) {
    MEMHeapHead* heap = (MEMHeapHead*)start;
    ExpHeapHead* exp = expHeadOf(heap);

    MEMiInitHeapHead(heap, EXP_HEAP_SIGNATURE, addBytes(exp, sizeof(ExpHeapHead)), end, options);
    exp->groupID = 0;
    exp->features.value = 0;
    setFit(exp, ALLOC_FIRST_FIT);

    {
        Block* block;
        Region region;

        region.start = heap->start;
        region.end = heap->end;
        block = initFreeBlock(&region);

        exp->free.first = block;
        exp->free.last = block;
        exp->used.first = NULL;
        exp->used.last = NULL;
        return heap;
    }
}

// Takes `memory` out of a free block. What is left on each side goes back to the free list if it is large enough.
static void* useFreeBlock(ExpHeapHead* exp, Block* freeBlock, void* memory, u32 size, u16 direction) {
    Region before;
    Region after;
    Block* prev;

    getRegion(&before, freeBlock);
    after.end = before.end;
    after.start = addBytes(memory, size);
    before.end = subBytes(memory, sizeof(Block));

    prev = removeBlock(&exp->free, freeBlock);

    if (distance(before.start, before.end) < sizeof(Block) + MIN_BLOCK_SIZE ||
        (direction == ALLOC_FROM_HEAD && !reusesMargins(exp))) {
        before.end = before.start;
    } else {
        prev = insertBlock(&exp->free, initFreeBlock(&before), prev);
    }

    if (distance(after.start, after.end) < sizeof(Block) + MIN_BLOCK_SIZE ||
        (direction == ALLOC_FROM_TAIL && !reusesMargins(exp))) {
        after.start = after.end;
    } else {
        insertBlock(&exp->free, initFreeBlock(&after), prev);
    }

    clearNewMemory(heapOf(exp), before.end, distance(before.end, after.start));

    {
        Block* block;
        Region region;

        region.start = subBytes(memory, sizeof(Block));
        region.end = after.start;

        block = initBlock(&region, USED_BLOCK_SIGNATURE);
        setDirection(block, direction);
        setPadding(block, (u16)distance(before.end, block));
        setGroupID(block, exp->groupID);
        appendBlock(&exp->used, block);
    }
    return memory;
}

static void* allocFromHead(MEMHeapHead* heap, u32 size, int alignment) {
    ExpHeapHead* exp = expHeadOf(heap);
    const BOOL firstFit = getFit(exp) == ALLOC_FIRST_FIT;
    Block* block = NULL;
    Block* found = NULL;
    u32 foundSize = 0xFFFFFFFF;
    void* foundMemory = NULL;

    for (block = exp->free.first; block != NULL; block = block->next) {
        void* const start = memoryOf(block);
        void* const memory = ROUND_UP_PTR(start, alignment);
        const u32 padding = distance(start, memory);

        if (block->size >= size + padding && foundSize > block->size) {
            found = block;
            foundSize = block->size;
            foundMemory = memory;
            if (firstFit || foundSize == size) {
                break;
            }
        }
    }

    if (found != NULL) {
        return useFreeBlock(exp, found, foundMemory, size, ALLOC_FROM_HEAD);
    }
    return NULL;
}

static void* allocFromTail(MEMHeapHead* heap, u32 size, int alignment) {
    ExpHeapHead* exp = expHeadOf(heap);
    const BOOL firstFit = getFit(exp) == ALLOC_FIRST_FIT;
    Block* block = NULL;
    Block* found = NULL;
    u32 foundSize = 0xFFFFFFFF;
    void* foundMemory = NULL;

    for (block = exp->free.last; block != NULL; block = block->prev) {
        void* const start = memoryOf(block);
        void* const end = addBytes(start, block->size);
        void* const memory = ROUND_DOWN_PTR(subBytes(end, size), alignment);

        if ((const u8*)memory - (const u8*)start >= 0 && foundSize > block->size) {
            found = block;
            foundSize = block->size;
            foundMemory = memory;
            if (firstFit || foundSize == size) {
                break;
            }
        }
    }

    if (found != NULL) {
        return useFreeBlock(exp, found, foundMemory, size, ALLOC_FROM_TAIL);
    }
    return NULL;
}

// Turns a region into a free block, joined with the free blocks that touch it
static BOOL freeRegion(ExpHeapHead* exp, const Region* region) {
    Block* prev = NULL;
    Region joined = *region;

    {
        Block* block;

        for (block = exp->free.first; block != NULL; block = block->next) {
            if ((void*)block < region->start) {
                prev = block;
                continue;
            }
            if (block == region->end) {
                joined.end = endOf(block);
                removeBlock(&exp->free, block);
            }
            break;
        }
    }

    if (prev != NULL && endOf(prev) == region->start) {
        joined.start = prev;
        prev = removeBlock(&exp->free, prev);
    }

    if (distance(joined.start, joined.end) < sizeof(Block)) {
        return FALSE;
    }

    insertBlock(&exp->free, initFreeBlock(&joined), prev);
    return TRUE;
}

MEMHeapHandle MEMCreateExpHeapEx(void* start, u32 size, u16 options) {
    void* end = ROUND_DOWN_PTR(addBytes(start, size), 4);

    start = ROUND_UP_PTR(start, 4);
    if (addressOf(start) > addressOf(end) ||
        distance(start, end) < sizeof(MEMHeapHead) + sizeof(ExpHeapHead) + sizeof(Block) + MIN_BLOCK_SIZE) {
        return NULL;
    }
    return initExpHeap(start, end, options);
}

void* MEMDestroyExpHeap(MEMHeapHandle heap) {
    MEMiFinalizeHeap(heap);
    return heap;
}

void* MEMAllocFromExpHeapEx(MEMHeapHandle heap, u32 size, int alignment) {
    void* memory = NULL;

    if (size == 0) {
        size = 1;
    }
    size = ROUND_UP(size, 4);

    lockHeap(heap);
    if (alignment >= 0) {
        memory = allocFromHead(heap, size, alignment);
    } else {
        memory = allocFromTail(heap, size, -alignment);
    }
    unlockHeap(heap);
    return memory;
}

void MEMFreeToExpHeap(MEMHeapHandle heap, void* memory) {
    ExpHeapHead* exp;
    Block* block;
    Region region;

    if (memory == NULL) {
        return;
    }

    lockHeap(heap);
    exp = expHeadOf(heap);
    block = blockOf(memory);
    getRegion(&region, block);
    removeBlock(&exp->used, block);
    freeRegion(exp, &region);
    unlockHeap(heap);
}

u32 MEMGetAllocatableSizeForExpHeapEx(MEMHeapHandle heap, int alignment) {
    alignment = __abs(alignment);

    lockHeap(heap);
    {
        ExpHeapHead* exp = expHeadOf(heap);
        Block* block;
        u32 maxSize = 0;
        u32 minPadding = 0xFFFFFFFF;

        for (block = exp->free.first; block != NULL; block = block->next) {
            void* memory = ROUND_UP_PTR(memoryOf(block), alignment);

            if (addressOf(memory) < addressOf(endOf(block))) {
                const u32 size = distance(memory, endOf(block));
                const u32 padding = distance(memoryOf(block), memory);

                if (maxSize < size || (maxSize == size && minPadding > padding)) {
                    maxSize = size;
                    minPadding = padding;
                }
            }
        }

        unlockHeap(heap);
        return maxSize;
    }
}

u16 MEMSetGroupIDForExpHeap(MEMHeapHandle heap, u16 groupID) {
    ExpHeapHead* exp = expHeadOf(heap);
    u16 oldGroupID;
    BOOL enabled = OSDisableInterrupts();

    oldGroupID = exp->groupID;
    exp->groupID = groupID;
    OSRestoreInterrupts(enabled);
    return oldGroupID;
}
