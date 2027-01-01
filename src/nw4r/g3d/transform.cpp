#include "nw4r/g3d_draw.h"

// clang-format off

namespace nw4r {
namespace g3d {

namespace detail {

// A smaller determinant is for a matrix without inverse
const float EPSILON = 1e-36f;

asm bool CalcViewNrmMtx(register math::MTX33* result, register const math::MTX34* matrix) {
    nofralloc

    psq_l f0, 0x0(matrix), 1, 0
    psq_l f1, 0x4(matrix), 0, 0
    psq_l f2, 0x10(matrix), 1, 0
    ps_merge10 f6, f1, f0
    psq_l f3, 0x14(matrix), 0, 0
    psq_l f4, 0x20(matrix), 1, 0
    ps_merge10 f7, f3, f2
    psq_l f5, 0x24(matrix), 0, 0
    ps_mul f11, f3, f6
    ps_merge10 f8, f5, f4
    ps_mul f13, f5, f7
    ps_msub f11, f1, f7, f11
    ps_mul f12, f1, f8
    ps_msub f13, f3, f8, f13
    lis r12, EPSILON@ha
    ps_msub f12, f5, f6, f12
    ps_mul f7, f0, f13
    addi r12, r12, EPSILON@l
    ps_mul f10, f3, f4
    ps_madd f7, f2, f12, f7
    psq_l f6, 0x0(r12), 1, 0
    ps_mul f9, f0, f5
    ps_madd f7, f4, f11, f7
    ps_msub f10, f2, f5, f10
    ps_msub f9, f1, f4, f9
    ps_abs f8, f7
    ps_cmpo0 cr0, f8, f6
    bge label0
    psq_st f0, 0x0(result), 1, 0
    psq_st f2, 0xc(result), 1, 0
    psq_st f4, 0x18(result), 1, 0
    psq_st f1, 0x4(result), 0, 0
    psq_st f3, 0x10(result), 0, 0
    psq_st f5, 0x1c(result), 0, 0
    li r3, 0x0
    blr

label0:
    fres f5, f7
    ps_mul f8, f1, f2
    ps_sub f6, f6, f6
    ps_add f1, f5, f5
    ps_msub f8, f0, f3, f8
    ps_mul f2, f7, f5
    ps_nmsub f0, f5, f2, f1
    ps_muls0 f13, f13, f0
    ps_muls0 f12, f12, f0
    psq_st f13, 0x0(result), 0, 0
    ps_muls0 f11, f11, f0
    psq_st f12, 0xc(result), 0, 0
    ps_muls0 f10, f10, f0
    psq_st f11, 0x18(result), 0, 0
    ps_muls0 f9, f9, f0
    psq_st f10, 0x8(result), 1, 0
    ps_muls0 f8, f8, f0
    psq_st f9, 0x14(result), 1, 0
    psq_st f8, 0x20(result), 1, 0
    li r3, 0x1
    blr
}

asm bool CalcViewTexMtx(register math::MTX34* result, register const math::MTX34* matrix) {
    nofralloc

    psq_l f0, 0x0(matrix), 1, 0
    psq_l f1, 0x4(matrix), 0, 0
    psq_l f2, 0x10(matrix), 1, 0
    ps_merge10 f6, f1, f0
    psq_l f3, 0x14(matrix), 0, 0
    psq_l f4, 0x20(matrix), 1, 0
    ps_merge10 f7, f3, f2
    psq_l f5, 0x24(matrix), 0, 0
    ps_mul f11, f3, f6
    ps_merge10 f8, f5, f4
    ps_mul f13, f5, f7
    ps_msub f11, f1, f7, f11
    ps_mul f12, f1, f8
    ps_msub f13, f3, f8, f13
    lis r12, EPSILON@ha
    ps_msub f12, f5, f6, f12
    ps_mul f7, f0, f13
    addi r12, r12, EPSILON@l
    ps_mul f10, f3, f4
    ps_madd f7, f2, f12, f7
    psq_l f6, 0x0(r12), 1, 0
    ps_mul f9, f0, f5
    ps_madd f7, f4, f11, f7
    ps_msub f10, f2, f5, f10
    ps_msub f9, f1, f4, f9
    ps_abs f8, f7
    ps_cmpo0 cr0, f8, f6
    bge label1
    cmplw result, matrix
    beq label0
    psq_st f0, 0x0(result), 1, 0
    psq_st f2, 0x10(result), 1, 0
    psq_st f4, 0x20(result), 1, 0
    ps_sub f6, f6, f6
    psq_st f1, 0x4(result), 0, 0
    psq_st f3, 0x14(result), 0, 0
    psq_st f5, 0x24(result), 0, 0
    psq_st f6, 0xc(result), 1, 0
    psq_st f6, 0x1c(result), 1, 0
    psq_st f6, 0x2c(result), 1, 0

label0:
    li r3, 0x0
    blr

label1:
    fres f5, f7
    ps_mul f8, f1, f2
    ps_sub f6, f6, f6
    ps_add f1, f5, f5
    ps_msub f8, f0, f3, f8
    psq_st f6, 0xc(result), 1, 0
    ps_mul f2, f7, f5
    psq_st f6, 0x1c(result), 1, 0
    psq_st f6, 0x2c(result), 1, 0
    ps_nmsub f0, f5, f2, f1
    ps_muls0 f13, f13, f0
    ps_muls0 f12, f12, f0
    psq_st f13, 0x0(result), 0, 0
    ps_muls0 f11, f11, f0
    psq_st f12, 0x10(result), 0, 0
    ps_muls0 f10, f10, f0
    psq_st f11, 0x20(result), 0, 0
    ps_muls0 f9, f9, f0
    psq_st f10, 0x8(result), 1, 0
    ps_muls0 f8, f8, f0
    psq_st f9, 0x18(result), 1, 0
    psq_st f8, 0x28(result), 1, 0
    li r3, 0x1
    blr
}

asm bool CalcInvWorldMtx(register math::MTX34* result, register const math::MTX34* matrix) {
    nofralloc

    psq_l f0, 0x0(matrix), 1, 0
    psq_l f1, 0x4(matrix), 0, 0
    psq_l f2, 0x10(matrix), 1, 0
    ps_merge10 f6, f1, f0
    psq_l f3, 0x14(matrix), 0, 0
    psq_l f4, 0x20(matrix), 1, 0
    ps_merge10 f7, f3, f2
    psq_l f5, 0x24(matrix), 0, 0
    ps_mul f11, f3, f6
    ps_merge10 f8, f5, f4
    ps_mul f13, f5, f7
    ps_msub f11, f1, f7, f11
    ps_mul f12, f1, f8
    ps_msub f13, f3, f8, f13
    lis r12, EPSILON@ha
    ps_msub f12, f5, f6, f12
    ps_mul f7, f0, f13
    addi r12, r12, EPSILON@l
    ps_mul f10, f3, f4
    ps_madd f7, f2, f12, f7
    psq_l f6, 0x0(r12), 1, 0
    ps_mul f9, f0, f5
    ps_madd f7, f4, f11, f7
    ps_msub f10, f2, f5, f10
    ps_msub f9, f1, f4, f9
    ps_abs f8, f7
    ps_cmpo0 cr0, f8, f6
    bge label0
    li r3, 0x0
    blr

label0:
    fres f6, f7
    ps_mul f8, f1, f2
    ps_add f5, f6, f6
    ps_mul f4, f7, f6
    ps_msub f8, f0, f3, f8
    ps_nmsub f0, f6, f4, f5
    lfs f1, 0xc(matrix)
    ps_muls0 f13, f13, f0
    lfs f2, 0x1c(matrix)
    ps_muls0 f12, f12, f0
    lfs f3, 0x2c(matrix)
    ps_muls0 f11, f11, f0
    ps_merge00 f5, f13, f12
    ps_merge11 f4, f13, f12
    ps_mul f6, f13, f1
    psq_st f5, 0x0(result), 0, 0
    psq_st f4, 0x10(result), 0, 0
    ps_muls0 f10, f10, f0
    ps_muls0 f9, f9, f0
    ps_madd f6, f12, f2, f6
    psq_st f10, 0x20(result), 1, 0
    ps_muls0 f8, f8, f0
    ps_nmadd f6, f11, f3, f6
    psq_st f9, 0x24(result), 1, 0
    ps_mul f7, f10, f1
    ps_merge00 f5, f11, f6
    psq_st f8, 0x28(result), 1, 0
    ps_madd f7, f9, f2, f7
    ps_merge11 f4, f11, f6
    psq_st f5, 0x8(result), 0, 0
    ps_nmadd f7, f8, f3, f7
    psq_st f4, 0x18(result), 0, 0
    psq_st f7, 0x2c(result), 1, 0
    li r3, 0x1
    blr
}

} // namespace detail

} // namespace g3d
} // namespace nw4r
