#include <stdlib.h>
#include <string.h>

// The sizes up to 68 come from blocks that have chunks of only one size. The others come from large blocks, whose free
// chunks are in a list. The size of a chunk is a multiple of 8, and its low bits are the flags below.

typedef struct Chunk {
    unsigned long size;
    struct Block* block; // With the bit 0, to tell it from a small chunk
    struct Chunk* prev;  // Only in the free ones, which also have the size in the last word
    struct Chunk* next;
} Chunk;

typedef struct Block {
    struct Block* prev;
    struct Block* next;
    unsigned long maxSize; // Of the free chunks
    unsigned long size;
} Block;

typedef struct SmallChunk {
    struct SmallBlock* block;
    struct SmallChunk* next;
} SmallChunk;

typedef struct SmallBlock {
    struct SmallBlock* prev;
    struct SmallBlock* next;
    unsigned long chunkSize;
    SmallChunk* freeChunks;
    unsigned long usedCount;
} SmallBlock;

typedef struct SmallBlockList {
    SmallBlock* tail;
    SmallBlock* head;
} SmallBlockList;

typedef struct Pool {
    Block* blocks;
    SmallBlockList smallBlocks[6];
} Pool;

typedef struct PoolStorage {
    void* reserved[14];
} PoolStorage;

void* __sys_alloc(unsigned long size);
void __sys_free(void* memory);

static void linkChunk(Block* block, Chunk* chunk);
static void unlinkChunk(Block* block, Chunk* chunk);
static void initChunk(Chunk* chunk, unsigned long size, Block* block, int isPrevUsed, int isUsed);
static Chunk* splitChunk(Chunk* chunk, unsigned long size);
static Chunk* mergePrev(Chunk* chunk, Chunk** first);
static void mergeNext(Chunk* chunk, Chunk** first);

static const unsigned long smallSizes[] = {4, 12, 20, 36, 52, 68};

#define MAX_SMALL_SIZE 68
#define MIN_BLOCK_SIZE 0x10000
#define MIN_CHUNK_SIZE 0x50
#define CHUNK_HEADER_SIZE 8
#define BLOCK_HEADER_SIZE 0x10
#define BLOCK_OVERHEAD 0x18 // The header and the last two words
#define SMALL_BLOCK_HEADER_SIZE 0x14

#define FLAG_USED 2
#define FLAG_PREV_USED 4
#define SIZE_MASK 0xFFFFFFF8

#define WORD_AT(base, offset) (*(unsigned long*)((char*)(base) + (offset)))
#define GET_SIZE(chunk) ((chunk)->size & SIZE_MASK)
#define GET_BLOCK(chunk) ((Block*)((unsigned long)((chunk)->block) & ~0x1))
#define IS_FREE(chunk) !((chunk)->size & FLAG_USED)
#define FIRST_FREE(block) (*(Chunk**)((char*)(block) + GET_SIZE(block) - sizeof(unsigned long)))

#define CHUNK_OF(memory) ((Chunk*)((char*)(memory)-CHUNK_HEADER_SIZE))
#define SMALL_CHUNK_OF(memory) ((SmallChunk*)((char*)(memory)-4))
#define IS_LARGE(memory) (*(unsigned long*)((char*)(memory) - sizeof(unsigned long)) & 1)
#define MEMORY_SIZE(memory)                                                                                           \
    (!IS_LARGE(memory) ? SMALL_CHUNK_OF(memory)->block->chunkSize : GET_SIZE(CHUNK_OF(memory)) - CHUNK_HEADER_SIZE)
#define INIT_SMALL_CHUNK(chunk, owner, nextChunk)                                                                     \
    (((SmallChunk*)(chunk))->block = owner, ((SmallChunk*)(chunk))->next = nextChunk)

static void initBlock(Block* block, unsigned long size) {
    Chunk* chunk;
    block->size = size | 0x2 | 0x1;
    *(unsigned long*)((char*)block + size - 8) = block->size;
    chunk = (Chunk*)((char*)block + BLOCK_HEADER_SIZE);
    initChunk(chunk, size - BLOCK_OVERHEAD, block, 0, 0);
    block->maxSize = size - BLOCK_OVERHEAD;
    FIRST_FREE(block) = 0;
    linkChunk(block, chunk);
}

