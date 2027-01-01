#include "nw4r/snd_thread.h"
#include "nw4r/snd_voice.h"

namespace nw4r {
namespace snd {
namespace detail {

VoiceManager& VoiceManager::GetInstance() {
    static VoiceManager instance;
    return instance;
}

VoiceManager::VoiceManager() : isInitialized_(false) {}

u32 VoiceManager::GetRequiredMemSize(int voiceCount) {
    return sizeof(Voice) * voiceCount;
}

void VoiceManager::Setup(void* memory, u32 size) {
    if (isInitialized_) {
        return;
    }
    u32 voiceCount = size / sizeof(Voice);
    u8* next = static_cast<u8*>(memory);
    for (int i = 0; i < voiceCount; i++) {
        freeVoices_.PushBack(new (next) Voice);
        next += sizeof(Voice);
    }
    isInitialized_ = true;
}

void VoiceManager::Shutdown() {
    if (!isInitialized_) {
        return;
    }
    StopAllVoices();
    while (!freeVoices_.IsEmpty()) {
        Voice& voice = freeVoices_.GetFront();
        freeVoices_.PopFront();
        voice.~Voice();
    }
    isInitialized_ = false;
}

void VoiceManager::StopAllVoices() {
    ut::AutoInterruptLock lock;
    while (!voices_.IsEmpty()) {
        Voice& voice = voices_.GetFront();
        voice.Stop();
        if (voice.callback_ != NULL) {
            voice.callback_(&voice, Voice::CALLBACK_STATUS_CANCEL, voice.callbackArg_);
        }
        voice.Free();
    }
}

Voice* VoiceManager::AllocVoice(int channelCount, int outCount, int priority, Voice::VoiceCallback callback,
                                void* callbackArg) {
    ut::AutoInterruptLock lock;
    if (freeVoices_.IsEmpty() && !DropLowestPriorityVoice(priority)) {
        return NULL;
    }
    Voice& voice = freeVoices_.GetFront();
    if (!voice.Acquire(channelCount, outCount, priority, callback, callbackArg)) {
        return NULL;
    }
    voice.priority_ = priority & Voice::PRIORITY_MAX;
    AppendVoiceList(&voice);
    UpdateEachVoicePriority(voices_.GetIteratorFromPointer(&voice), voices_.GetEndIter());
    DisposeCallbackManager::GetInstance().RegisterDisposeCallback(&voice);
    return &voice;
}

void VoiceManager::FreeVoice(Voice* voice) {
    ut::AutoInterruptLock lock;
    DisposeCallbackManager::GetInstance().UnregisterDisposeCallback(voice);
    RemoveVoiceList(voice);
}

void VoiceManager::UpdateAllVoices() {
    for (Voice::LinkList::Iterator it = voices_.GetBeginIter(); it != voices_.GetEndIter();) {
        Voice::LinkList::Iterator current = it++;
        current->StopFinished();
    }
    for (Voice::LinkList::Iterator it = voices_.GetBeginIter(); it != voices_.GetEndIter();) {
        Voice::LinkList::Iterator current = it++;
        current->Calc();
    }

    ut::AutoInterruptLock lock;
    for (Voice::LinkList::Iterator it = voices_.GetBeginIter(); it != voices_.GetEndIter();) {
        Voice::LinkList::Iterator current = it++;
        current->Update();
    }
}

void VoiceManager::NotifyVoiceUpdate() {
    ut::AutoInterruptLock lock;
    for (Voice::LinkList::Iterator it = voices_.GetBeginIter(); it != voices_.GetEndIter();) {
        Voice::LinkList::Iterator current = it++;
        current->ResetDelta();
    }
}

void VoiceManager::AppendVoiceList(Voice* voice) {
    ut::AutoInterruptLock lock;
    freeVoices_.Erase(voice);
    Voice::LinkList::RevIterator it = voices_.GetEndReverseIter();
    for (; it != voices_.GetBeginReverseIter(); ++it) {
        if (it->GetPriority() <= voice->GetPriority()) {
            break;
        }
    }
    voices_.Insert(it.GetBase(), voice);
}

void VoiceManager::RemoveVoiceList(Voice* voice) {
    ut::AutoInterruptLock lock;
    voices_.Erase(voice);
    freeVoices_.PushBack(voice);
}

void VoiceManager::ChangeVoicePriority(Voice* voice) {
    ut::AutoInterruptLock lock;
    RemoveVoiceList(voice);
    AppendVoiceList(voice);
    UpdateEachVoicePriority(voices_.GetIteratorFromPointer(voice), voices_.GetEndIter());
}

void VoiceManager::UpdateEachVoicePriority(const Voice::LinkList::Iterator& begin,
                                           const Voice::LinkList::Iterator& end) {
    for (Voice::LinkList::Iterator it = begin; it != end; ++it) {
        if (it->GetPriority() <= AX_PRIORITY_MIN) {
            return;
        }
        if (it->GetPriority() != Voice::PRIORITY_MAX) {
            it->UpdateVoicesPriority();
        }
    }
}

void VoiceManager::UpdateAllVoicesSync(u32 sync) {
    ut::AutoInterruptLock lock;
    for (Voice::LinkList::Iterator it = voices_.GetBeginIter(); it != voices_.GetEndIter();) {
        Voice::LinkList::Iterator current = it++;
        if (current->isActive_) {
            current->sync_ |= sync;
        }
    }
}

// Returns how many AxVoices are free now
int VoiceManager::DropLowestPriorityVoice(int priority) {
    int count = 0;
    if (freeVoices_.IsEmpty()) {
        Voice& voice = voices_.GetFront();
        if (voice.GetPriority() > priority) {
            return 0;
        }
        count = voice.GetAxVoiceCount();
        voice.Stop();
        voice.Free();
        if (voice.callback_ != NULL) {
            voice.callback_(&voice, Voice::CALLBACK_STATUS_DROP_VOICE, voice.callbackArg_);
        }
    }
    return count;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
