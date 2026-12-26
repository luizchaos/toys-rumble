#ifndef GAME_CORE_MATH_H
#define GAME_CORE_MATH_H

#include <algorithm>
#include <math.h>

#include "nw4r/math.h"

template <typename T> inline T Max(T a, T b) {
    return a < b ? b : a;
}

template <typename T> inline T Min(T a, T b) {
    return b < a ? b : a;
}

template <typename T> inline T Clamp(T value, T low, T high) {
    return std::min(std::max(low, value), high);
}

// False when the vector has no direction
inline bool NormalizeSafe(nw4r::math::VEC3* result, const nw4r::math::VEC3* v) {
    if (v->x == 0.0f && v->y == 0.0f && v->z == 0.0f) {
        return false;
    }
    nw4r::math::VEC3 normalized;
    nw4r::math::VEC3Normalize(&normalized, v);
    if (isfinite(normalized.x) && isfinite(normalized.y) && isfinite(normalized.z)) {
        *result = normalized;
        return true;
    }
    return false;
}

// False when the matrix has no inverse
inline bool Invert(nw4r::math::MTX34* result, const nw4r::math::MTX34* mtx) {
    return nw4r::math::MTX34Inv(result, mtx);
}

inline nw4r::math::VEC3 Transform(const nw4r::math::MTX34& mtx, const nw4r::math::VEC3& v) {
    nw4r::math::VEC3 result;
    nw4r::math::VEC3Transform(&result, &mtx, &v);
    return result;
}

inline nw4r::math::VEC3 Cross(const nw4r::math::VEC3& a, const nw4r::math::VEC3& b) {
    nw4r::math::VEC3 result;
    nw4r::math::VEC3Cross(&result, &a, &b);
    return result;
}

float Pow(float base, int exponent);

// Equivalent angles, in degrees
float WrapAngle(float angle);       // From 0 to 360
float WrapSignedAngle(float angle); // From -180 to 180

#endif
