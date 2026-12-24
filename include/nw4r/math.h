#ifndef NW4R_MATH_H
#define NW4R_MATH_H

#include "types.h"

namespace nw4r {
namespace math {

// 1 / sqrt(x), with less precision than the C library
float FrSqrt(float x);

inline float FSqrt(float x) {
    return x <= 0.0f ? 0.0f : x * FrSqrt(x);
}

// Angles measured in 1/256 of a turn
float SinFIdx(float angle);
float CosFIdx(float angle);
float Atan2FIdx(float y, float x);

inline float SinDeg(float degrees) {
    return SinFIdx(degrees * (256.0f / 360.0f));
}

inline float CosDeg(float degrees) {
    return CosFIdx(degrees * (256.0f / 360.0f));
}

inline float Atan2Deg(float y, float x) {
    return Atan2FIdx(y, x) * (360.0f / 256.0f);
}

struct VEC2 {
    float x;
    float y;
};

inline float VEC2Len(const VEC2* v) {
    return FSqrt(v->x * v->x + v->y * v->y);
}

} // namespace math
} // namespace nw4r

#endif
