#ifndef GAME_CORE_MATH_H
#define GAME_CORE_MATH_H

#include <algorithm>

template <typename T> inline T Max(T a, T b) {
    return a < b ? b : a;
}

template <typename T> inline T Min(T a, T b) {
    return b < a ? b : a;
}

template <typename T> inline T Clamp(T value, T low, T high) {
    return std::min(std::max(low, value), high);
}

float Pow(float base, int exponent);

// Equivalent angles, in degrees
float WrapAngle(float angle);       // From 0 to 360
float WrapSignedAngle(float angle); // From -180 to 180

#endif
