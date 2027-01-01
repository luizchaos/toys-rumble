#include "nw4r/snd_stream.h"

namespace nw4r {
namespace snd {
namespace detail {

ut::detail::RuntimeTypeInfo StrmSound::typeInfo(&BasicSound::typeInfo);

StrmSound::StrmSound(SoundInstanceManager<StrmSound>* manager, int priority, int ambientPriority)
    : BasicSound(priority, ambientPriority), tempSpecialHandle_(NULL), manager_(manager) {}

void StrmSound::InitParam() {
    BasicSound::InitParam();
    for (int i = 0; i < sizeof(trackVolumes_) / sizeof(trackVolumes_[0]); i++) {
        trackVolumes_[i].InitValue(0.0f);
        trackVolumes_[i].SetTarget(1.0f, 1);
    }
}

StrmPlayer::SetupResult StrmSound::Setup(StrmBufferPool* pool, int channelCount, u16 trackMask) {
    InitParam();
    return strmPlayer_.Setup(pool, channelCount, trackMask, GetVoiceOutCount());
}

bool StrmSound::Prepare(StrmPlayer::StartOffsetType startType, s32 startOffset, ut::FileStream* stream) {
    bool isOk = strmPlayer_.Prepare(stream, startType, startOffset);
    if (!isOk) {
        strmPlayer_.Shutdown();
        return false;
    }
    return true;
}

void StrmSound::UpdateMoveValue() {
    BasicSound::UpdateMoveValue();
    for (int i = 0; i < static_cast<int>(sizeof(trackVolumes_) / sizeof(trackVolumes_[0])); i++) {
        if (strmPlayer_.GetPlayerTrack(i)) {
            trackVolumes_[i].Update();
        }
    }
}

void StrmSound::UpdateParam() {
    BasicSound::UpdateParam();
    for (int i = 0; i < static_cast<int>(sizeof(trackVolumes_) / sizeof(trackVolumes_[0])); i++) {
        if (strmPlayer_.GetPlayerTrack(i)) {
            strmPlayer_.SetTrackVolume(1 << i, trackVolumes_[i].GetValue());
        }
    }
}

void StrmSound::SetTrackVolume(u32 trackMask, float volume, int frames) {
    ut::AutoInterruptLock lock;
    for (int i = 0; i < static_cast<int>(sizeof(trackVolumes_) / sizeof(trackVolumes_[0])) && trackMask != 0;
         i++, trackMask >>= 1) {
        StrmPlayer::StrmTrack* track = strmPlayer_.GetPlayerTrack(i);
        if (track != NULL && (trackMask & 1) != 0) {
            if (volume < 0.0f) {
                volume = 0.0f;
            }
            trackVolumes_[i].SetTarget(volume, frames);
        }
    }
}

void StrmSound::Shutdown() {
    BasicSound::Shutdown();
    manager_->Free(this);
}

void StrmSound::OnUpdatePlayerPriority() {
    manager_->UpdatePriority(this, CalcCurrentPlayerPriority());
}

bool StrmSound::IsAttachedTempSpecialHandle() {
    return tempSpecialHandle_ != NULL;
}

void StrmSound::DetachTempSpecialHandle() {
    tempSpecialHandle_->DetachSound();
}

} // namespace detail
} // namespace snd
} // namespace nw4r
