#include "nw4r/snd_thread.h"
#include "nw4r/snd_voice.h"
#include "revolution/os/OSTime.h"

namespace nw4r {
namespace snd {
namespace detail {

SoundThread::SoundThread() : stackEnd_(NULL), isCreated_(false), isPaused_(false) {
    OSInitMessageQueue(&messageQueue_, messages_, MESSAGE_MAX);
    OSInitThreadQueue(&threadQueue_);
    OSInitMutex(&mutex_);
}

SoundThread& SoundThread::GetInstance() {
    static SoundThread instance;
    return instance;
}

bool SoundThread::Create(s32 priority, void* stack, u32 stackSize) {
    if (isCreated_) {
        return true;
    }
    isCreated_ = true;
    stackEnd_ = stack;
    BOOL isOk = OSCreateThread(&thread_, SoundThreadFunc, &GetInstance(), static_cast<u8*>(stack) + stackSize,
                               stackSize, priority, 0);
    if (isOk) {
        OSResumeThread(&thread_);
    }
    return isOk;
}

void SoundThread::Shutdown() {
    if (!isCreated_) {
        return;
    }
    OSJamMessage(&GetInstance().messageQueue_, reinterpret_cast<OSMessage>(MESSAGE_SHUTDOWN), OS_MESSAGE_BLOCK);
    OSJoinThread(&thread_, NULL);
    isCreated_ = false;
}

void SoundThread::AxCallbackFunc() {
    GetInstance().AxCallbackProc();
}

void SoundThread::AxCallbackProc() {
    if (!isPaused_) {
        OSSendMessage(&messageQueue_, reinterpret_cast<OSMessage>(MESSAGE_AX_CALLBACK), OS_MESSAGE_NOBLOCK);
    }
    for (PlayerCallbackList::Iterator it = playerCallbacks_.GetBeginIter(); it != playerCallbacks_.GetEndIter();) {
        PlayerCallbackList::Iterator current = it++;
        current->OnUpdateVoiceSoundThread();
    }
    VoiceManager::GetInstance().NotifyVoiceUpdate();
}

void* SoundThread::SoundThreadFunc(void* arg) {
    SoundThread* thread = static_cast<SoundThread*>(arg);
    AxManager::GetInstance().RegisterCallback(&thread->axCallback_, AxCallbackFunc);
    thread->SoundThreadProc();
    AxManager::GetInstance().UnregisterCallback(&thread->axCallback_);
    return NULL;
}

void SoundThread::RegisterPlayerCallback(PlayerCallback* callback) {
    ut::AutoMutexLock lock(mutex_);
    playerCallbacks_.PushBack(callback);
}

void SoundThread::UnregisterPlayerCallback(PlayerCallback* callback) {
    ut::AutoMutexLock lock(mutex_);
    playerCallbacks_.Erase(callback);
}

void SoundThread::SoundThreadProc() {
    OSMessage message;
    while (true) {
        OSReceiveMessage(&messageQueue_, &message, OS_MESSAGE_BLOCK);
        if (reinterpret_cast<u32>(message) == MESSAGE_AX_CALLBACK) {
            FrameProcess();
        } else if (reinterpret_cast<u32>(message) == MESSAGE_SHUTDOWN) {
            for (PlayerCallbackList::Iterator it = playerCallbacks_.GetBeginIter();
                 it != playerCallbacks_.GetEndIter();) {
                PlayerCallbackList::Iterator current = it++;
                current->OnShutdownSoundThread();
            }
            break;
        }
    }
}

void SoundThread::FrameProcess() {
    ut::AutoMutexLock lock(mutex_);
    for (SoundFrameCallbackList::Iterator it = soundFrameCallbacks_.GetBeginIter();
         it != soundFrameCallbacks_.GetEndIter();) {
        SoundFrameCallbackList::Iterator current = it++;
        current->OnBeginSoundFrame();
    }

    u32 start = OSGetTick();
    AxVoiceManager::GetInstance().FreeAllReservedAxVoice();
    AxManager::GetInstance().Update();
    for (PlayerCallbackList::Iterator it = playerCallbacks_.GetBeginIter(); it != playerCallbacks_.GetEndIter();) {
        PlayerCallbackList::Iterator current = it++;
        current->OnUpdateFrameSoundThread();
    }
    ChannelManager::GetInstance().UpdateAllChannel();
    Util::CalcRandom();
    VoiceManager::GetInstance().UpdateAllVoices();
    processTicks_ = OSGetTick() - start;

    for (SoundFrameCallbackList::Iterator it = soundFrameCallbacks_.GetBeginIter();
         it != soundFrameCallbacks_.GetEndIter();) {
        SoundFrameCallbackList::Iterator current = it++;
        current->OnEndSoundFrame();
    }
}

} // namespace detail
} // namespace snd
} // namespace nw4r
