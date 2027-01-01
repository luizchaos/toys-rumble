#include <string.h>

#include "nw4r/snd_stream.h"

namespace nw4r {
namespace snd {
namespace detail {

void StrmBufferPool::Setup(void* memory, u32 size, int count) {
    if (count == 0) {
        return;
    }
    ut::AutoInterruptLock lock;
    memory_ = memory;
    size_ = size;
    blockSize_ = size / count;
    blockCount_ = count;
    usedCount_ = 0;
    memset(&usedFlags_, 0, sizeof(usedFlags_));
}

void StrmBufferPool::Shutdown() {
    ut::AutoInterruptLock lock;
    memory_ = NULL;
    size_ = 0;
    blockSize_ = 0;
    blockCount_ = 0;
}

void* StrmBufferPool::Alloc() {
    ut::AutoInterruptLock lock;
    if (usedCount_ >= blockCount_) {
        return NULL;
    }
    int byteCount = ut::RoundUp(blockCount_, BITS_PER_BYTE) / BITS_PER_BYTE;
    for (int i = 0; i < byteCount; i++) {
        u8 flags = static_cast<u8>(usedFlags_[i]);
        if (flags == 0xFF) {
            continue;
        }
        u8 mask = 1 << 0;
        for (int j = 0; j < BITS_PER_BYTE; j++, mask <<= 1) {
            if (flags & mask) {
                continue;
            }
            usedFlags_[i] |= mask;
            usedCount_++;
            return ut::AddOffset(memory_, blockSize_ * (j + i * BITS_PER_BYTE));
        }
    }
    return NULL;
}

void StrmBufferPool::Free(void* block) {
    ut::AutoInterruptLock lock;
    s32 offset = ut::GetDistance(memory_, block);
    u32 index = offset / blockSize_;
    u32 byte = index / BITS_PER_BYTE;
    u32 bit = index % BITS_PER_BYTE;
    usedFlags_[byte] &= ~(1 << bit);
    usedCount_--;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
