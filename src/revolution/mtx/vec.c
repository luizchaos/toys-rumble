#include "revolution/mtx.h"

asm void PSVECAdd(const register Vec* a, const register Vec* b, register Vec* dst) {
    nofralloc
    psq_l fp2, 0x00(a), 0, 0
    psq_l fp4, 0x00(b), 0, 0
    ps_add fp6, fp2, fp4
    psq_st fp6, 0x00(dst), 0, 0
    psq_l fp3, 0x08(a), 1, 0
    psq_l fp5, 0x08(b), 1, 0
    ps_add fp7, fp3, fp5
    psq_st fp7, 0x08(dst), 1, 0
    blr
}

void PSVECNormalize(const register Vec* src, register Vec* dst) {
    register f32 half = 0.5f;
    register f32 three = 3.0f;
    register f32 xy;
    register f32 z;
    register f32 sum;
    register f32 squares;
    register f32 square;
    register f32 inverse;
    register f32 step0;
    register f32 step1;

    // clang-format off
    asm {
        psq_l xy, Vec.x(src), 0, 0
        ps_mul squares, xy, xy
        psq_l z, Vec.z(src), 1, 0
        ps_madd sum, z, z, squares
        ps_sum0 square, sum, z, squares
        // One step of Newton's method makes the estimate of the inverse square root exact enough
        frsqrte inverse, square
        fmuls step0, inverse, inverse
        fmuls step1, inverse, half
        fnmsubs step0, step0, square, three
        fmuls inverse, step0, step1
        ps_muls0 xy, xy, inverse
        psq_st xy, Vec.x(dst), 0, 0
        ps_muls0 z, z, inverse
        psq_st z, Vec.z(dst), 1, 0
    }
    // clang-format on
}

f32 PSVECMag(const register Vec* v) {
    register f32 xy;
    register f32 z;
    register f32 square;
    register f32 inverse;
    register f32 step0;
    register f32 step1;
    register f32 three;
    register f32 half;
    register f32 zero;

    half = 0.5f;

    // clang-format off
    asm {
        psq_l xy, Vec.x(v), 0, 0
        ps_mul xy, xy, xy
        lfs z, Vec.z(v)
        fsubs zero, half, half
        ps_madd square, z, z, xy
        ps_sum0 square, square, xy, xy
        fcmpu cr0, square, zero
        beq- end
        frsqrte inverse, square
    }
    three = 3.0f;
    asm {
        fmuls step0, inverse, inverse
        fmuls step1, inverse, half
        fnmsubs step0, step0, square, three
        fmuls inverse, step0, step1
        fmuls square, square, inverse
    end:
    }
    // clang-format on
    return square;
}

asm f32 PSVECDotProduct(const register Vec* a, const register Vec* b) {
    nofralloc
    psq_l fp2, 0x04(a), 0, 0
    psq_l fp3, 0x04(b), 0, 0
    ps_mul fp2, fp2, fp3
    psq_l fp5, 0x00(a), 0, 0
    psq_l fp4, 0x00(b), 0, 0
    ps_madd fp3, fp5, fp4, fp2
    ps_sum0 fp1, fp3, fp2, fp2
    blr
}

asm void PSVECCrossProduct(const register Vec* a, const register Vec* b, register Vec* dst) {
    nofralloc
    psq_l fp1, 0x00(b), 0, 0
    lfs fp2, 0x08(a)
    psq_l fp0, 0x00(a), 0, 0
    ps_merge10 fp6, fp1, fp1
    lfs fp3, 0x08(b)
    ps_mul fp4, fp1, fp2
    ps_muls0 fp7, fp1, fp0
    ps_msub fp5, fp0, fp3, fp4
    ps_msub fp8, fp0, fp6, fp7
    ps_merge11 fp9, fp5, fp5
    ps_merge01 fp10, fp5, fp8
    psq_st fp9, 0x00(dst), 1, 0
    ps_neg fp10, fp10
    psq_st fp10, 0x04(dst), 0, 0
    blr
}

// Direction half-way between the ones the light and the viewer are in. a and b point to the surface.
void C_VECHalfAngle(const Vec* a, const Vec* b, Vec* half) {
    Vec backA;
    Vec backB;
    Vec sum;

    backA.x = -a->x;
    backA.y = -a->y;
    backA.z = -a->z;
    backB.x = -b->x;
    backB.y = -b->y;
    backB.z = -b->z;
    PSVECNormalize(&backA, &backA);
    PSVECNormalize(&backB, &backB);
    PSVECAdd(&backA, &backB, &sum);

    if (PSVECDotProduct(&sum, &sum) > 0.0f) {
        PSVECNormalize(&sum, half);
    } else {
        *half = sum;
    }
}

asm f32 PSVECSquareDistance(const register Vec* a, const register Vec* b) {
    nofralloc
    psq_l fp0, 0x04(a), 0, 0
    psq_l fp1, 0x04(b), 0, 0
    psq_l fp2, 0x00(a), 0, 0
    ps_sub fp3, fp0, fp1
    psq_l fp0, 0x00(b), 0, 0
    ps_sub fp0, fp2, fp0
    ps_mul fp3, fp3, fp3
    ps_madd fp1, fp0, fp0, fp3
    ps_sum0 fp1, fp1, fp3, fp3
    blr
}
