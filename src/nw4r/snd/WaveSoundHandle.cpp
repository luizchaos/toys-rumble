#include "nw4r/snd_wavesound.h"

namespace nw4r {
namespace snd {

void WaveSoundHandle::DetachSound() {
    if (IsAttachedSound()) {
        if (sound_->tempSpecialHandle_ == this) {
            sound_->tempSpecialHandle_ = NULL;
        }
    }
    if (sound_ != NULL) {
        sound_ = NULL;
    }
}

} // namespace snd
} // namespace nw4r
