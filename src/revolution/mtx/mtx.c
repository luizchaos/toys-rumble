#include "revolution/mtx.h"
#include <math.h>

// The implied last row of a 3x4 matrix, without its first two zeros
static f32 Unit01[] = {0.0f, 1.0f};

void PSMTXIdentity(register Mtx m) {
    register f32 zero;
    register f32 one;
    register f32 zeroOne;
    register f32 oneZero;

    one = 1.0f;
    zero = 0.0f;

    // clang-format off
    asm {
        psq_st zero, 0x08(m), 0, 0
        ps_merge01 zeroOne, zero, one
        psq_st zero, 0x18(m), 0, 0
        ps_merge10 oneZero, one, zero
        psq_st zero, 0x20(m), 0, 0
        psq_st zeroOne, 0x10(m), 0, 0
        psq_st oneZero, 0x00(m), 0, 0
        psq_st oneZero, 0x28(m), 0, 0
    }
    // clang-format on
}

asm void PSMTXCopy(const register Mtx src, register Mtx dst) {
    nofralloc
    psq_l fp0, 0x00(src), 0, 0
    psq_st fp0, 0x00(dst), 0, 0
    psq_l fp1, 0x08(src), 0, 0
    psq_st fp1, 0x08(dst), 0, 0
    psq_l fp2, 0x10(src), 0, 0
    psq_st fp2, 0x10(dst), 0, 0
    psq_l fp3, 0x18(src), 0, 0
    psq_st fp3, 0x18(dst), 0, 0
    psq_l fp4, 0x20(src), 0, 0
    psq_st fp4, 0x20(dst), 0, 0
    psq_l fp5, 0x28(src), 0, 0
    psq_st fp5, 0x28(dst), 0, 0
    blr
}

// fp0 to fp5 have the first matrix, fp6 to fp11 the second and fp31 the implied row. Everything is read before the
// first store, so dst can be one of the sources.
asm void PSMTXConcat(const register Mtx a, const register Mtx b, register Mtx dst) {
    nofralloc
    stwu r1, -0x40(r1)
    psq_l fp0, 0x00(a), 0, 0
    stfd fp14, 0x08(r1)
    psq_l fp6, 0x00(b), 0, 0
    lis r6, Unit01@ha
    psq_l fp7, 0x08(b), 0, 0
    stfd fp15, 0x10(r1)
    addi r6, r6, Unit01@l
    stfd fp31, 0x28(r1)
    psq_l fp8, 0x10(b), 0, 0
    ps_muls0 fp12, fp6, fp0
    psq_l fp2, 0x10(a), 0, 0
    ps_muls0 fp13, fp7, fp0
    psq_l fp31, 0x00(r6), 0, 0
    ps_muls0 fp14, fp6, fp2
    psq_l fp9, 0x18(b), 0, 0
    ps_muls0 fp15, fp7, fp2
    psq_l fp1, 0x08(a), 0, 0
    ps_madds1 fp12, fp8, fp0, fp12
    psq_l fp3, 0x18(a), 0, 0
    ps_madds1 fp14, fp8, fp2, fp14
    psq_l fp10, 0x20(b), 0, 0
    ps_madds1 fp13, fp9, fp0, fp13
    psq_l fp11, 0x28(b), 0, 0
    ps_madds1 fp15, fp9, fp2, fp15
    psq_l fp4, 0x20(a), 0, 0
    psq_l fp5, 0x28(a), 0, 0
    ps_madds0 fp12, fp10, fp1, fp12
    ps_madds0 fp13, fp11, fp1, fp13
    ps_madds0 fp14, fp10, fp3, fp14
    ps_madds0 fp15, fp11, fp3, fp15
    psq_st fp12, 0x00(dst), 0, 0
    ps_muls0 fp2, fp6, fp4
    ps_madds1 fp13, fp31, fp1, fp13
    ps_muls0 fp0, fp7, fp4
    psq_st fp14, 0x10(dst), 0, 0
    ps_madds1 fp15, fp31, fp3, fp15
    psq_st fp13, 0x08(dst), 0, 0
    ps_madds1 fp2, fp8, fp4, fp2
    ps_madds1 fp0, fp9, fp4, fp0
    ps_madds0 fp2, fp10, fp5, fp2
    lfd fp14, 0x08(r1)
    psq_st fp15, 0x18(dst), 0, 0
    ps_madds0 fp0, fp11, fp5, fp0
    psq_st fp2, 0x20(dst), 0, 0
    ps_madds1 fp0, fp31, fp5, fp0
    lfd fp15, 0x10(r1)
    psq_st fp0, 0x28(dst), 0, 0
    lfd fp31, 0x28(r1)
    addi r1, r1, 0x40
    blr
}

