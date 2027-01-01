#include "nw4r/ut.h"
#include "revolution/os/OSMutex.h"

namespace nw4r {
namespace ut {
namespace {

class LCImpl {
public:
    class AutoLock {
    public:
        AutoLock(LCImpl& cache) : mutex_(cache.mutex_) { OSLockMutex(&mutex_); }
        ~AutoLock() { OSUnlockMutex(&mutex_); }

    private:
        OSMutex& mutex_;
    };

    LCImpl() : isEnabled_(false) { OSInitMutex(&mutex_); }

    void Enable() {
        AutoLock lock(*this);
        if (!isEnabled_) {
            LCEnable();
            isEnabled_ = true;
        }
    }
    void Disable() {
        AutoLock lock(*this);
        if (isEnabled_) {
            LC::QueueWaitEx(0);
            LCDisable();
            isEnabled_ = false;
        }
    }
    bool Lock() {
        OSLockMutex(&mutex_);
        if (isEnabled_) {
            LC::QueueWaitEx(0);
            return true;
        }
        OSUnlockMutex(&mutex_);
        return false;
    }
    void Unlock() {
        LC::QueueWaitEx(0);
        OSUnlockMutex(&mutex_);
    }

private:
    bool isEnabled_;
    mutable OSMutex mutex_;
};

static LCImpl sCache;

} // namespace

namespace LC {

void Enable() {
    sCache.Enable();
}

void Disable() {
    sCache.Disable();
}

bool Lock() {
    return sCache.Lock();
}

void Unlock() {
    sCache.Unlock();
}

void LoadBlocks(void* target, void* source, u32 blockCount) {
    LCLoadBlocks(target, source, blockCount);
}

void StoreBlocks(void* target, void* source, u32 blockCount) {
    LCStoreBlocks(target, source, blockCount);
}

void StoreData(void* target, void* source, u32 size) {
    LCStoreData(target, source, size);
}

} // namespace LC
} // namespace ut
} // namespace nw4r
