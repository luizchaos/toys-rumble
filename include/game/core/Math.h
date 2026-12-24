#ifndef GAME_CORE_MATH_H
#define GAME_CORE_MATH_H

template <typename T> inline T Max(T a, T b) {
    return a < b ? b : a;
}

template <typename T> inline T Min(T a, T b) {
    return b < a ? b : a;
}

#endif