// Multiplies one matrix by each one of an array, at least two. In the names, x is the first pair of columns and w is
// the last one. The loop starts each product while it finishes the previous one.
void PSMTXConcatArray(const register Mtx a, const register Mtx* src, register Mtx* dst, register u32 count) {
    register f32 a0x, a0w, a1x, a1w, a2x, a2w;
    register f32 b0x, b0w, b1x, b1w, b2x, b2w;
    register f32 x0, w0, x1, w1, x2, w2;
    register f32 unit;
    register f32* unitPtr = Unit01;

    // clang-format off
    asm {
        psq_l a0x, 0x00(a), 0, 0
        psq_l a0w, 0x08(a), 0, 0
        psq_l a1x, 0x10(a), 0, 0
        psq_l a1w, 0x18(a), 0, 0
        subi count, count, 1
        psq_l a2x, 0x20(a), 0, 0
        psq_l a2w, 0x28(a), 0, 0
        mtctr count
        psq_l unit, 0(unitPtr), 0, 0
        psq_l b0x, 0x00(src), 0, 0
        psq_l b1x, 0x10(src), 0, 0
        ps_muls0 x0, b0x, a0x
        ps_muls0 x1, b0x, a1x
        ps_muls0 x2, b0x, a2x
        psq_l b2x, 0x20(src), 0, 0
        ps_madds1 x0, b1x, a0x, x0
        ps_madds1 x1, b1x, a1x, x1
        ps_madds1 x2, b1x, a2x, x2
        psq_l b0w, 0x08(src), 0, 0
        ps_madds0 x0, b2x, a0w, x0
        ps_madds0 x1, b2x, a1w, x1
        ps_madds0 x2, b2x, a2w, x2
        psq_l b1w, 0x18(src), 0, 0
        psq_st x0, 0x00(dst), 0, 0
        ps_muls0 w0, b0w, a0x
        ps_muls0 w1, b0w, a1x
        ps_muls0 w2, b0w, a2x
        psq_l b2w, 0x28(src), 0, 0
        psq_st x1, 0x10(dst), 0, 0
        ps_madds1 w0, b1w, a0x, w0
        ps_madds1 w1, b1w, a1x, w1
        ps_madds1 w2, b1w, a2x, w2
    next:
        addi src, src, sizeof(Mtx)
        ps_madds0 w0, b2w, a0w, w0
        ps_madds0 w1, b2w, a1w, w1
        ps_madds0 w2, b2w, a2w, w2
        psq_l b0x, 0x00(src), 0, 0
        psq_st x2, 0x20(dst), 0, 0
        ps_madd w0, unit, a0w, w0
        ps_madd w1, unit, a1w, w1
        ps_madd w2, unit, a2w, w2
        psq_l b1x, 0x10(src), 0, 0
        psq_st w0, 0x08(dst), 0, 0
        ps_muls0 x0, b0x, a0x
        ps_muls0 x1, b0x, a1x
        ps_muls0 x2, b0x, a2x
        psq_l b2x, 0x20(src), 0, 0
        psq_st w1, 0x18(dst), 0, 0
        ps_madds1 x0, b1x, a0x, x0
        ps_madds1 x1, b1x, a1x, x1
        ps_madds1 x2, b1x, a2x, x2
        psq_l b0w, 0x08(src), 0, 0
        psq_st w2, 0x28(dst), 0, 0
        addi dst, dst, sizeof(Mtx)
        ps_madds0 x0, b2x, a0w, x0
        ps_madds0 x1, b2x, a1w, x1
        ps_madds0 x2, b2x, a2w, x2
        psq_l b1w, 0x18(src), 0, 0
        psq_st x0, 0x00(dst), 0, 0
        ps_muls0 w0, b0w, a0x
        ps_muls0 w1, b0w, a1x
        ps_muls0 w2, b0w, a2x
        psq_l b2w, 0x28(src), 0, 0
        psq_st x1, 0x10(dst), 0, 0
        ps_madds1 w0, b1w, a0x, w0
        ps_madds1 w1, b1w, a1x, w1
        ps_madds1 w2, b1w, a2x, w2
        bdnz next
        psq_st x2, 0x20(dst), 0, 0
        ps_madds0 w0, b2w, a0w, w0
        ps_madds0 w1, b2w, a1w, w1
        ps_madds0 w2, b2w, a2w, w2
        ps_madd w0, unit, a0w, w0
        ps_madd w1, unit, a1w, w1
        ps_madd w2, unit, a2w, w2
        psq_st w0, 0x08(dst), 0, 0
        psq_st w1, 0x18(dst), 0, 0
        psq_st w2, 0x28(dst), 0, 0
    }
    // clang-format on
}

