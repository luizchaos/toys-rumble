#ifndef NW4HBM_MATH_H
#define NW4HBM_MATH_H

#include "revolution/mtx.h"
#include "revolution/os/OSFastCast.h"
#include "types.h"

namespace nw4hbm {
namespace math {

// Angles measured in 1/256 of a turn
float SinFIdx(float angle);
float CosFIdx(float angle);
float AtanFIdx(float x);
float Atan2FIdx(float y, float x);

// `positive` when value >= 0
inline float FSelect(register float value, register float positive, register float negative) {
    register float result;

    asm {
        fsel result, value, positive, negative
    }
    return result;
}

inline float FAbs(register float value) {
    register float result;

    asm {
        fabs result, value
    }
    return result;
}

inline float U16ToF32(u16 value) {
    float result;
    OSu16tof32(&value, &result);
    return result;
}

inline u16 F32ToU16(float value) {
    u16 result;
    OSf32tou16(&value, &result);
    return result;
}

inline float SinDeg(float degrees) {
    return SinFIdx(degrees * (256.0f / 360.0f));
}

inline float CosDeg(float degrees) {
    return CosFIdx(degrees * (256.0f / 360.0f));
}

inline float Atan2Deg(float y, float x) {
    return Atan2FIdx(y, x) * (360.0f / 256.0f);
}

struct _VEC2 {
    float x;
    float y;
};

struct VEC2 : _VEC2 {
    VEC2() {}
    VEC2(float x, float y) {
        this->x = x;
        this->y = y;
    }

    operator float*() { return reinterpret_cast<float*>(this); }
    operator const float*() const { return reinterpret_cast<const float*>(this); }
};

struct _VEC3 {
    float x;
    float y;
    float z;
};

struct VEC3 : _VEC3 {
    VEC3() {}
    VEC3(float x, float y, float z) {
        this->x = x;
        this->y = y;
        this->z = z;
    }

    operator Vec*() { return reinterpret_cast<Vec*>(this); }
    operator const Vec*() const { return reinterpret_cast<const Vec*>(this); }
};

// Rows first. The last column is the translation.
struct _MTX34 {
    union {
        float m[3][4];
        float a[12];
    };
};

struct MTX34 : _MTX34 {
    typedef f32 (*Rows)[4];
    typedef const f32 (*ConstRows)[4];

    MTX34() {}

    operator Rows() { return m; }
    operator ConstRows() const { return m; }
};

inline MTX34* MTX34Copy(MTX34* result, const MTX34* matrix) {
    PSMTXCopy(*matrix, *result);
    return result;
}

inline MTX34* MTX34Identity(MTX34* result) {
    PSMTXIdentity(*result);
    return result;
}

inline MTX34* MTX34Mult(MTX34* result, const MTX34* a, const MTX34* b) {
    PSMTXConcat(*a, *b, *result);
    return result;
}

} // namespace math
} // namespace nw4hbm

#endif
