#include "nw4r/snd_wavesound.h"

namespace nw4r {
namespace snd {
namespace detail {

ut::detail::RuntimeTypeInfo WaveSound::typeInfo(&BasicSound::typeInfo);

WaveSound::WaveSound(SoundInstanceManager<WaveSound>* manager, int priority, int ambientPriority)
    : BasicSound(priority, ambientPriority), tempSpecialHandle_(NULL), manager_(manager), isPrepared_(false) {}

bool WaveSound::Prepare(const void* file, s32 index, WsdPlayer::StartOffsetType startType, s32 startOffset,
                        const WsdPlayer::WsdCallback* callback, u32 callbackArg) {
    InitParam();
    bool isOk = wsdPlayer_.Prepare(file, index, startType, startOffset, GetVoiceOutCount(), callback, callbackArg);
    if (!isOk) {
        return false;
    }
    isPrepared_ = true;
    return true;
}

void WaveSound::Shutdown() {
    BasicSound::Shutdown();
    manager_->Free(this);
}

void WaveSound::SetChannelPriority(int priority) {
    wsdPlayer_.SetChannelPriority(priority);
}

void WaveSound::SetReleasePriorityFix(bool fix) {
    wsdPlayer_.SetReleasePriorityFix(fix);
}

void WaveSound::OnUpdatePlayerPriority() {
    manager_->UpdatePriority(this, CalcCurrentPlayerPriority());
}

bool WaveSound::IsAttachedTempSpecialHandle() {
    return tempSpecialHandle_ != NULL;
}

void WaveSound::DetachTempSpecialHandle() {
    tempSpecialHandle_->DetachSound();
}

} // namespace detail
} // namespace snd
} // namespace nw4r