// Returns zero when the matrix has no inverse. The first part finds the cofactors and the determinant, and the second
// one divides by it and moves the translation.
asm u32 PSMTXInverse(const register Mtx src, register Mtx dst) {
    nofralloc
    psq_l fp0, 0x00(src), 1, 0
    psq_l fp1, 0x04(src), 0, 0
    psq_l fp2, 0x10(src), 1, 0
    ps_merge10 fp6, fp1, fp0
    psq_l fp3, 0x14(src), 0, 0
    psq_l fp4, 0x20(src), 1, 0
    ps_merge10 fp7, fp3, fp2
    psq_l fp5, 0x24(src), 0, 0
    ps_mul fp11, fp3, fp6
    ps_merge10 fp8, fp5, fp4
    ps_mul fp13, fp5, fp7
    ps_msub fp11, fp1, fp7, fp11
    ps_mul fp12, fp1, fp8
    ps_msub fp13, fp3, fp8, fp13
    ps_mul fp10, fp3, fp4
    ps_msub fp12, fp5, fp6, fp12
    ps_mul fp7, fp0, fp13
    ps_mul fp9, fp0, fp5
    ps_mul fp8, fp1, fp2
    ps_madd fp7, fp2, fp12, fp7
    ps_sub fp6, fp6, fp6
    ps_msub fp10, fp2, fp5, fp10
    ps_madd fp7, fp4, fp11, fp7
    ps_msub fp9, fp1, fp4, fp9
    ps_msub fp8, fp0, fp3, fp8
    ps_cmpo0 cr0, fp7, fp6
    bne invertible
    li r3, 0x0
    blr
invertible:
    fres fp0, fp7
    ps_add fp6, fp0, fp0
    ps_mul fp5, fp7, fp0
    ps_nmsub fp0, fp0, fp5, fp6
    lfs fp1, 0x0C(src)
    ps_muls0 fp13, fp13, fp0
    lfs fp2, 0x1C(src)
    ps_muls0 fp12, fp12, fp0
    lfs fp3, 0x2C(src)
    ps_muls0 fp11, fp11, fp0
    ps_merge00 fp5, fp13, fp12
    ps_merge11 fp4, fp13, fp12
    ps_mul fp6, fp13, fp1
    psq_st fp5, 0x00(dst), 0, 0
    psq_st fp4, 0x10(dst), 0, 0
    ps_muls0 fp10, fp10, fp0
    ps_muls0 fp9, fp9, fp0
    ps_madd fp6, fp12, fp2, fp6
    psq_st fp10, 0x20(dst), 1, 0
    ps_muls0 fp8, fp8, fp0
    ps_nmadd fp6, fp11, fp3, fp6
    psq_st fp9, 0x24(dst), 1, 0
    ps_mul fp7, fp10, fp1
    ps_merge00 fp5, fp11, fp6
    psq_st fp8, 0x28(dst), 1, 0
    ps_madd fp7, fp9, fp2, fp7
    ps_merge11 fp4, fp11, fp6
    psq_st fp5, 0x08(dst), 0, 0
    ps_nmadd fp7, fp8, fp3, fp7
    psq_st fp4, 0x18(dst), 0, 0
    psq_st fp7, 0x2C(dst), 1, 0
    li r3, 0x1
    blr
}

void PSMTXRotRad(Mtx m, char axis, f32 radians) {
    f32 sine;
    f32 cosine;

    sine = sin(radians);
    cosine = cos(radians);
    PSMTXRotTrig(m, axis, sine, cosine);
}