// The first free chunk with the size, or NULL
Chunk* takeChunk(Block* block, unsigned long size, unsigned long* maxSize) {
    Chunk* first;
    Chunk* chunk;
    unsigned long chunkSize;
    unsigned long maxFound;

    first = FIRST_FREE(block);
    if (first == 0) {
        block->maxSize = 0;
        return 0;
    }
    chunk = first;
    chunkSize = GET_SIZE(chunk);
    maxFound = chunkSize;
    while (chunkSize < size) {
        chunk = chunk->next;
        chunkSize = GET_SIZE(chunk);
        if (maxFound < chunkSize) {
            maxFound = chunkSize;
        }
        if (chunk == first) {
            block->maxSize = maxFound;
            if (maxSize) {
                *maxSize = maxFound - CHUNK_HEADER_SIZE;
            }
            return 0;
        }
    }

    if (chunkSize - size >= MIN_CHUNK_SIZE) {
        splitChunk(chunk, size);
    }
    FIRST_FREE(block) = chunk->next;
    unlinkChunk(block, chunk);
    if (maxSize) {
        *maxSize = (chunk->size & ~7) - CHUNK_HEADER_SIZE;
    }
    return chunk;
}

static void linkChunk(Block* block, Chunk* chunk) {
    Chunk** first;
    unsigned long size = GET_SIZE(chunk);
    chunk->size &= ~FLAG_USED;
    WORD_AT(chunk, size) &= ~FLAG_PREV_USED;
    *(unsigned long*)((char*)chunk + size - sizeof(unsigned long)) = size;

    first = &FIRST_FREE(block);
    if (*first != 0) {
        chunk->prev = (*first)->prev;
        chunk->prev->next = chunk;
        chunk->next = *first;
        (*first)->prev = chunk;
        *first = chunk;
        *first = mergePrev(*first, first);
        mergeNext(*first, first);
    } else {
        *first = chunk;
        chunk->prev = chunk;
        chunk->next = chunk;
    }
    if (block->maxSize < GET_SIZE(*first)) {
        block->maxSize = GET_SIZE(*first);
    }
}

static void initChunk(Chunk* chunk, unsigned long size, Block* block, int isPrevUsed, int isUsed) {
    chunk->block = (Block*)((unsigned long)block | 0x1);
    chunk->size = size;
    if (isPrevUsed) {
        chunk->size |= FLAG_PREV_USED;
    }
    if (isUsed) {
        chunk->size |= FLAG_USED;
        WORD_AT(chunk, size) |= FLAG_PREV_USED;
    } else {
        *(unsigned long*)((char*)chunk + size - sizeof(unsigned long)) = size;
    }
}

static void unlinkChunk(Block* block, Chunk* chunk) {
    Chunk** first;
    unsigned long size = GET_SIZE(chunk);
    chunk->size |= FLAG_USED;
    WORD_AT(chunk, size) |= FLAG_PREV_USED;

    first = &FIRST_FREE(block);
    if (*first == chunk) {
        *first = chunk->next;
    }
    if (*first == chunk) {
        *first = 0;
        block->maxSize = 0;
    } else {
        chunk->next->prev = chunk->prev;
        chunk->prev->next = chunk->next;
    }
}

static Chunk* splitChunk(Chunk* chunk, unsigned long size) {
    unsigned long originalSize;
    int isFree;
    int isPrevUsed;
    Chunk* rest;
    Block* block;

    originalSize = GET_SIZE(chunk);
    isFree = IS_FREE(chunk);
    isPrevUsed = chunk->size & FLAG_PREV_USED;
    rest = (Chunk*)((char*)chunk + size);
    block = GET_BLOCK(chunk);
    initChunk(chunk, size, block, isPrevUsed, !isFree);
    initChunk(rest, originalSize - size, block, !isFree, !isFree);
    if (isFree) {
        rest->next = chunk->next;
        rest->next->prev = rest;
        rest->prev = chunk;
        chunk->next = rest;
    }
    return rest;
}

