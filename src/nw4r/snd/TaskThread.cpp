#include "nw4r/snd_thread.h"

namespace nw4r {
namespace snd {
namespace detail {

TaskThread::TaskThread() : stackEnd_(NULL), isFinishing_(false), isCreated_(false) {}

TaskThread::~TaskThread() {
    if (isCreated_) {
        Destroy();
    }
}

bool TaskThread::Create(s32 priority, void* stack, u32 stackSize) {
    if (isCreated_) {
        Destroy();
    }
    BOOL isOk = OSCreateThread(&thread_, ThreadFunc, this, static_cast<u8*>(stack) + stackSize, stackSize, priority, 0);
    if (!isOk) {
        return false;
    }
    stackEnd_ = static_cast<u32*>(stack);
    isFinishing_ = false;
    isCreated_ = true;
    OSResumeThread(&thread_);
    return true;
}

void TaskThread::Destroy() {
    if (!isCreated_) {
        return;
    }
    isFinishing_ = true;
    TaskManager::GetInstance().CancelWaitTask();
    OSJoinThread(&thread_, NULL);
    isCreated_ = false;
}

void* TaskThread::ThreadFunc(void* arg) {
    TaskThread* thread = static_cast<TaskThread*>(arg);
    thread->ThreadProc();
    return NULL;
}

void TaskThread::ThreadProc() {
    while (!isFinishing_) {
        TaskManager::GetInstance().WaitTask();
        if (isFinishing_) {
            break;
        }
        TaskManager::GetInstance().ExecuteTask();
    }
}

} // namespace detail
} // namespace snd
} // namespace nw4r
