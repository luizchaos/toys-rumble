#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

namespace detail {

namespace {

inline float HermiteInterpolation(float value0, float slope0, float value1, float slope1, float position,
                                  float distance) {
    float inverse = math::FInv(distance);
    float t = position * inverse;
    float s = t - 1.0f;
    return value0 + t * (t * ((2.0f * t - 3.0f) * (value0 - value1))) + position * s * (s * slope0 + t * slope1);
}

inline u8 LinearInterpolation(u8 a, u8 b, s16 ratio) {
    return a + ((b - a) * ratio >> 15);
}

} // namespace

float GetResKeyFrameAnmResult(const ResKeyFrameAnmData* animation, float frame) {
    const ResKeyFrameData& first = animation->frames[0];
    const ResKeyFrameData& last = animation->frames[animation->count - 1];
    if (frame <= first.frame) {
        return first.value;
    }
    if (last.frame <= frame) {
        return last.value;
    }

    // Starts where the frame would be if the distances were all equal
    float distance = frame - first.frame;
    float count = math::U16ToF32(animation->count);
    float estimate = distance * count * animation->inverseRange;
    u16 index = math::F32ToU16(estimate);
    const ResKeyFrameData* left = &animation->frames[index];
    if (frame < left->frame) {
        do {
            left--;
        } while (frame < left->frame);
    } else {
        do {
            left++;
        } while (left->frame <= frame);
        left--;
    }
    if (left->frame == frame) {
        return left->value;
    }
    const ResKeyFrameData* right = left + 1;
    float position = frame - left->frame;
    float length = right->frame - left->frame;
    return HermiteInterpolation(left->value, left->slope, right->value, right->slope, position, length);
}

u32 GetResColorAnmResult(const ResColorAnmFramesData* animation, float frame) {
    const u32* colors = animation->colors;
    float whole;
    float fraction = math::FModf(frame, &whole);
    int index = static_cast<int>(whole);
    if (fraction == 0.0f) {
        return colors[index];
    }
    const ut::Color left(colors[index]);
    const ut::Color right(colors[index + 1]);
    float scaledRatio = 32768 * fraction;
    s16 ratio = math::F32ToS16(scaledRatio);
    return ut::Color(LinearInterpolation(left.r, right.r, ratio), LinearInterpolation(left.g, right.g, ratio),
                     LinearInterpolation(left.b, right.b, ratio), LinearInterpolation(left.a, right.a, ratio));
}

} // namespace detail

} // namespace g3d
} // namespace nw4r
