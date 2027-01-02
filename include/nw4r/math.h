#ifndef NW4R_MATH_H
#define NW4R_MATH_H

#include <math.h>

#include "revolution/mtx.h"
#include "revolution/os/OSFastCast.h"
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

void SinCosFIdx(float* sin, float* cos, float angle);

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

inline s16 F32ToS16(float value) {
    s16 result;
    OSf32tos16(&value, &result);
    return result;
}

inline u32 F32AsU32(float value) {
    return *reinterpret_cast<u32*>(&value);
}

inline s32 FGetExpPart(float x) {
    s32 bits = F32AsU32(x);
    return ((bits >> 23) & 0xFF) - 127;
}

namespace detail {

float FExp(float x);
float FLog(float x);

} // namespace detail

inline float FExp(float x) {
    return detail::FExp(x);
}

inline float FLog(float x) {
    if (x > 0.0f) {
        return detail::FLog(x);
    }
    return -(0.0f / 0.0f); // Not a number
}

u32 CntBit1(u32 bits); // How many are set

inline float FCeil(float x) {
    return ceil(x);
}

inline float FFloor(float x) {
    return floor(x);
}

// The part after the point
inline float FModf(float x, float* whole) {
    f64 value;
    float fraction = modf(x, &value);
    *whole = value;
    return fraction;
}

inline float FMod(float x, float y) {
    return fmod(x, y);
}

// An estimate, better than the one of the processor
inline float FInv(register float x) {
    register float result;
    register float value;
    register float twice;
    register float square;

    asm {
        fmr value, x
        fres result, value
        ps_add twice, result, result
        ps_mul square, result, result
        ps_nmsub result, value, square, twice
    }
    return result;
}

inline float SinRad(float radians) {
    return SinFIdx(radians * (128.0f / 3.1415927f));
}

inline float SinDeg(float degrees) {
    return SinFIdx(degrees * (256.0f / 360.0f));
}

inline float CosDeg(float degrees) {
    return CosFIdx(degrees * (256.0f / 360.0f));
}

inline void SinCosDeg(float* sin, float* cos, float degrees) {
    SinCosFIdx(sin, cos, degrees * (256.0f / 360.0f));
}

inline void SinCosRad(float* sin, float* cos, float radians) {
    SinCosFIdx(sin, cos, radians * (128.0f / 3.1415927f));
}

inline float TanFIdx(float index) {
    return tanf(index * (3.1415927f / 128.0f));
}

inline float TanDeg(float degrees) {
    return TanFIdx(degrees * (256.0f / 360.0f));
}

inline float Atan2Deg(float y, float x) {
    return Atan2FIdx(y, x) * (360.0f / 256.0f);
}

inline float Atan2Rad(float y, float x) {
    return Atan2FIdx(y, x) * (3.1415927f / 128.0f);
}

struct _VEC2 {
    float x;
    float y;
};

struct VEC2;
inline VEC2* VEC2Sub(VEC2* result, const VEC2* a, const VEC2* b);
inline float VEC2LenSq(const VEC2* v);

struct VEC2 : _VEC2 {
    VEC2() {}
    VEC2(const _VEC2& other) {
        x = other.x;
        y = other.y;
    }
    VEC2(float x, float y) {
        this->x = x;
        this->y = y;
    }

    operator float*() { return reinterpret_cast<float*>(this); }
    operator const float*() const { return reinterpret_cast<const float*>(this); }

    VEC2 operator*(float scale) const { return VEC2(scale * x, scale * y); }
    VEC2& operator+=(const VEC2& other) {
        x += other.x;
        y += other.y;
        return *this;
    }
};

struct _VEC3 {
    float x;
    float y;
    float z;
};

struct VEC3;
inline VEC3* VEC3Add(VEC3* result, const VEC3* a, const VEC3* b);
inline VEC3* VEC3Sub(VEC3* result, const VEC3* a, const VEC3* b);
inline VEC3* VEC3Scale(VEC3* result, const VEC3* v, float scale);
inline float VEC3LenSq(const VEC3* v);
inline float VEC3Dot(const VEC3* a, const VEC3* b);

