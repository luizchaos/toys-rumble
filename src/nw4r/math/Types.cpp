#include "nw4r/math.h"

namespace nw4r {
namespace math {

MTX33* MTX33Identity(register MTX33* result) {
    register float zero = 0.0f;
    register float one = 1.0f;
    register float oneZero;
    // clang-format off
    asm {
        ps_merge00 oneZero, one, zero
        psq_st zero, 0x08(result), 0, 0
        psq_st zero, 0x18(result), 0, 0
        psq_st oneZero, 0x00(result), 0, 0
        psq_st oneZero, 0x10(result), 0, 0
        stfs one, 0x20(result)
    }
    // clang-format on
    return result;
}

// clang-format off
asm MTX33* MTX34ToMTX33(register MTX33* result, register const MTX34* matrix) {
    nofralloc
    psq_l f0, 0x0(matrix), 0, 0
    psq_l f1, 0x8(matrix), 0, 0
    psq_l f2, 0x10(matrix), 0, 0
    psq_l f3, 0x18(matrix), 0, 0
    psq_l f4, 0x20(matrix), 0, 0
    psq_l f5, 0x28(matrix), 0, 0
    psq_st f0, 0x0(result), 0, 0
    psq_st f1, 0x8(result), 1, 0
    psq_st f2, 0xc(result), 0, 0
    psq_st f3, 0x14(result), 1, 0
    psq_st f4, 0x18(result), 0, 0
    psq_st f5, 0x20(result), 1, 0
    blr
}
// clang-format on

MTX34* MTX34Zero(register MTX34* result) {
    register float zero = 0.0f;
    // clang-format off
    asm {
        psq_st zero, 0x00(result), 0, 0
        psq_st zero, 0x08(result), 0, 0
        psq_st zero, 0x10(result), 0, 0
        psq_st zero, 0x18(result), 0, 0
        psq_st zero, 0x20(result), 0, 0
        psq_st zero, 0x28(result), 0, 0
    }
    // clang-format on
    return result;
}

// Scales first, and then uses `matrix`
// clang-format off
asm MTX34* MTX34Scale(register MTX34* result, register const MTX34* matrix, register const VEC3* scale) {
    nofralloc
    psq_l f0, 0x0(scale), 0, 0
    psq_l f2, 0x0(matrix), 0, 0
    psq_l f4, 0x10(matrix), 0, 0
    psq_l f5, 0x20(matrix), 0, 0
    ps_mul f2, f2, f0
    ps_mul f4, f4, f0
    psq_l f1, 0x8(scale), 1, 0
    ps_mul f5, f5, f0
    psq_l f3, 0x8(matrix), 0, 0
    psq_l f0, 0x18(matrix), 0, 0
    psq_l f6, 0x28(matrix), 0, 0
    ps_mul f3, f3, f1
    psq_st f2, 0x0(result), 0, 0
    ps_mul f0, f0, f1
    ps_mul f6, f6, f1
    psq_st f3, 0x8(result), 0, 0
    psq_st f4, 0x10(result), 0, 0
    psq_st f0, 0x18(result), 0, 0
    psq_st f5, 0x20(result), 0, 0
    psq_st f6, 0x28(result), 0, 0
    blr
}
// clang-format on

// Moves first, and then uses `matrix`
// clang-format off
asm MTX34* MTX34Trans(register MTX34* result, register const MTX34* matrix, register const VEC3* translation) {
    nofralloc
    psq_l f2, 0x0(matrix), 0, 0
    psq_l f0, 0x0(translation), 0, 0
    psq_l f3, 0x8(matrix), 0, 0
    psq_l f4, 0x10(matrix), 0, 0
    ps_mul f8, f2, f0
    psq_l f1, 0x8(translation), 1, 0
    psq_l f5, 0x18(matrix), 0, 0
    ps_madd f9, f3, f1, f8
    psq_l f6, 0x20(matrix), 0, 0
    ps_mul f8, f4, f0
    psq_l f7, 0x28(matrix), 0, 0
    psq_st f3, 0x8(result), 0, 0
    ps_sum0 f10, f9, f10, f9
    ps_madd f9, f5, f1, f8
    psq_st f5, 0x18(result), 0, 0
    ps_mul f8, f6, f0
    psq_st f10, 0xc(result), 1, 0
    ps_sum0 f10, f9, f10, f9
    ps_madd f9, f7, f1, f8
    psq_st f7, 0x28(result), 0, 0
    psq_st f10, 0x1c(result), 1, 0
    ps_sum0 f10, f9, f10, f9
    psq_st f2, 0x0(result), 0, 0
    psq_st f4, 0x10(result), 0, 0
    psq_st f6, 0x20(result), 0, 0
    psq_st f10, 0x2c(result), 1, 0
    blr
}
// clang-format on

MTX34* MTX34RotAxisFIdx(MTX34* result, const VEC3* axis, float angle) {
    PSMTXRotAxisRad(*result, *axis, angle * (3.1415927f / 128.0f));
    return result;
}

using detail::gSinCosTable;

static const float sTurn[2] = {65536.0f, 65536.0f};

// The sines and cosines of the three angles together: first each one is reduced to a turn, then read from the table,
// then negated when its angle is negative
// clang-format off
asm MTX34* MTX34RotXYZFIdx(register MTX34* result, register float x, register float y, register float z) {
    nofralloc
    ps_merge00 f6, f1, f2
    la r0, sTurn(r2)
    psq_lx f0, r0, r0, 0, 0
    lis r4, gSinCosTable@ha
    stwu r1, -0x10(r1)
    addi r4, r4, gSinCosTable@l
    ps_merge00 f0, f0, f0
    addi r7, r1, 0x8
    ps_abs f4, f6
    ps_neg f1, f0
    ps_cmpu0 cr0, f4, f0
    ps_sub f2, f0, f0
    ble _step2
    nop
_step1:
    ps_sum0 f4, f4, f4, f1
    ps_cmpu0 cr0, f4, f0
    bgt _step1
_step2:
    ps_cmpu1 cr0, f4, f0
    ble _step4
    ps_merge10 f4, f4, f4
_step3:
    ps_sum0 f4, f4, f4, f1
    ps_cmpu0 cr0, f4, f0
    bgt _step3
    ps_merge10 f4, f4, f4
_step4:
    psq_st f4, 0x0(r7), 0, 3
    psq_l f7, 0x0(r7), 0, 3
    fabs f5, f3
    lwz r0, 0x8(r1)
    fcmpu cr0, f5, f0
    ble _step6
_step5:
    fsubs f5, f5, f0
    fcmpu cr0, f5, f0
    bgt _step5
_step6:
    psq_st f5, 0x0(r7), 1, 3
    rlwinm r5, r0, 20, 20, 27
    add r5, r4, r5
    ps_sub f7, f4, f7
    psq_l f4, 0x0(r5), 0, 0
    clrlslwi r6, r0, 24, 4
    psq_l f8, 0x8(r5), 0, 0
    ps_cmpu0 cr0, f6, f2
    add r6, r4, r6
    ps_madds0 f0, f8, f7, f4
    psq_l f4, 0x0(r6), 0, 0
    psq_l f8, 0x8(r6), 0, 0
    lhz r0, 0x8(r1)
    bge _step7
    ps_neg f9, f0
    ps_merge01 f0, f9, f0
_step7:
    ps_madds1 f1, f8, f7, f4
    psq_l f7, 0x0(r7), 1, 3
    clrlslwi r0, r0, 24, 4
    ps_cmpu1 cr0, f6, f2
    add r5, r4, r0
    fsubs f7, f5, f7
    psq_l f4, 0x0(r5), 0, 0
    psq_l f8, 0x8(r5), 0, 0
    bge _step8
    ps_neg f9, f1
    ps_merge01 f1, f9, f1
_step8:
    fcmpu cr0, f3, f2
    ps_madds0 f2, f8, f7, f4
    bge _step9
    ps_neg f9, f2
    ps_merge01 f2, f9, f2
_step9:
    ps_neg f3, f0
    ps_muls1 f5, f2, f1
    ps_sub f7, f0, f0
    ps_merge10 f3, f3, f0
    ps_merge10 f6, f5, f5
    psq_st f7, 0x2c(result), 1, 0
    ps_muls0 f4, f0, f2
    psq_st f6, 0x0(result), 1, 0
    ps_muls1 f6, f0, f2
    ps_muls0 f8, f3, f2
    ps_muls1 f2, f3, f2
    ps_madds0 f6, f6, f1, f8
    ps_neg f2, f2
    psq_st f6, 0x4(result), 0, 0
    ps_merge00 f6, f7, f5
    psq_st f6, 0xc(result), 0, 0
    ps_madds0 f6, f4, f1, f2
    psq_st f6, 0x14(result), 0, 0
    ps_neg f6, f1
    ps_merge00 f6, f7, f6
    psq_st f6, 0x1c(result), 0, 0
    ps_muls1 f6, f0, f1
    psq_st f6, 0x24(result), 0, 0
    addi r1, r1, 0x10
    blr
}
// clang-format on

VEC3* VEC3TransformNormal(VEC3* result, const MTX34* matrix, const VEC3* v) {
    VEC3 transformed;
    transformed.x = matrix->m[0][0] * v->x + matrix->m[0][1] * v->y + matrix->m[0][2] * v->z;
    transformed.y = matrix->m[1][0] * v->x + matrix->m[1][1] * v->y + matrix->m[1][2] * v->z;
    transformed.z = matrix->m[2][0] * v->x + matrix->m[2][1] * v->y + matrix->m[2][2] * v->z;
    result->x = transformed.x;
    result->y = transformed.y;
    result->z = transformed.z;
    return result;
}

MTX44* MTX44Identity(register MTX44* result) {
    register float zero = 0.0f;
    register float one = 1.0f;
    register float zeroOne;
    register float oneZero;
    // clang-format off
    asm {
        ps_merge01 zeroOne, zero, one
        ps_merge10 oneZero, one, zero
        psq_st zero, 0x08(result), 0, 0
        psq_st zero, 0x18(result), 0, 0
        psq_st zero, 0x20(result), 0, 0
        psq_st zeroOne, 0x10(result), 0, 0
        psq_st oneZero, 0x00(result), 0, 0
        psq_st oneZero, 0x28(result), 0, 0
        psq_st zero, 0x30(result), 0, 0
        psq_st zeroOne, 0x38(result), 0, 0
    }
    // clang-format on
    return result;
}

// clang-format off
asm MTX44* MTX44Copy(register MTX44* result, register const MTX44* matrix) {
    nofralloc
    psq_l f0, 0x0(matrix), 0, 0
    psq_l f1, 0x8(matrix), 0, 0
    psq_l f2, 0x10(matrix), 0, 0
    psq_l f3, 0x18(matrix), 0, 0
    psq_l f4, 0x20(matrix), 0, 0
    psq_l f5, 0x28(matrix), 0, 0
    psq_l f6, 0x30(matrix), 0, 0
    psq_l f7, 0x38(matrix), 0, 0
    psq_st f0, 0x0(result), 0, 0
    psq_st f1, 0x8(result), 0, 0
    psq_st f2, 0x10(result), 0, 0
    psq_st f3, 0x18(result), 0, 0
    psq_st f4, 0x20(result), 0, 0
    psq_st f5, 0x28(result), 0, 0
    psq_st f6, 0x30(result), 0, 0
    psq_st f7, 0x38(result), 0, 0
    blr
}
// clang-format on

VEC3* VEC3TransformCoord(VEC3* result, const MTX44* matrix, const VEC3* v) {
    VEC3 transformed;
    transformed.x = matrix->m[0][0] * v->x + matrix->m[0][1] * v->y + matrix->m[0][2] * v->z + matrix->m[0][3];
    transformed.y = matrix->m[1][0] * v->x + matrix->m[1][1] * v->y + matrix->m[1][2] * v->z + matrix->m[1][3];
    transformed.z = matrix->m[2][0] * v->x + matrix->m[2][1] * v->y + matrix->m[2][2] * v->z + matrix->m[2][3];
    float w = matrix->m[3][0] * v->x + matrix->m[3][1] * v->y + matrix->m[3][2] * v->z + matrix->m[3][3];
    w = 1.0f / w;
    result->x = w * transformed.x;
    result->y = w * transformed.y;
    result->z = w * transformed.z;
    return result;
}

} // namespace math
} // namespace nw4r