void PSMTXRotTrig(register Mtx m, register char axis, register f32 sine, register f32 cosine) {
    register f32 zero;
    register f32 one;
    register f32 minusSine;
    register f32 pair0;
    register f32 pair1;
    register f32 pair2;
    register f32 pair3;

    // clang-format off
    asm {
        frsp sine, sine
        frsp cosine, cosine
    }
    zero = 0.0f;
    one = 1.0f;
    asm {
        ori axis, axis, 0x20 // to lower case
        ps_neg minusSine, sine
        cmplwi axis, 'x'
        beq axisX
        cmplwi axis, 'y'
        beq axisY
        cmplwi axis, 'z'
        beq axisZ
        b end

    axisX:
        psq_st one, 0x00(m), 1, 0
        psq_st zero, 0x04(m), 0, 0
        ps_merge00 pair0, sine, cosine
        psq_st zero, 0x0C(m), 0, 0
        ps_merge00 pair1, cosine, minusSine
        psq_st zero, 0x1C(m), 0, 0
        psq_st zero, 0x2C(m), 1, 0
        psq_st pair0, 0x24(m), 0, 0
        psq_st pair1, 0x14(m), 0, 0
        b end

    axisY:
        ps_merge00 pair0, cosine, zero
        ps_merge00 pair1, zero, one
        psq_st zero, 0x18(m), 0, 0
        psq_st pair0, 0x00(m), 0, 0
        ps_merge00 pair2, minusSine, zero
        ps_merge00 pair3, sine, zero
        psq_st pair0, 0x28(m), 0, 0
        psq_st pair1, 0x10(m), 0, 0
        psq_st pair3, 0x08(m), 0, 0
        psq_st pair2, 0x20(m), 0, 0
        b end

    axisZ:
        psq_st zero, 0x08(m), 0, 0
        ps_merge00 pair0, sine, cosine
        ps_merge00 pair2, cosine, minusSine
        psq_st zero, 0x18(m), 0, 0
        psq_st zero, 0x20(m), 0, 0
        ps_merge00 pair1, one, zero
        psq_st pair0, 0x10(m), 0, 0
        psq_st pair2, 0x00(m), 0, 0
        psq_st pair1, 0x28(m), 0, 0
    end:
    }
    // clang-format on
}

// The axis does not have to be a unit vector. The registers are reused many times, so the comments tell what each part
// leaves in them.
static void __PSMTXRotAxisRadInternal(register Mtx m, const register Vec* axis, register f32 sine,
                                      register f32 cosine) {
    register f32 rest;
    register f32 zero;
    register f32 t0;
    register f32 t1;
    register f32 t2;
    register f32 t3;
    register f32 t4;
    register f32 t5;
    register f32 t6;
    register f32 t7;
    register f32 t8;
    register f32 t9;

    t9 = 0.5f;
    t8 = 3.0f;

    // clang-format off
    asm {
        // t5 = 1 / length, zero = 0, rest = 1 - cosine
        frsp cosine, cosine
        psq_l t0, Vec.x(axis), 0, 0
        frsp sine, sine
        lfs t1, Vec.z(axis)
        ps_mul t2, t0, t0
        fadds t7, t9, t9
        ps_madd t3, t1, t1, t2
        fsubs zero, t9, t9
        ps_sum0 t4, t3, t1, t2
        fsubs rest, t7, cosine
        frsqrte t5, t4
        fmuls t2, t5, t5
        fmuls t3, t5, t9
        fnmsubs t2, t2, t4, t8
        fmuls t5, t2, t3
        ps_merge00 cosine, cosine, cosine

        // t0 = x and y of the unit vector, t1 = z
        ps_muls0 t0, t0, t5
        ps_muls0 t1, t1, t5

        // Products of the elements by the rest and by the sine
        ps_muls0 t4, t0, rest
        ps_muls0 t9, t0, sine
        ps_muls0 t5, t1, rest
        ps_muls1 t3, t4, t0
        ps_muls0 t2, t4, t0
        ps_muls0 t4, t4, t1
        fnmsubs t6, t1, sine, t3
        fmadds t7, t1, sine, t3

        // Pairs of the matrix, stored as they are ready
        ps_neg t0, t9
        ps_sum0 t8, t4, zero, t9
        ps_sum0 t2, t2, t6, cosine
        ps_sum1 t3, cosine, t7, t3
        ps_sum0 t6, t0, zero, t4
        psq_st t8, 0x08(m), 0, 0
        ps_sum0 t0, t4, t4, t0
        psq_st t2, 0x00(m), 0, 0
        ps_muls0 t5, t5, t1
        psq_st t3, 0x10(m), 0, 0
        ps_sum1 t4, t9, t0, t4
        psq_st t6, 0x18(m), 0, 0
        ps_sum0 t5, t5, zero, cosine
        psq_st t4, 0x20(m), 0, 0
        psq_st t5, 0x28(m), 0, 0
    }
    // clang-format on
}

