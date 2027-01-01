#include "nw4r/snd.h"

namespace nw4r {
namespace snd {

void SoundHandle::detail_AttachSoundAsTempHandle(detail::BasicSound* sound) {
    sound_ = sound;
    if (sound->IsAttachedTempGeneralHandle()) {
        sound_->DetachTempGeneralHandle();
    }
    sound_->tempHandle_ = this;
}

void SoundHandle::detail_AttachSound(detail::BasicSound* sound) {
    sound_ = sound;
    if (sound->IsAttachedGeneralHandle()) {
        sound_->DetachGeneralHandle();
    }
    sound_->handle_ = this;
}

void SoundHandle::DetachSound() {
    if (IsAttachedSound()) {
        if (sound_->handle_ == this) {
            sound_->handle_ = NULL;
        }
        if (sound_->tempHandle_ == this) {
            sound_->tempHandle_ = NULL;
        }
    }
    if (sound_ != NULL) {
        sound_ = NULL;
    }
}

} // namespace snd
} // namespace nw4r
