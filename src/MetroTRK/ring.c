#include "string.h"
#include "trk_util.h"

u32 TRKRingGetSize(TRKRing* ring) {
    return ring->usedSize;
}

void TRKRingInit(TRKRing* ring, u8* memory, s32 capacity) {
    ring->start = memory;
    ring->capacity = capacity;
    ring->read = ring->start;
    ring->write = ring->start;
    ring->usedSize = 0;
    ring->freeSize = ring->capacity;
    TRKInitLock(&ring->lock);
}

int TRKRingWrite(TRKRing* ring, u8* data, u32 size) {
    int endSize; // Until the end of the memory
    if (size > ring->freeSize) {
        return -1;
    }
    TRKLock(&ring->lock);
    endSize = ring->capacity - (ring->write - ring->start);
    if (endSize >= size) {
        memcpy(ring->write, data, size);
        ring->write += size;
    } else {
        memcpy(ring->write, data, endSize);
        memcpy(ring->start, data + endSize, size - endSize);
        ring->write = ring->start + size - endSize;
    }
    if (ring->capacity == (ring->write - ring->start)) {
        ring->write = ring->start;
    }
    ring->freeSize -= size;
    ring->usedSize += size;
    TRKUnlock(&ring->lock);
    return 0;
}

int TRKRingRead(TRKRing* ring, u8* data, u32 size) {
    int endSize; // Until the end of the memory
    if (size > ring->usedSize) {
        return -1;
    }
    TRKLock(&ring->lock);
    endSize = ring->capacity - (ring->read - ring->start);
    if (size < endSize) {
        memcpy(data, ring->read, size);
        ring->read += size;
    } else {
        memcpy(data, ring->read, endSize);
        memcpy(data + endSize, ring->start, size - endSize);
        ring->read = ring->start + size - endSize;
    }
    if (ring->capacity == (ring->read - ring->start)) {
        ring->read = ring->start;
    }
    ring->freeSize += size;
    ring->usedSize -= size;
    TRKUnlock(&ring->lock);
    return 0;
}