static Chunk* mergePrev(Chunk* chunk, Chunk** first) {
    unsigned long prevSize;
    Chunk* prev;
    if (!(chunk->size & FLAG_PREV_USED)) {
        prevSize = *(unsigned long*)((char*)chunk - sizeof(unsigned long));
        if (prevSize & FLAG_USED) {
            return chunk;
        }
        prev = (Chunk*)((char*)chunk - prevSize);
        prev->size &= ~SIZE_MASK;
        prev->size |= (prevSize + GET_SIZE(chunk)) & SIZE_MASK;
        if (IS_FREE(prev)) {
            *(unsigned long*)((char*)prev + (prevSize + GET_SIZE(chunk)) - sizeof(unsigned long)) =
                (prevSize + GET_SIZE(chunk));
        }
        if (*first == chunk) {
            *first = (*first)->next;
        }
        chunk->next->prev = chunk->prev;
        chunk->next->prev->next = chunk->next;
        return prev;
    }
    return chunk;
}

static void mergeNext(Chunk* chunk, Chunk** first) {
    Chunk* next;
    unsigned long size;
    next = (Chunk*)((char*)chunk + (chunk->size & SIZE_MASK));
    if (!(next->size & FLAG_USED)) {
        size = (chunk->size & SIZE_MASK) + (next->size & SIZE_MASK);
        chunk->size &= ~SIZE_MASK;
        chunk->size |= size & SIZE_MASK;
        if (!(chunk->size & FLAG_USED)) {
            *(unsigned long*)((char*)(chunk) + (size)-4) = (size);
        }
        if (!(chunk->size & FLAG_USED)) {
            WORD_AT(chunk, size) &= ~FLAG_PREV_USED;
        } else {
            WORD_AT(chunk, size) |= FLAG_PREV_USED;
        }
        if (*first == next) {
            *first = (*first)->next;
        }
        if (*first == next) {
            *first = 0;
        }
        next->next->prev = next->prev;
        next->prev->next = next->next;
    }
}

static void linkBlock(Pool* pool, Block* block) {
    if (pool->blocks != 0) {
        block->prev = pool->blocks->prev;
        block->prev->next = block;
        block->next = pool->blocks;
        pool->blocks->prev = block;
        pool->blocks = block;
    } else {
        pool->blocks = block;
        block->prev = block;
        block->next = block;
    }
}

static Block* unlinkBlock(Pool* pool, Block* block) {
    Block* next = block->next;
    if (next == block) {
        next = 0;
    }
    if (pool->blocks == block) {
        pool->blocks = next;
    }
    if (next != 0) {
        next->prev = block->prev;
        next->prev->next = next;
    }
    block->next = 0;
    block->prev = 0;
    return next;
}

static Block* addBlock(Pool* pool, unsigned long size) {
    Block* block;
    size += BLOCK_OVERHEAD;
    size = (size + 7) & ~7;
    if (size < MIN_BLOCK_SIZE) {
        size = MIN_BLOCK_SIZE;
    }
    block = (Block*)__sys_alloc(size);
    if (block == 0) {
        return 0;
    }
    initBlock(block, size);
    linkBlock(pool, block);
    return block;
}

void* allocLarge(Pool* pool, unsigned long size, unsigned long* maxSize) {
    Block* block;
    Chunk* chunk;
    if (maxSize) {
        *maxSize = 0;
    }
    size += CHUNK_HEADER_SIZE;
    size = (size + 7) & ~7;
    if (size < MIN_CHUNK_SIZE) {
        size = MIN_CHUNK_SIZE;
    }
    block = pool->blocks != 0 ? pool->blocks : addBlock(pool, size);
    if (block == 0) {
        return 0;
    }
    while (1) {
        if (size <= block->maxSize) {
            chunk = takeChunk(block, size, maxSize);
            if (chunk != 0) {
                pool->blocks = block;
                break;
            }
        }
        block = block->next;
        if (block == pool->blocks) {
            block = addBlock(pool, size);
            if (block == 0) {
                return 0;
            }
            chunk = takeChunk(block, size, maxSize);
            break;
        }
    }
    return (char*)chunk + CHUNK_HEADER_SIZE;
}

