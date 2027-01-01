#include "nw4r/snd_sound.h"
#include "nw4r/snd_thread.h"

namespace nw4r {
namespace snd {
namespace detail {

PlayerHeap::PlayerHeap() : sound_(NULL), player_(NULL), start_(NULL), end_(NULL), next_(NULL) {}

PlayerHeap::~PlayerHeap() {
    Destroy();
}

bool PlayerHeap::Create(void* memory, u32 size) {
    void* end = ut::AddOffset(memory, size);
    memory = ut::RoundUp(memory, 32);
    if (memory > end) {
        return false;
    }
    start_ = memory;
    end_ = end;
    next_ = start_;
    return true;
}

void PlayerHeap::Destroy() {
    Clear();
    next_ = NULL;
}

void* PlayerHeap::Alloc(u32 size) {
    void* end = ut::AddOffset(next_, size);
    if (end > end_) {
        return NULL;
    }
    void* block = next_;
    next_ = ut::RoundUp(end, 32);
    return block;
}

void PlayerHeap::Clear() {
    SoundThread::AutoLock lock;
    DisposeCallbackManager::GetInstance().Dispose(start_, ut::GetDistance(start_, next_), NULL);
    DisposeCallbackManager::GetInstance().DisposeWave(start_, ut::GetDistance(start_, next_), NULL);
    next_ = start_;
}

u32 PlayerHeap::GetFreeSize() const {
    return ut::GetDistance(next_, end_);
}

void PlayerHeap::AttachSound(BasicSound* sound) {
    sound_ = sound;
}

void PlayerHeap::DetachSound(BasicSound*) {
    sound_ = NULL;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