void PSMTXRotAxisRad(Mtx m, const Vec* axis, f32 radians) {
    f32 sine;
    f32 cosine;

    sine = sin(radians);
    cosine = cos(radians);
    __PSMTXRotAxisRadInternal(m, axis, sine, cosine);
}

void PSMTXTrans(register Mtx m, register f32 x, register f32 y, register f32 z) {
    register f32 zero = 0.0f;
    register f32 one = 1.0f;

    // clang-format off
    asm {
        stfs x, 0x0C(m)
        stfs y, 0x1C(m)
        psq_st zero, 0x04(m), 0, 0
        psq_st zero, 0x20(m), 0, 0
        stfs zero, 0x10(m)
        stfs one, 0x14(m)
        stfs zero, 0x18(m)
        stfs one, 0x28(m)
        stfs z, 0x2C(m)
        stfs one, 0x00(m)
    }
    // clang-format on
}

asm void PSMTXTransApply(const register Mtx src, register Mtx dst, register f32 x, register f32 y, register f32 z) {
    nofralloc
    psq_l fp4, 0x00(src), 0, 0
    frsp x, x
    psq_l fp5, 0x08(src), 0, 0
    frsp y, y
    psq_l fp7, 0x18(src), 0, 0
    frsp z, z
    psq_l fp8, 0x28(src), 0, 0
    psq_st fp4, 0x00(dst), 0, 0
    ps_sum1 fp5, x, fp5, fp5
    psq_l fp6, 0x10(src), 0, 0
    psq_st fp5, 0x08(dst), 0, 0
    ps_sum1 fp7, y, fp7, fp7
    psq_l fp9, 0x20(src), 0, 0
    psq_st fp6, 0x10(dst), 0, 0
    ps_sum1 fp8, z, fp8, fp8
    psq_st fp7, 0x18(dst), 0, 0
    psq_st fp9, 0x20(dst), 0, 0
    psq_st fp8, 0x28(dst), 0, 0
    blr
}

void PSMTXScale(register Mtx m, register f32 x, register f32 y, register f32 z) {
    register f32 zero = 0.0f;

    // clang-format off
    asm {
        stfs x, 0x00(m)
        psq_st zero, 0x04(m), 0, 0
        psq_st zero, 0x0C(m), 0, 0
        stfs y, 0x14(m)
        psq_st zero, 0x18(m), 0, 0
        psq_st zero, 0x20(m), 0, 0
        stfs z, 0x28(m)
        stfs zero, 0x2C(m)
    }
    // clang-format on
}

// fp1, fp2 and fp3 are x, y and z. fp2 is used again for the last pair.
asm void PSMTXScaleApply(const register Mtx src, register Mtx dst, register f32 x, register f32 y, register f32 z) {
    nofralloc
    frsp fp1, fp1
    psq_l fp4, 0x00(src), 0, 0
    frsp fp2, fp2
    psq_l fp5, 0x08(src), 0, 0
    frsp fp3, fp3
    ps_muls0 fp4, fp4, fp1
    psq_l fp6, 0x10(src), 0, 0
    ps_muls0 fp5, fp5, fp1
    psq_l fp7, 0x18(src), 0, 0
    ps_muls0 fp6, fp6, fp2
    psq_l fp8, 0x20(src), 0, 0
    psq_st fp4, 0x00(dst), 0, 0
    ps_muls0 fp7, fp7, fp2
    psq_l fp2, 0x28(src), 0, 0
    psq_st fp5, 0x08(dst), 0, 0
    ps_muls0 fp8, fp8, fp3
    psq_st fp6, 0x10(dst), 0, 0
    ps_muls0 fp2, fp2, fp3
    psq_st fp7, 0x18(dst), 0, 0
    psq_st fp8, 0x20(dst), 0, 0
    psq_st fp2, 0x28(dst), 0, 0
    blr
}