// Only from the blocks that the pool already has
void* allocLargeFromPool(Pool* pool, unsigned long size, unsigned long* maxSize) {
    Block* block;
    Chunk* chunk;
    size += CHUNK_HEADER_SIZE;
    size = (size + 7) & ~7;
    if (size < MIN_CHUNK_SIZE) {
        size = MIN_CHUNK_SIZE;
    }
    *maxSize = 0;
    block = pool->blocks;
    if (block == 0) {
        return 0;
    }
    while (1) {
        if (size <= block->maxSize) {
            chunk = takeChunk(block, size, 0);
            if (chunk != 0) {
                pool->blocks = block;
                break;
            }
        }
        if (block->maxSize > CHUNK_HEADER_SIZE && *maxSize < block->maxSize - CHUNK_HEADER_SIZE) {
            *maxSize = block->maxSize - CHUNK_HEADER_SIZE;
        }
        block = block->next;
        if (block == pool->blocks) {
            return 0;
        }
    }
    return (char*)chunk + CHUNK_HEADER_SIZE;
}

static void freeLarge(Pool* pool, void* memory) {
    Chunk* chunk = CHUNK_OF(memory);
    Chunk* first;
    Block* block = GET_BLOCK(chunk);
    linkChunk(block, chunk);
    if (first = (Chunk*)((char*)block + BLOCK_HEADER_SIZE),
        IS_FREE(first) && GET_SIZE(first) == GET_SIZE(block) - BLOCK_OVERHEAD) { // Nothing else uses the block
        unlinkBlock(pool, block);
        __sys_free(block);
    }
}

void initSmallBlock(SmallBlock* block, SmallBlock* prev, SmallBlock* next, unsigned long index, SmallChunk* chunks,
                    unsigned long size) {
    unsigned long stride;
    unsigned long count;
    char* chunk;
    unsigned long i;
    char* nextChunk;

    block->prev = prev;
    block->next = next;
    prev->next = block;
    next->prev = block;
    block->chunkSize = smallSizes[index];
    stride = smallSizes[index] + 4;
    count = size / stride;
    chunk = (char*)chunks;
    for (i = 0; i < count - 1; i++) {
        nextChunk = chunk + stride;
        INIT_SMALL_CHUNK(chunk, block, (SmallChunk*)nextChunk);
        chunk = nextChunk;
    }
    INIT_SMALL_CHUNK(chunk, block, 0);
    block->freeChunks = chunks;
    block->usedCount = 0;
}

inline void initPool(PoolStorage* pool) {
    memset(pool, 0, sizeof(Pool));
}

static PoolStorage* getPool(void) {
    static PoolStorage pool;
    static unsigned char isInitialized = 0;
    if (!isInitialized) {
        initPool(&pool);
        isInitialized = 1;
    }
    return &pool;
}

