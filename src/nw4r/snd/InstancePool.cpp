#include "nw4r/snd_voice.h"

namespace nw4r {
namespace snd {
namespace detail {

u32 PoolImpl::CreateImpl(void* memory, u32 size, u32 blockSize) {
    ut::AutoInterruptLock lock;
    u8* block = static_cast<u8*>(ut::RoundUp(memory, 4));
    blockSize = ut::RoundUp(blockSize, 4);
    u32 count = (size - (block - static_cast<u8*>(memory))) / blockSize;
    for (u32 i = 0; i < count; i++, block += blockSize) {
        PoolImpl* head = reinterpret_cast<PoolImpl*>(block);
        head->next_ = next_;
        next_ = head;
    }
    return count;
}

void PoolImpl::DestroyImpl(void* memory, u32 size) {
    ut::AutoInterruptLock lock;
    void* start = memory;
    void* end = static_cast<u8*>(start) + size;
    PoolImpl* previous = this;
    for (PoolImpl* block = next_; block != NULL; block = block->next_) {
        if (start <= block && block < end) {
            previous->next_ = block->next_;
        } else {
            previous = block;
        }
    }
}

int PoolImpl::CountImpl() const {
    ut::AutoInterruptLock lock;
    int count = 0;
    for (PoolImpl* block = next_; block != NULL; block = block->next_) {
        count++;
    }
    return count;
}

void* PoolImpl::AllocImpl() {
    ut::AutoInterruptLock lock;
    if (next_ == NULL) {
        return NULL;
    }
    PoolImpl* head = next_;
    next_ = head->next_;
    return head;
}

void PoolImpl::FreeImpl(void* block) {
    ut::AutoInterruptLock lock;
    PoolImpl* head = static_cast<PoolImpl*>(block);
    head->next_ = next_;
    next_ = head;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
