#include "nw4r/snd_voice.h"

namespace nw4r {
namespace snd {
namespace detail {

void LfoParam::Init() {
    depth = 0.0f;
    range = 1;
    speed = 6.25f;
    delay = 0;
}

void Lfo::Reset() {
    counter_ = 0.0f;
    delayCounter_ = 0;
}

void Lfo::Update(int milliseconds) {
    if (delayCounter_ < param_.delay) {
        if (delayCounter_ + milliseconds <= param_.delay) {
            delayCounter_ += milliseconds;
            return;
        }
        milliseconds -= param_.delay - delayCounter_;
        delayCounter_ = param_.delay;
    }
    counter_ += param_.speed * milliseconds / 1000;
    counter_ -= static_cast<int>(counter_);
}

float Lfo::GetValue() const {
    if (param_.depth == 0.0f) {
        return 0.0f;
    }
    if (delayCounter_ < param_.delay) {
        return 0.0f;
    }
    float value = GetSinIdx(4 * (TABLE_SIZE * counter_)) / static_cast<float>(TABLE_SIZE * 4 - 1);
    value *= param_.depth;
    value *= param_.range;
    return value;
}

s8 Lfo::GetSinIdx(int index) {
    static const s8 sines[TABLE_SIZE + 1] = {
        0, 6, 12, 19, 25, 31, 37, 43, 49, 54, 60, 65, 71, 76, 81, 85, 90,
        94, 98, 102, 106, 109, 112, 115, 117, 120, 122, 123, 125, 126, 126, 127, 127,
    };

    if (index < TABLE_SIZE) {
        return sines[index];
    } else if (index < TABLE_SIZE * 2) {
        return sines[TABLE_SIZE - (index - TABLE_SIZE)];
    } else if (index < TABLE_SIZE * 3) {
        return -sines[index - TABLE_SIZE * 2];
    } else {
        return -sines[TABLE_SIZE - (index - TABLE_SIZE * 3)];
    }
}

} // namespace detail
} // namespace snd
} // namespace nw4r