void C_MTXLookAt(Mtx m, const Vec* camera, const Vec* up, const Vec* target) {
    Vec axisZ;
    Vec axisX;
    Vec axisY;

    axisZ.x = camera->x - target->x;
    axisZ.y = camera->y - target->y;
    axisZ.z = camera->z - target->z;
    PSVECNormalize(&axisZ, &axisZ);
    PSVECCrossProduct(up, &axisZ, &axisX);
    PSVECNormalize(&axisX, &axisX);
    PSVECCrossProduct(&axisZ, &axisX, &axisY);

    m[0][0] = axisX.x;
    m[0][1] = axisX.y;
    m[0][2] = axisX.z;
    m[0][3] = -(camera->x * axisX.x + camera->y * axisX.y + camera->z * axisX.z);

    m[1][0] = axisY.x;
    m[1][1] = axisY.y;
    m[1][2] = axisY.z;
    m[1][3] = -(camera->x * axisY.x + camera->y * axisY.y + camera->z * axisY.z);

    m[2][0] = axisZ.x;
    m[2][1] = axisZ.y;
    m[2][2] = axisZ.z;
    m[2][3] = -(camera->x * axisZ.x + camera->y * axisZ.y + camera->z * axisZ.z);
}

// The Light projections give texture coordinates instead of positions: they scale and move the result, usually by a
// half, to go from the -1 to 1 of the screen to the 0 to 1 of a texture.

void C_MTXLightFrustum(Mtx m, f32 top, f32 bottom, f32 left, f32 right, f32 nearZ, f32 scaleS, f32 scaleT, f32 transS,
                       f32 transT) {
    f32 scale;

    scale = 1.0f / (right - left);
    m[0][0] = scaleS * (2.0f * nearZ * scale);
    m[0][1] = 0.0f;
    m[0][2] = scaleS * (scale * (right + left)) - transS;
    m[0][3] = 0.0f;

    scale = 1.0f / (top - bottom);
    m[1][0] = 0.0f;
    m[1][1] = scaleT * (2.0f * nearZ * scale);
    m[1][2] = scaleT * (scale * (top + bottom)) - transT;
    m[1][3] = 0.0f;

    m[2][0] = 0.0f;
    m[2][1] = 0.0f;
    m[2][2] = -1.0f;
    m[2][3] = 0.0f;
}

void C_MTXLightPerspective(Mtx m, f32 fovY, f32 aspect, f32 scaleS, f32 scaleT, f32 transS, f32 transT) {
    f32 angle;
    f32 cotangent;

    angle = fovY * 0.5f;
    angle = MTX_DEG_TO_RAD(angle);
    cotangent = tan(angle);
    cotangent = 1.0f / cotangent;

    m[0][0] = (cotangent / aspect) * scaleS;
    m[0][1] = 0.0f;
    m[0][2] = -transS;
    m[0][3] = 0.0f;

    m[1][0] = 0.0f;
    m[1][1] = cotangent * scaleT;
    m[1][2] = -transT;
    m[1][3] = 0.0f;

    m[2][0] = 0.0f;
    m[2][1] = 0.0f;
    m[2][2] = -1.0f;
    m[2][3] = 0.0f;
}

void C_MTXLightOrtho(Mtx m, f32 top, f32 bottom, f32 left, f32 right, f32 scaleS, f32 scaleT, f32 transS, f32 transT) {
    f32 scale;

    scale = 1.0f / (right - left);
    m[0][0] = 2.0f * scale * scaleS;
    m[0][1] = 0.0f;
    m[0][2] = 0.0f;
    m[0][3] = (-(right + left) * scale) * scaleS + transS;

    scale = 1.0f / (top - bottom);
    m[1][0] = 0.0f;
    m[1][1] = 2.0f * scale * scaleT;
    m[1][2] = 0.0f;
    m[1][3] = (-(top + bottom) * scale) * scaleT + transT;

    m[2][0] = 0.0f;
    m[2][1] = 0.0f;
    m[2][2] = 0.0f;
    m[2][3] = 1.0f;
}
