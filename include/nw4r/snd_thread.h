#ifndef NW4R_SND_THREAD_H
#define NW4R_SND_THREAD_H

#include "nw4r/snd.h"
#include "revolution/os/OSMessage.h"
#include "revolution/os/OSMutex.h"

// The threads of the sound library

namespace nw4r {
namespace snd {
namespace detail {

// Something slow, like reading a file, for the thread of tasks
class Task : private ut::NonCopyable {
    friend class TaskManager;

public:
    typedef ut::LinkList<Task, 4> LinkList;

    Task() : isBusy_(false) {}
    virtual ~Task();
    virtual void Execute() = 0;
    virtual void Cancel() = 0;   // Before it starts
    virtual void OnCancel() = 0; // While it runs

private:
    ut::LinkListNode node_;
    bool isBusy_;
};

// The tasks that wait
class TaskManager {
public:
    enum TaskPriority {
        PRIORITY_LOW,
        PRIORITY_MIDDLE,
        PRIORITY_HIGH,
        PRIORITY_NUM,
    };

    static TaskManager& GetInstance();

    void AppendTask(Task* task, TaskPriority priority);
    Task* ExecuteTask();
    void CancelTask(Task* task);
    void CancelAllTask();
    void WaitTask();
    void CancelWaitTask();

private:
    TaskManager();

    Task* GetNextTask();
    Task* GetNextTask(TaskPriority priority, bool remove);
    Task* PopTask();

    Task::LinkList tasks_[PRIORITY_NUM];
    Task* volatile currentTask_;
    bool isWaitCancelled_;
    OSThreadQueue appendQueue_;
    OSThreadQueue doneQueue_;
};

class TaskThread {
public:
    TaskThread();
    ~TaskThread();

    bool Create(s32 priority, void* stack, u32 stackSize);
    void Destroy();

private:
    static void* ThreadFunc(void* arg);
    void ThreadProc();

    OSThread thread_;
    u32* stackEnd_;
    bool isFinishing_;
    bool isCreated_;
};

// Updates all the sounds, in each frame of AX
class SoundThread {
public:
    class SoundFrameCallback {
    public:
        ut::LinkListNode node;

        virtual ~SoundFrameCallback() {}
        virtual void OnBeginSoundFrame() {}
        virtual void OnEndSoundFrame() {}
    };

    class PlayerCallback {
    public:
        ut::LinkListNode node;

        virtual ~PlayerCallback() {}
        virtual void OnUpdateFrameSoundThread() {}
        virtual void OnUpdateVoiceSoundThread() {}
        virtual void OnShutdownSoundThread() {}
    };

    // While it exists, the sounds do not change
    class AutoLock : private ut::NonCopyable {
    public:
        AutoLock() { SoundThread::GetInstance().Lock(); }
        ~AutoLock() { SoundThread::GetInstance().Unlock(); }
    };

    static SoundThread& GetInstance();

    bool Create(s32 priority, void* stack, u32 stackSize);
    void Shutdown();
    void RegisterPlayerCallback(PlayerCallback* callback);
    void UnregisterPlayerCallback(PlayerCallback* callback);
    void Lock() { OSLockMutex(&mutex_); }
    void Unlock() { OSUnlockMutex(&mutex_); }

private:
    enum ThreadMessage {
        MESSAGE_NONE,
        MESSAGE_AX_CALLBACK,
        MESSAGE_SHUTDOWN,
    };

    enum { MESSAGE_MAX = 4 };

    typedef ut::LinkList<SoundFrameCallback, 0> SoundFrameCallbackList;
    typedef ut::LinkList<PlayerCallback, 0> PlayerCallbackList;

    SoundThread();

    static void AxCallbackFunc();
    void AxCallbackProc();
    static void* SoundThreadFunc(void* arg);
    void SoundThreadProc();
    void FrameProcess();

    OSThread thread_;
    OSThreadQueue threadQueue_;
    OSMessageQueue messageQueue_;
    OSMessage messages_[MESSAGE_MAX];
    void* stackEnd_;
    OSMutex mutex_;
    AxManager::CallbackListNode axCallback_;
    SoundFrameCallbackList soundFrameCallbacks_;
    PlayerCallbackList playerCallbacks_;
    u32 processTicks_; // How long the last frame took
    bool isCreated_;
    bool isPaused_;
};

// Tells the sounds when the memory of some data will be freed
class DisposeCallbackManager {
public:
    static DisposeCallbackManager& GetInstance();

    void RegisterDisposeCallback(DisposeCallback* callback);
    void UnregisterDisposeCallback(DisposeCallback* callback);

    void Dispose(void* data, u32 size, void* arg);
    void DisposeWave(void* data, u32 size, void* arg);

private:
    typedef ut::LinkList<DisposeCallback, 0> DisposeCallbackList;

    DisposeCallbackManager();

    DisposeCallbackList callbacks_;
};

} // namespace detail
} // namespace snd
} // namespace nw4r

#endif
