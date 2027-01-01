#include "nw4r/snd_voice.h"

namespace nw4r {
namespace snd {
namespace detail {

AxVoiceManager& AxVoiceManager::GetInstance() {
    static AxVoiceManager instance;
    return instance;
}

AxVoiceManager::AxVoiceManager() : isInitialized_(false) {}

u32 AxVoiceManager::GetRequiredMemSize(int voiceCount) {
    return (voiceCount + VOICE_MARGIN) * sizeof(AxVoice);
}

void AxVoiceManager::Setup(void* memory, u32 size) {
    if (isInitialized_) {
        return;
    }
    voiceCount_ = size / sizeof(AxVoice);
    u8* next = static_cast<u8*>(memory);
    for (u32 i = 0; i < voiceCount_; i++) {
        freeVoices_.PushBack(new (next) AxVoice);
        next += sizeof(AxVoice);
    }
    isInitialized_ = true;
}

void AxVoiceManager::Shutdown() {
    if (!isInitialized_) {
        return;
    }
    while (!activeVoices_.IsEmpty()) {
        AxVoice& voice = activeVoices_.GetFront();
        activeVoices_.PopFront();
        if (voice.block_.IsAvailable()) {
            voice.Stop();
            if (voice.callback_ != NULL) {
                voice.callback_(&voice, AxVoice::CALLBACK_STATUS_CANCEL, voice.callbackArg_);
            }
            FreeAxVoice(&voice);
        }
    }
    // BUG: should take the voices out of `reservedVoices_`
    while (!reservedVoices_.IsEmpty()) {
        AxVoice& voice = reservedVoices_.GetFront();
        activeVoices_.PopFront();
        if (voice.block_.IsAvailable()) {
            voice.Stop();
            if (voice.callback_ != NULL) {
                voice.callback_(&voice, AxVoice::CALLBACK_STATUS_CANCEL, voice.callbackArg_);
            }
            FreeAxVoice(&voice);
        }
    }
    while (!freeVoices_.IsEmpty()) {
        AxVoice& voice = freeVoices_.GetFront();
        freeVoices_.PopFront();
        voice.~AxVoice();
    }
    isInitialized_ = false;
}

AxVoice* AxVoiceManager::Alloc() {
    ut::AutoInterruptLock lock;
    FreeAllReservedAxVoice();
    if (freeVoices_.IsEmpty()) {
        return NULL;
    }
    AxVoice* memory = &freeVoices_.GetFront();
    freeVoices_.PopFront();
    AxVoice* voice = new (memory) AxVoice();
    activeVoices_.PushBack(memory);
    return voice;
}

void AxVoiceManager::Free(AxVoice* voice) {
    voice->~AxVoice();
    ut::AutoInterruptLock lock;
    if (voice->isReservedForFree_) {
        reservedVoices_.Erase(voice);
    } else {
        activeVoices_.Erase(voice);
    }
    freeVoices_.PushBack(voice);
}

void AxVoiceManager::ReserveForFree(AxVoice* voice) {
    ut::AutoInterruptLock lock;
    activeVoices_.Erase(voice);
    reservedVoices_.PushBack(voice);
}

AxVoice* AxVoiceManager::AcquireAxVoice(u32 priority, AxVoice::AxVoiceCallback callback, void* arg) {
    ut::AutoInterruptLock lock;
    AxVoice* voice = Alloc();
    if (voice == NULL) {
        return NULL;
    }
    AXVPB* block = AXAcquireVoice(priority, AxVoice::VoiceCallback, reinterpret_cast<u32>(voice));
    if (block == NULL) {
        Free(voice);
        return NULL;
    }
    voice->block_.Set(block);
    voice->callback_ = callback;
    voice->callbackArg_ = arg;
    return voice;
}

void AxVoiceManager::FreeAxVoice(AxVoice* voice) {
    ut::AutoInterruptLock lock;
    if (voice->block_.IsAvailable()) {
        AXFreeVoice(voice->block_);
    }
    Free(voice);
}

void AxVoiceManager::ReserveForFreeAxVoice(AxVoice* voice) {
    ut::AutoInterruptLock lock;
    voice->isReservedForFree_ = true;
    ReserveForFree(voice);
}

void AxVoiceManager::FreeAllReservedAxVoice() {
    while (!reservedVoices_.IsEmpty()) {
        AxVoice& voice = reservedVoices_.GetFront();
        if (voice.callback_ != NULL) {
            voice.callback_(&voice, AxVoice::CALLBACK_STATUS_DROP_DSP, voice.callbackArg_);
        }
        GetInstance().FreeAxVoice(&voice);
    }
}

} // namespace detail
} // namespace snd
} // namespace nw4r