void* allocSmall(Pool* pool, unsigned long size, unsigned long* maxSize) {
    unsigned long index = 0;
    SmallChunk* chunk;
    SmallBlockList* list;
    while (size > smallSizes[index]) {
        ++index;
    }
    list = &pool->smallBlocks[index];
    if (list->head == 0 || list->head->freeChunks == 0) { // Needs one more block
        unsigned long blockSize = 4096;
        char* block;
        unsigned long receivedSize;
        unsigned long count, maxCount, poolMaxSize, newMaxSize;

        count = (blockSize - SMALL_BLOCK_HEADER_SIZE) / (smallSizes[index] + 4);
        if (count > 256) {
            count = 256;
        }
        maxCount = count;
        while (count >= 10) {
            blockSize = count * (smallSizes[index] + 4) + SMALL_BLOCK_HEADER_SIZE;
            block = (char*)allocLargeFromPool(pool, blockSize, &poolMaxSize);
            if (block != 0) {
                break;
            }
            if (poolMaxSize > SMALL_BLOCK_HEADER_SIZE) {
                count = (poolMaxSize - SMALL_BLOCK_HEADER_SIZE) / (smallSizes[index] + 4);
            } else {
                count = 0;
            }
        }
        if (block == 0) {
            while (1) {
                blockSize = maxCount * (smallSizes[index] + 4) + SMALL_BLOCK_HEADER_SIZE;
                block = (char*)allocLarge(pool, blockSize, &newMaxSize);
                if (block != 0) {
                    break;
                }
                maxCount = newMaxSize / (smallSizes[index] + 0x18);
                if (maxCount < 10) {
                    if (maxSize) {
                        *maxSize = 0;
                    }
                    return 0;
                }
            }
        }
        receivedSize = MEMORY_SIZE(block);
        if (list->head == 0) {
            list->head = (SmallBlock*)block;
            list->tail = (SmallBlock*)block;
        }
        initSmallBlock((SmallBlock*)block, list->tail, list->head, index,
                       (SmallChunk*)(block + SMALL_BLOCK_HEADER_SIZE), receivedSize - SMALL_BLOCK_HEADER_SIZE);
        list->head = (SmallBlock*)block;
    }

    chunk = list->head->freeChunks;
    list->head->freeChunks = chunk->next;
    ++list->head->usedCount;
    if (list->head->freeChunks == 0) { // The full blocks go to the end
        list->head = list->head->next;
        list->tail = list->tail->next;
    }
    if (maxSize) {
        *maxSize = smallSizes[index];
    }
    return (char*)chunk + 4;
}

void freeSmall(Pool* pool, void* memory, unsigned long size) {
    unsigned long index = 0;
    SmallChunk* chunk;
    SmallBlock* block;
    SmallBlockList* list;
    while (size > smallSizes[index]) {
        ++index;
    }
    list = &pool->smallBlocks[index];
    chunk = SMALL_CHUNK_OF(memory);
    block = chunk->block;
    if (block->freeChunks == 0 && list->head != block) { // It was full: goes back to the beginning
        if (list->tail == block) {
            list->head = list->head->prev;
            list->tail = list->tail->prev;
        } else {
            block->prev->next = block->next;
            block->next->prev = block->prev;
            block->next = list->head;
            block->prev = block->next->prev;
            block->prev->next = block;
            block->next->prev = block;
            list->head = block;
        }
    }
    chunk->next = block->freeChunks;
    block->freeChunks = chunk;

    if (--block->usedCount == 0) {
        if (list->head == block) {
            list->head = block->next;
        }
        if (list->tail == block) {
            list->tail = block->prev;
        }
        block->prev->next = block->next;
        block->next->prev = block->prev;
        if (list->head == block) {
            list->head = 0;
        }
        if (list->tail == block) {
            list->tail = 0;
        }
        freeLarge(pool, block);
    }
}

inline void* poolAlloc(PoolStorage* storage, size_t size) {
    void* result;
    Pool* pool;
    if (size > 0xFFFFFFFF - 0x30) {
        return 0;
    }
    pool = (Pool*)storage;
    if (size <= MAX_SMALL_SIZE) {
        result = allocSmall(pool, size, 0);
    } else {
        result = allocLarge(pool, size, 0);
    }
    return result;
}

inline void poolFree(PoolStorage* storage, void* memory) {
    Pool* pool;
    unsigned long size;
    if (memory == 0) {
        return;
    }
    pool = (Pool*)storage;
    size = MEMORY_SIZE(memory);
    if (size <= MAX_SMALL_SIZE) {
        freeSmall(pool, memory, size);
    } else {
        freeLarge(pool, memory);
    }
}

void* malloc(size_t size) {
    if (size != 0) {
        return poolAlloc(getPool(), size);
    } else {
        return 0;
    }
}

void free(void* memory) {
    poolFree(getPool(), memory);
}
