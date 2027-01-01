#include "nw4r/snd_thread.h"

namespace nw4r {
namespace snd {
namespace detail {

DisposeCallbackManager& DisposeCallbackManager::GetInstance() {
    ut::AutoInterruptLock lock;
    static DisposeCallbackManager instance;
    return instance;
}

DisposeCallbackManager::DisposeCallbackManager() {}

void DisposeCallbackManager::RegisterDisposeCallback(DisposeCallback* callback) {
    callbacks_.PushBack(callback);
}

void DisposeCallbackManager::UnregisterDisposeCallback(DisposeCallback* callback) {
    callbacks_.Erase(callback);
}

void DisposeCallbackManager::Dispose(void* data, u32 size, void*) {
    const void* start = data;
    const void* end = static_cast<u8*>(data) + size;
    SoundThread::AutoLock lock;
    for (DisposeCallbackList::Iterator it = GetInstance().callbacks_.GetBeginIter();
         it != GetInstance().callbacks_.GetEndIter();) {
        DisposeCallbackList::Iterator current = it++;
        current->InvalidateData(start, end);
    }
}

void DisposeCallbackManager::DisposeWave(void* data, u32 size, void*) {
    const void* start = data;
    const void* end = static_cast<u8*>(data) + size;
    SoundThread::AutoLock lock;
    for (DisposeCallbackList::Iterator it = GetInstance().callbacks_.GetBeginIter();
         it != GetInstance().callbacks_.GetEndIter();) {
        DisposeCallbackList::Iterator current = it++;
        current->InvalidateWaveData(start, end);
    }
}

} // namespace detail
} // namespace snd
} // namespace nw4r
