#include "nw4r/ef_base.h"

namespace nw4r {
namespace ef {

static inline float Atan2(float y, float x) {
    return atan2(y, x);
}

static float sNewton[2] = {3.0f, 0.5f}; // For a better square root
static const float sTurns[2] = {65536.0f, 65536.0f};
static const float sRadiansToIndex[1] = {40.7436638f};

u16 UtlistToArray(const ut::List* list, void** array, int capacity) {
    u16 count = 0;
    void* object = NULL;
    while ((object = ut::List_GetNext(list, object)) != NULL) {
        array[count++] = object;
        if (count >= capacity) {
            break;
        }
    }
    return count;
}

inline void MtxSetColVec(math::MTX34* matrix, int column, const math::VEC3* v) {
    matrix->m[0][column] = v->x;
    matrix->m[1][column] = v->y;
    matrix->m[2][column] = v->z;
}

inline math::VEC3* MtxColVec(const math::MTX34* matrix, int column, math::VEC3* result) {
    result->x = matrix->m[0][column];
    result->y = matrix->m[1][column];
    result->z = matrix->m[2][column];
    return result;
}

void GetDirMtxY(math::MTX34* result, const math::VEC3& direction) {
    float sinX, cosX;
    float sinZ, cosZ;
    sinX = direction.z;
    if (1.0f - math::FAbs(sinX) < EF_EPSILON) {
        cosX = 0.0f;
        sinZ = 0.0f;
        cosZ = 1.0f;
    } else {
        cosX = 1.0f - sinX * sinX;
        cosX = math::FSqrt(cosX);
        cosZ = direction.y / cosX;
        sinZ = direction.x / -cosX;
    }

    result->m[0][0] = cosZ;
    result->m[0][1] = direction.x;
    result->m[0][2] = sinX * sinZ;
    result->m[0][3] = 0.0f;
    result->m[1][0] = sinZ;
    result->m[1][1] = direction.y;
    result->m[1][2] = -cosZ * sinX;
    result->m[1][3] = 0.0f;
    result->m[2][0] = 0.0f;
    result->m[2][1] = direction.z;
    result->m[2][2] = cosX;
    result->m[2][3] = 0.0f;
}

void MtxGetRotationMtx(const math::MTX34& matrix, math::MTX34* result) {
    math::VEC3 x, y, z;
    MtxColVec(&matrix, 0, &x);
    if (!Normalize(&x, &x)) {
        x.x = 1.0f;
    }
    MtxColVec(&matrix, 1, &y);
    if (!Normalize(&y, &y)) {
        y.y = 1.0f;
    }
    math::VEC3Cross(&z, &x, &y);
    math::VEC3Cross(&y, &z, &x);

    MtxSetColVec(result, 0, &x);
    MtxSetColVec(result, 1, &y);
    MtxSetColVec(result, 2, &z);
    result->m[0][3] = 0.0f;
    result->m[1][3] = 0.0f;
    result->m[2][3] = 0.0f;
}

void MtxGetRotation(const math::MTX34& matrix, math::VEC3* rotation) {
    float cosY;
    float scaleX, scaleY, scaleZ;
    float sinY;

    if (!((scaleX = MTXColLen(&matrix, 0)) < EF_FLOAT_MIN) && !((scaleY = MTXColLen(&matrix, 1)) < EF_FLOAT_MIN) &&
        !((scaleZ = MTXColLen(&matrix, 2)) < EF_FLOAT_MIN)) {
        sinY = -matrix.m[2][0] / scaleX;
        if (sinY > 1.0f) {
            sinY = 1.0f;
        }
        if (sinY < -1.0f) {
            sinY = -1.0f;
        }
        rotation->y = static_cast<float>(asin(sinY));
        cosY = math::CosFIdx(sRadiansToIndex[0] * rotation->y);
        if (cosY >= EF_FLOAT_MIN) {
            rotation->x = Atan2(matrix.m[2][1] / scaleY, matrix.m[2][2] / scaleZ);
            rotation->z = Atan2(matrix.m[1][0], matrix.m[0][0]);
        } else {
            rotation->x = Atan2(matrix.m[0][1], matrix.m[1][1]);
            rotation->z = 0.0f;
        }
    } else {
        rotation->x = 0.0f;
        rotation->y = 0.0f;
        rotation->z = 0.0f;
    }
}

void MtxGetTranslate(const math::MTX34& matrix, math::VEC3* translation) {
    translation->x = matrix.m[0][3];
    translation->y = matrix.m[1][3];
    translation->z = matrix.m[2][3];
}

// Takes from each axis the part that is in the previous ones, so that the shear does not count
void MtxGetScale(const math::MTX34& matrix, math::VEC3* scale) {
    float shear[3];
    math::VEC3 x, y, z, part;
    float length;

    MtxColVec(&matrix, 0, &x);
    length = math::VEC3LenSq(&x);
    if (length > EF_EPSILON) {
        length = math::FrSqrt(length);
        scale->x = math::FInv(length);
        math::VEC3Scale(&x, &x, length);

        MtxColVec(&matrix, 1, &y);
        shear[0] = math::VEC3Dot(&x, &y);
        math::VEC3Scale(&part, &x, shear[0]);
        math::VEC3Sub(&y, &y, &part);
        length = math::VEC3LenSq(&y);
        if (length > EF_EPSILON) {
            length = math::FrSqrt(length);
            scale->y = math::FInv(length);
            shear[0] *= length;
            math::VEC3Scale(&y, &y, length);

            MtxColVec(&matrix, 2, &z);
            shear[2] = math::VEC3Dot(&y, &z);
            math::VEC3Scale(&part, &y, shear[2]);
            math::VEC3Sub(&z, &z, &part);
            shear[1] = math::VEC3Dot(&x, &z);
            math::VEC3Scale(&part, &x, shear[1]);
            math::VEC3Sub(&z, &z, &part);
            length = math::VEC3LenSq(&z);
            if (length > EF_EPSILON) {
                scale->z = math::FSqrt(length);
                math::VEC3Cross(&part, &y, &z);
                if (math::VEC3Dot(&x, &part) < 0.0f) {
                    scale->x *= -1.0;
                    scale->y *= -1.0;
                    scale->z *= -1.0;
                }
            } else {
                scale->z = 0.0f;
            }
        } else {
            scale->y = 0.0f;

            MtxColVec(&matrix, 2, &z);
            shear[1] = math::VEC3Dot(&x, &z);
            math::VEC3Scale(&part, &x, shear[1]);
            math::VEC3Sub(&z, &z, &part);
            length = math::VEC3LenSq(&z);
            if (length > EF_EPSILON) {
                scale->z = math::FSqrt(length);
            } else {
                scale->z = 0.0f;
            }
        }
    } else {
        scale->x = 0.0f;

        MtxColVec(&matrix, 1, &y);
        length = math::VEC3LenSq(&y);
        if (length > EF_EPSILON) {
            length = math::FrSqrt(length);
            scale->y = math::FInv(length);
            math::VEC3Scale(&y, &y, length);

            MtxColVec(&matrix, 2, &z);
            shear[2] = math::VEC3Dot(&y, &z);
            math::VEC3Scale(&part, &y, shear[2]);
            math::VEC3Sub(&z, &z, &part);
            scale->z = math::VEC3Len(&z);
        } else {
            scale->y = 0.0f;

            MtxColVec(&matrix, 2, &z);
            scale->z = math::VEC3Len(&z);
        }
    }
}

static const float sHalf[1] = {0.5f};
static const float sThree[1] = {3.0f};
static const float sTurn[1] = {65536.0f};
static const float sMinScale[1] = {0.00001f};
extern const float sMinScaleOther[1];

using math::detail::gSinCosTable;

// clang-format off
asm bool Normalize(register math::VEC3* result, register const math::VEC3* v) {
    nofralloc
    psq_l f3, 0x0(r4), 0, 0
    lfs f0, sHalf(r2)
    ps_mul f6, f3, f3
    psq_l f4, 0x8(r4), 1, 0
    fsubs f2, f0, f0
    lfs f1, sThree(r2)
    ps_madd f5, f4, f4, f6
    ps_sum0 f5, f5, f4, f6
    fcmpu cr0, f5, f2
    beq _step1
    frsqrte f2, f5
    fmuls f6, f2, f2
    fmuls f0, f2, f0
    fnmsubs f6, f6, f5, f1
    fmuls f2, f6, f0
    ps_muls0 f3, f3, f2
    ps_muls0 f4, f4, f2
    psq_st f3, 0x0(r3), 0, 0
    psq_st f4, 0x8(r3), 1, 0
    li r3, 0x1
    blr
_step1:
    psq_st f3, 0x0(r3), 0, 0
    psq_st f4, 0x8(r3), 1, 0
    li r3, 0x0
    blr
}
// clang-format on

// These 4 reduce the angles to one turn, and read the sines and cosines from the table
// clang-format off
asm void _PSSinCosRad(register float* sinCos, register float angle) {
    nofralloc
    lfs f0, sRadiansToIndex(r2)
    lis r4, gSinCosTable@ha
    lfs f2, sTurn(r2)
    addi r4, r4, gSinCosTable@l
    fmuls f0, f1, f0
    fabs f1, f0
    psq_st f1, 0x0(r3), 1, 3
    fcmpu cr0, f1, f2
    ble _step2
    nop
_step1:
    fsubs f1, f1, f2
    fcmpu cr0, f1, f2
    bge _step1
    psq_st f1, 0x0(r3), 1, 3
_step2:
    lhz r0, 0x0(r3)
    fsubs f4, f2, f2
    clrlslwi r0, r0, 24, 4
    add r4, r4, r0
    psq_l f2, 0x0(r3), 1, 3
    fcmpu cr0, f0, f4
    psq_l f3, 0x0(r4), 0, 0
    fsubs f2, f1, f2
    psq_l f0, 0x8(r4), 0, 0
    ps_madds0 f1, f0, f2, f3
    bge _step3
    ps_neg f0, f1
    ps_merge01 f1, f0, f1
_step3:
    psq_st f1, 0x0(r3), 0, 0
    blr
}
// clang-format on

// clang-format off
asm void PSSinCosRad(register float* sin, register float* cos, register float angle) {
    nofralloc
    lfs f0, sRadiansToIndex(r2)
    lis r5, gSinCosTable@ha
    lfs f2, sTurn(r2)
    addi r5, r5, gSinCosTable@l
    fmuls f0, f1, f0
    fabs f1, f0
    psq_st f1, 0x0(r3), 1, 3
    fcmpu cr0, f1, f2
    ble _step2
    nop
_step1:
    fsubs f1, f1, f2
    fcmpu cr0, f1, f2
    bge _step1
    psq_st f1, 0x0(r3), 1, 3
_step2:
    lhz r0, 0x0(r3)
    fsubs f4, f2, f2
    clrlslwi r0, r0, 24, 4
    add r5, r5, r0
    psq_l f2, 0x0(r3), 1, 3
    fcmpu cr0, f0, f4
    psq_l f3, 0x0(r5), 0, 0
    fsubs f2, f1, f2
    psq_l f0, 0x8(r5), 0, 0
    ps_madds0 f0, f0, f2, f3
    ps_merge10 f2, f0, f0
    psq_st f2, 0x0(r4), 1, 0
    bge _step3
    ps_neg f0, f0
_step3:
    psq_st f0, 0x0(r3), 1, 0
    blr
}
// clang-format on

// clang-format off
asm math::VEC3& Rotation2VecY(register const math::VEC3& rotation, register math::VEC3* result) {
    nofralloc
    lfs f0, 0x0(r3)
    la r0, sTurns(r2)
    lfs f1, 0x4(r3)
    lis r5, gSinCosTable@ha
    psq_lx f2, r0, r0, 0, 0
    addi r5, r5, gSinCosTable@l
    ps_merge00 f6, f0, f1
    lfs f3, sRadiansToIndex(r2)
    ps_merge00 f2, f2, f2
    stwu r1, -0x10(r1)
    lfs f0, 0x8(r3)
    ps_muls0 f6, f6, f3
    ps_neg f1, f2
    addi r7, r1, 0x8
    ps_sub f4, f2, f2
    ps_abs f5, f6
    ps_cmpu0 cr0, f5, f2
    ble _step2
_step1:
    ps_sum0 f5, f5, f5, f1
    ps_cmpu0 cr0, f5, f2
    bge _step1
_step2:
    ps_cmpu1 cr0, f5, f2
    ble _step4
    ps_merge10 f5, f5, f5
_step3:
    ps_sum0 f5, f5, f5, f1
    ps_cmpu0 cr0, f5, f2
    bge _step3
    ps_merge10 f5, f5, f5
_step4:
    psq_st f5, 0x0(r7), 0, 3
    fmuls f7, f0, f3
    psq_l f8, 0x0(r7), 0, 3
    fabs f3, f7
    lwz r0, 0x8(r1)
    fcmpu cr0, f3, f2
    ble _step6
    nop
_step5:
    fsubs f3, f3, f2
    fcmpu cr0, f3, f2
    bge _step5
_step6:
    psq_st f3, 0x0(r7), 1, 3
    rlwinm r3, r0, 20, 20, 27
    add r3, r5, r3
    ps_sub f8, f5, f8
    psq_l f2, 0x0(r3), 0, 0
    clrlslwi r6, r0, 24, 4
    psq_l f5, 0x8(r3), 0, 0
    ps_cmpu0 cr0, f6, f4
    add r6, r5, r6
    ps_madds0 f0, f5, f8, f2
    psq_l f2, 0x0(r6), 0, 0
    psq_l f5, 0x8(r6), 0, 0
    lhz r0, 0x8(r1)
    bge _step7
    ps_neg f9, f0
    ps_merge01 f0, f9, f0
_step7:
    ps_madds1 f1, f5, f8, f2
    psq_l f8, 0x0(r7), 1, 3
    clrlslwi r0, r0, 24, 4
    ps_cmpu1 cr0, f6, f4
    add r3, r5, r0
    fsubs f8, f3, f8
    psq_l f2, 0x0(r3), 0, 0
    psq_l f5, 0x8(r3), 0, 0
    bge _step8
    ps_neg f9, f1
    ps_merge01 f1, f9, f1
_step8:
    fcmpu cr0, f7, f4
    ps_madds0 f2, f5, f8, f2
    bge _step9
    ps_neg f9, f2
    ps_merge01 f2, f9, f2
_step9:
    ps_muls1 f3, f2, f0
    mr r3, r4
    ps_muls0 f1, f1, f0
    ps_merge10 f2, f2, f2
    ps_neg f0, f3
    ps_merge01 f3, f0, f3
    ps_madds0 f2, f2, f1, f3
    ps_merge10 f1, f1, f1
    psq_st f2, 0x0(r4), 0, 0
    psq_st f1, 0x8(r4), 1, 0
    addi r1, r1, 0x10
    blr
}
// clang-format on

// clang-format off
asm void PSMTX34RotXYZRad(register math::MTX34* result, register float x, register float y, register float z) {
    nofralloc
    ps_merge00 f6, f1, f2
    lfs f2, sRadiansToIndex(r2)
    la r0, sTurns(r2)
    stwu r1, -0x10(r1)
    psq_lx f0, r0, r0, 0, 0
    lis r4, gSinCosTable@ha
    ps_muls0 f6, f6, f2
    addi r4, r4, gSinCosTable@l
    ps_merge00 f0, f0, f0
    addi r7, r1, 0x8
    ps_abs f5, f6
    ps_neg f1, f0
    ps_sub f4, f0, f0
    ps_cmpu0 cr0, f5, f0
    ble _step2
    nop
_step1:
    ps_sum0 f5, f5, f5, f1
    ps_cmpu0 cr0, f5, f0
    bge _step1
_step2:
    ps_cmpu1 cr0, f5, f0
    ble _step4
    ps_merge10 f5, f5, f5
_step3:
    ps_sum0 f5, f5, f5, f1
    ps_cmpu0 cr0, f5, f0
    bge _step3
    ps_merge10 f5, f5, f5
_step4:
    psq_st f5, 0x0(r7), 0, 3
    fmuls f3, f3, f2
    psq_l f7, 0x0(r7), 0, 3
    fabs f2, f3
    lwz r0, 0x8(r1)
    fcmpu cr0, f2, f0
    ble _step6
    nop
_step5:
    fsubs f2, f2, f0
    fcmpu cr0, f2, f0
    bge _step5
_step6:
    psq_st f2, 0x0(r7), 1, 3
    rlwinm r5, r0, 20, 20, 27
    add r5, r4, r5
    ps_sub f7, f5, f7
    psq_l f5, 0x0(r5), 0, 0
    clrlslwi r6, r0, 24, 4
    psq_l f8, 0x8(r5), 0, 0
    ps_cmpu0 cr0, f6, f4
    add r6, r4, r6
    ps_madds0 f0, f8, f7, f5
    psq_l f5, 0x0(r6), 0, 0
    psq_l f8, 0x8(r6), 0, 0
    lhz r0, 0x8(r1)
    bge _step7
    ps_neg f9, f0
    ps_merge01 f0, f9, f0
_step7:
    ps_madds1 f1, f8, f7, f5
    psq_l f7, 0x0(r7), 1, 3
    clrlslwi r0, r0, 24, 4
    ps_cmpu1 cr0, f6, f4
    add r5, r4, r0
    fsubs f7, f2, f7
    psq_l f5, 0x0(r5), 0, 0
    psq_l f8, 0x8(r5), 0, 0
    bge _step8
    ps_neg f9, f1
    ps_merge01 f1, f9, f1
_step8:
    fcmpu cr0, f3, f4
    ps_madds0 f2, f8, f7, f5
    bge _step9
    ps_neg f9, f2
    ps_merge01 f2, f9, f2
_step9:
    ps_neg f3, f0
    ps_muls1 f5, f2, f1
    ps_sub f7, f0, f0
    ps_merge10 f3, f3, f0
    ps_merge10 f6, f5, f5
    psq_st f7, 0x2c(r3), 1, 0
    ps_muls0 f4, f0, f2
    psq_st f6, 0x0(r3), 1, 0
    ps_muls1 f6, f0, f2
    ps_muls0 f8, f3, f2
    ps_muls1 f2, f3, f2
    ps_madds0 f6, f6, f1, f8
    ps_neg f2, f2
    psq_st f6, 0x4(r3), 0, 0
    ps_merge00 f6, f7, f5
    psq_st f6, 0xc(r3), 0, 0
    ps_madds0 f6, f4, f1, f2
    psq_st f6, 0x14(r3), 0, 0
    ps_neg f6, f1
    ps_merge00 f6, f7, f6
    psq_st f6, 0x1c(r3), 0, 0
    ps_muls1 f6, f0, f1
    psq_st f6, 0x24(r3), 0, 0
    addi r1, r1, 0x10
    blr
}
// clang-format on

// clang-format off
asm math::MTX34* MTX34ScaleNonZero(register math::MTX34* result, register const math::MTX34* matrix,
                                   register const math::VEC3* scale) {
    nofralloc
    psq_l f0, 0x0(r5), 0, 0
    lfs f8, sMinScale(r2)
    ps_sub f6, f0, f0
    psq_l f1, 0x8(r5), 1, 0
    psq_l f2, 0x0(r4), 0, 0
    psq_l f3, 0x8(r4), 0, 0
    ps_cmpu0 cr0, f0, f6
    bne _step1
    ps_merge01 f0, f8, f0
_step1:
    ps_cmpu1 cr0, f0, f6
    psq_l f4, 0x10(r4), 0, 0
    psq_l f5, 0x18(r4), 0, 0
    bne _step2
    ps_merge00 f0, f0, f8
_step2:
    ps_cmpu0 cr0, f1, f6
    psq_l f6, 0x20(r4), 0, 0
    psq_l f7, 0x28(r4), 0, 0
    bne _step3
    ps_merge01 f1, f8, f1
_step3:
    ps_mul f2, f2, f0
    ps_mul f4, f4, f0
    ps_mul f6, f6, f0
    psq_st f2, 0x0(r3), 0, 0
    ps_mul f3, f3, f1
    ps_mul f5, f5, f1
    psq_st f4, 0x10(r3), 0, 0
    ps_mul f7, f7, f1
    psq_st f3, 0x8(r3), 0, 0
    psq_st f6, 0x20(r3), 0, 0
    psq_st f5, 0x18(r3), 0, 0
    psq_st f7, 0x28(r3), 0, 0
    blr
}
// clang-format on

// clang-format off
asm math::MTX34* MTX34ScaleNonZero(register math::MTX34* result, register const math::VEC3* scale,
                                   register const math::MTX34* matrix) {
    nofralloc
    lis r6, sMinScaleOther@ha
    lfs f9, 0x0(r4)
    lfs f12, sMinScaleOther@l(r6)
    lfs f10, 0x4(r4)
    fsubs f13, f12, f12
    lfs f11, 0x8(r4)
    psq_l f4, 0x0(r5), 0, 0
    psq_l f5, 0x8(r5), 0, 0
    fcmpu cr0, f9, f13
    bne _step1
    fmr f9, f12
_step1:
    fcmpu cr0, f10, f13
    psq_l f6, 0x10(r5), 0, 0
    psq_l f7, 0x18(r5), 0, 0
    bne _step2
    fmr f10, f12
_step2:
    fcmpu cr0, f11, f13
    psq_l f8, 0x20(r5), 0, 0
    psq_l f2, 0x28(r5), 0, 0
    bne _step3
    fmr f11, f12
_step3:
    ps_muls0 f4, f4, f9
    ps_muls0 f5, f5, f9
    ps_muls0 f6, f6, f10
    psq_st f4, 0x0(r3), 0, 0
    ps_muls0 f7, f7, f10
    ps_muls0 f8, f8, f11
    psq_st f5, 0x8(r3), 0, 0
    ps_muls0 f2, f2, f11
    psq_st f6, 0x10(r3), 0, 0
    psq_st f7, 0x18(r3), 0, 0
    psq_st f8, 0x20(r3), 0, 0
    psq_st f2, 0x28(r3), 0, 0
    blr
}
// clang-format on

math::MTX34* MTX34ScaleInv(math::MTX34* result, const math::MTX34* matrix, const math::VEC3* scale) {
    math::VEC3 inverse;
    inverse.x = scale->x != 0.0f ? math::FInv(scale->x) : 100000.0f;
    inverse.y = scale->y != 0.0f ? math::FInv(scale->y) : 100000.0f;
    inverse.z = scale->z != 0.0f ? math::FInv(scale->z) : 100000.0f;
    return math::MTX34Scale(result, matrix, &inverse);
}

const float sMinScaleOther[1] = {0.00001f};

// clang-format off
asm float MTXColLen(register const math::MTX34* matrix, register int column) {
    nofralloc
    slwi r4, r4, 2
    add r4, r3, r4
    psq_l f0, 0x0(r4), 1, 0
    psq_l f1, 0x10(r4), 1, 0
    lfs f2, 0x20(r4)
    ps_merge00 f0, f0, f1
    ps_mul f0, f0, f0
    ps_madd f1, f2, f2, f0
    fsubs f2, f0, f0
    ps_sum0 f1, f1, f0, f0
    fcmpu cr0, f1, f2
    beqlr
    frsqrte f0, f1
    lis r6, sNewton@ha
    addi r6, r6, sNewton@l
    psq_l f3, 0x0(r6), 0, 0
    fmuls f2, f0, f0
    ps_muls1 f0, f0, f3
    fnmsubs f2, f2, f1, f3
    fmuls f0, f2, f0
    fmuls f1, f1, f0
    blr
}
// clang-format on

} // namespace ef
} // namespace nw4r