struct VEC3 : _VEC3 {
    VEC3() {}
    VEC3(float x, float y, float z) {
        this->x = x;
        this->y = y;
        this->z = z;
    }

    VEC3(const _VEC3& other) {
        x = other.x;
        y = other.y;
        z = other.z;
    }

    VEC3 operator-() const { return VEC3(-x, -y, -z); }
    VEC3 operator+(const VEC3& other) const {
        VEC3 result;
        VEC3Add(&result, this, &other);
        return result;
    }
    VEC3 operator-(const VEC3& other) const {
        VEC3 result;
        VEC3Sub(&result, this, &other);
        return result;
    }
    VEC3 operator*(float scale) const {
        VEC3 result;
        VEC3Scale(&result, this, scale);
        return result;
    }
    VEC3 operator/(float divisor) const {
        float scale = 1 / divisor;
        return *this * scale;
    }
    VEC3& operator-=(const VEC3& other) {
        VEC3Sub(this, this, &other);
        return *this;
    }
    VEC3& operator*=(float scale) {
        VEC3Scale(this, this, scale);
        return *this;
    }
    VEC3& operator/=(float divisor) { return *this *= 1 / divisor; }
    float Dot(const VEC3& other) const { return VEC3Dot(this, &other); }
    float LenSq() const { return VEC3LenSq(this); }
    bool operator==(const VEC3& other) const { return x == other.x && y == other.y && z == other.z; }
    bool operator!=(const VEC3& other) const { return x != other.x || y != other.y || z != other.z; }
    VEC3& operator+=(const VEC3& other) {
        VEC3Add(this, this, &other);
        return *this;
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

struct _MTX44 {
    union {
        float m[4][4];
        float a[16];
    };
};

struct MTX44 : _MTX44 {
    typedef f32 (*Rows)[4];
    typedef const f32 (*ConstRows)[4];

    MTX44() {}

    operator Rows() { return m; }
    operator ConstRows() const { return m; }
};

struct _MTX33 {
    union {
        float m[3][3];
        float a[9];
    };
};

struct MTX33 : _MTX33 {
    MTX33() {}
};

struct MTX34 : _MTX34 {
    typedef f32 (*Rows)[4];
    typedef const f32 (*ConstRows)[4];

    MTX34() {}
    MTX34(float m00, float m01, float m02, float m03, float m10, float m11, float m12, float m13, float m20, float m21,
          float m22, float m23) {
        m[0][0] = m00;
        m[0][1] = m01;
        m[0][2] = m02;
        m[0][3] = m03;
        m[1][0] = m10;
        m[1][1] = m11;
        m[1][2] = m12;
        m[1][3] = m13;
        m[2][0] = m20;
        m[2][1] = m21;
        m[2][2] = m22;
        m[2][3] = m23;
    }

    operator Rows() { return m; }
    operator ConstRows() const { return m; }
};

inline MTX34* MTX34Copy(MTX34* result, const MTX34* matrix) {
    PSMTXCopy(*matrix, *result);
    return result;
}

// Moves `matrix` by `translation`
inline MTX34* MTX34Trans(MTX34* result, const VEC3* translation, const MTX34* matrix) {
    PSMTXTransApply(*matrix, *result, translation->x, translation->y, translation->z);
    return result;
}

inline MTX34* MTX34Identity(MTX34* result) {
    PSMTXIdentity(*result);
    return result;
}

inline VEC3* VEC3Add(register VEC3* result, register const VEC3* a, register const VEC3* b) {
    register float left;
    register float right;
    register float sum;
    // clang-format off
    asm {
        psq_l left, VEC3.x(a), 0, 0
        psq_l right, VEC3.x(b), 0, 0
        ps_add sum, left, right
        psq_st sum, VEC3.x(result), 0, 0
        psq_l left, VEC3.z(a), 1, 0
        psq_l right, VEC3.z(b), 1, 0
        ps_add sum, left, right
        psq_st sum, VEC3.z(result), 1, 0
    }
    // clang-format on
    return result;
}

inline VEC3* VEC3Sub(register VEC3* result, register const VEC3* a, register const VEC3* b) {
    register float left;
    register float right;
    register float difference;
    // clang-format off
    asm {
        psq_l left, VEC3.x(a), 0, 0
        psq_l right, VEC3.x(b), 0, 0
        ps_sub difference, left, right
        psq_st difference, VEC3.x(result), 0, 0
        psq_l left, VEC3.z(a), 1, 0
        psq_l right, VEC3.z(b), 1, 0
        ps_sub difference, left, right
        psq_st difference, VEC3.z(result), 1, 0
    }
    // clang-format on
    return result;
}

inline VEC2* VEC2Sub(VEC2* result, const VEC2* a, const VEC2* b) {
    result->x = a->x - b->x;
    result->y = a->y - b->y;
    return result;
}

inline VEC3* VEC3Lerp(register VEC3* result, register const VEC3* a, register const VEC3* b, register float t) {
    register float start;
    register float end;
    register float value;
    // clang-format off
    asm {
        psq_l start, VEC3.x(a), 0, 0
        psq_l end, VEC3.x(b), 0, 0
        ps_sub value, end, start
        ps_madds0 value, value, t, start
        psq_st value, VEC3.x(result), 0, 0
        psq_l start, VEC3.z(a), 1, 0
        psq_l end, VEC3.z(b), 1, 0
        ps_sub value, end, start
        ps_madds0 value, value, t, start
        psq_st value, VEC3.z(result), 1, 0
    }
    // clang-format on
    return result;
}

// The length squared
inline float VEC2LenSq(const VEC2* v) {
    return v->x * v->x + v->y * v->y;
}

inline VEC3* VEC3Scale(register VEC3* result, register const VEC3* v, register float scale) {
    register float pair;
    register float product;
    // clang-format off
    asm {
        psq_l pair, VEC3.x(v), 0, 0
        ps_muls0 product, pair, scale
        psq_st product, VEC3.x(result), 0, 0
        psq_l pair, VEC3.z(v), 1, 0
        ps_muls0 product, pair, scale
        psq_st product, VEC3.z(result), 1, 0
    }
    // clang-format on
    return result;
}

// The length squared
inline float VEC3LenSq(register const VEC3* v) {
    register float xy;
    register float z;
    register float result;
    // clang-format off
    asm {
        psq_l xy, VEC3.x(v), 0, 0
        ps_mul xy, xy, xy
        lfs z, VEC3.z(v)
        ps_madd result, z, z, xy
        ps_sum0 result, result, xy, xy
    }
    // clang-format on
    return result;
}

inline VEC3* VEC3Normalize(VEC3* result, const VEC3* v) {
    PSVECNormalize(*v, *result);
    return result;
}

inline float VEC3Len(const VEC3* v) {
    return PSVECMag(*v);
}

inline float VEC3DistSq(const VEC3* a, const VEC3* b) {
    return PSVECSquareDistance(*a, *b);
}

inline float VEC3Dot(register const VEC3* a, register const VEC3* b) {
    register float result;
    register float yz;
    register float sum;
    register float bx;
    register float ax;
    // clang-format off
    asm {
        psq_l yz, VEC3.y(a), 0, 0
        psq_l sum, VEC3.y(b), 0, 0
        ps_mul yz, yz, sum
        psq_l ax, VEC3.x(a), 1, 0
        psq_l bx, VEC3.x(b), 1, 0
        ps_madd sum, ax, bx, yz
        ps_sum0 result, sum, yz, yz
    }
    // clang-format on
    return result;
}

inline MTX34* MTX34Mult(MTX34* result, const MTX34* a, const MTX34* b) {
    PSMTXConcat(*a, *b, *result);
    return result;
}

inline MTX34* MTX34MultArray(MTX34* results, const MTX34* a, const MTX34* matrices, u32 count) {
    PSMTXConcatArray(*a, reinterpret_cast<const Mtx*>(matrices), reinterpret_cast<Mtx*>(results), count);
    return results;
}
inline VEC3* VEC3Cross(VEC3* result, const VEC3* a, const VEC3* b) {
    PSVECCrossProduct(*a, *b, *result);
    return result;
}

inline VEC3* VEC3Transform(VEC3* result, const MTX34* matrix, const VEC3* v) {
    PSMTXMultVec(*matrix, *v, *result);
    return result;
}

inline VEC3* VEC3TransformCoord(VEC3* result, const MTX34* matrix, const VEC3* v) {
    PSMTXMultVec(*matrix, *v, *result);
    return result;
}

VEC3* VEC3TransformCoord(VEC3* result, const MTX44* matrix, const VEC3* v); // With the division by w

// Returns 0 when the matrix has no inverse
inline u32 MTX34Inv(MTX34* result, const MTX34* matrix) {
    return PSMTXInverse(*matrix, *result);
}

VEC3* VEC3TransformNormal(VEC3* result, const MTX34* matrix, const VEC3* v); // Without the translation

MTX33* MTX33Identity(MTX33* result);
MTX33* MTX34ToMTX33(MTX33* result, const MTX34* matrix);
MTX34* MTX34Zero(MTX34* result);

struct QUAT {
    float x;
    float y;
    float z;
    float w;

    QUAT() {}
    QUAT(float fx, float fy, float fz, float fw) {
        x = fx;
        y = fy;
        z = fz;
        w = fw;
    }

    operator Quaternion*() { return reinterpret_cast<Quaternion*>(this); }
    operator const Quaternion*() const { return reinterpret_cast<const Quaternion*>(this); }
};

// The scale goes after `matrix`
inline MTX34* MTX34Scale(MTX34* result, const VEC3* scale, const MTX34* matrix) {
    PSMTXScaleApply(*matrix, *result, scale->x, scale->y, scale->z);
    return result;
}

inline QUAT* MTX34ToQUAT(QUAT* result, const MTX34* matrix) {
    C_QUATMtx(*result, *matrix);
    return result;
}

inline MTX34* QUATToMTX34(MTX34* result, const QUAT* rotation) {
    PSMTXQuat(*result, *rotation);
    return result;
}

// The rotation between two ones
inline QUAT* C_QUATSlerp(QUAT* result, const QUAT* a, const QUAT* b, float t) {
    ::C_QUATSlerp(*a, *b, *result, t);
    return result;
}
MTX34* MTX34Scale(MTX34* result, const MTX34* matrix, const VEC3* scale);
MTX34* MTX34Trans(MTX34* result, const MTX34* matrix, const VEC3* translation);
MTX34* MTX34RotAxisFIdx(MTX34* result, const VEC3* axis, float angle);
MTX44* MTX44Identity(MTX44* result);
MTX44* MTX44Copy(MTX44* result, const MTX44* matrix);

// A value, and how much it grows until the next one
struct SinCosSample {
    float sin;
    float cos;
    float sinDelta;
    float cosDelta;
};

namespace detail {

extern const SinCosSample gSinCosTable[];

} // namespace detail

// Turns around X, then Y, then Z
MTX34* MTX34RotXYZFIdx(MTX34* result, float x, float y, float z);

inline MTX34* MTX34RotXYZDeg(MTX34* result, float x, float y, float z) {
    return MTX34RotXYZFIdx(result, x * (256.0f / 360.0f), y * (256.0f / 360.0f), z * (256.0f / 360.0f));
}

inline MTX34* MTX34RotXYZRad(MTX34* result, float x, float y, float z) {
    return MTX34RotXYZFIdx(result, x * (128.0f / 3.1415927f), y * (128.0f / 3.1415927f), z * (128.0f / 3.1415927f));
}

inline MTX34* MTX34RotAxisRad(MTX34* result, const VEC3* axis, float radians) {
    return MTX34RotAxisFIdx(result, axis, radians * (128.0f / 3.1415927f));
}

inline float VEC2Len(const VEC2* v) {
    return FSqrt(v->x * v->x + v->y * v->y);
}

// A box with its sides along the axes
struct AABB {
    void Set(const VEC3* points, unsigned int count);
    void Set(const AABB* box, const MTX34* matrix);

    VEC3 min;
    VEC3 max;
};

struct LINE3 {
    LINE3() {}
    LINE3(const VEC3& point, const VEC3& direction) : point(point), direction(direction) {}

    VEC3 point;
    VEC3 direction;
};

// Only the points after the first one
struct RAY3 {
    RAY3() {}
    RAY3(const VEC3& point, const VEC3& direction, bool isNormalized) : point(point), direction(direction) {
        if (!isNormalized) {
            Normalize();
        }
    }

    void Normalize() { VEC3Normalize(&direction, &direction); }

    VEC3 point;
    VEC3 direction;
};

// The points where the dot product with the normal is -distance
struct PLANE {
    PLANE() {}
    PLANE(float x, float y, float z, float distance, bool isNormalized) : normal(x, y, z), distance(distance) {
        if (!isNormalized) {
            Normalize();
        }
    }

    void Normalize() {
        float scale = FrSqrt(VEC3LenSq(&normal));
        VEC3Scale(&normal, &normal, scale);
        distance *= scale;
    }

    float Test(const VEC3& point) const { return distance + VEC3Dot(&normal, &point); }
    void Set(const VEC3* p0, const VEC3* p1, const VEC3* p2);

    VEC3 normal;
    float distance;
};

enum IntersectionResult {
    INTERSECTION_NONE,
    INTERSECTION_1,
    INTERSECTION_LINE3_ON_PLANE,

    // Of volumes
    INTERSECTION_OUTSIDE = 0,
    INTERSECTION_INSIDE,
    INTERSECTION_INTERSECT,
};

// `t` receives the position along the line, and can be NULL
IntersectionResult IntersectionLine3Plane(const LINE3* line, const PLANE* plane, float* t, VEC3* point);
IntersectionResult IntersectionRay3Plane(const RAY3* ray, const PLANE* plane, float* t, VEC3* point);
bool IntersectionAABB(const AABB* a, const AABB* b);

struct SPHERE {
    SPHERE() {}

    void Set(const VEC3* points, unsigned int count);

    VEC3 center;
    float radius;
};

// What a camera sees
class FRUSTUM {
public:
    void Set(float fovY, float aspect, float near, float far, const MTX34& camera);
    void Set(float top, float bottom, float left, float right, float near, float far, const MTX34& camera);
    IntersectionResult IntersectAABB_Ex(const AABB* box) const;

private:
    enum Point {
        NEAR_LEFT_TOP,
        NEAR_RIGHT_TOP,
        NEAR_RIGHT_BOTTOM,
        NEAR_LEFT_BOTTOM,
        FAR_LEFT_TOP,
        FAR_RIGHT_TOP,
        FAR_RIGHT_BOTTOM,
        FAR_LEFT_BOTTOM,
        POINT_COUNT,
    };

    enum Plane {
        PLANE_LEFT,
        PLANE_RIGHT,
        PLANE_NEAR,
        PLANE_FAR,
        PLANE_TOP,
        PLANE_BOTTOM,
        PLANE_COUNT,
    };

    MTX34 camera_;
    PLANE left_; // These 4 are in the coordinates of the camera
    PLANE right_;
    PLANE top_;
    PLANE bottom_;
    float nearZ_;
    float farZ_;
    AABB box_;
    PLANE planes_[PLANE_COUNT];
};

} // namespace math
} // namespace nw4r

#endif
