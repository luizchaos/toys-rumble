#include "game/core/Easing.h"

#include "nw4r/math.h"

namespace Easing {

float SlowEnd(float time) {
    return nw4r::math::SinDeg(90.0f * time);
}

float SlowStart(float time) {
    return 1.0f - nw4r::math::CosDeg(90.0f * time);
}

} // namespace Easing
