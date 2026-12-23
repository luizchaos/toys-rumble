#include "revolution/mtx.h"

asm void PSMTXMultVec(const register Mtx m, const register Vec* src, register Vec* dst) {
    nofralloc
    psq_l fp0, 0x00(src), 0, 0
    psq_l fp2, 0x00(m), 0, 0
    psq_l fp1, 0x08(src), 1, 0
    ps_mul fp4, fp2, fp0
    psq_l fp3, 0x08(m), 0, 0
    ps_madd fp5, fp3, fp1, fp4
    psq_l fp8, 0x10(m), 0, 0
    ps_sum0 fp6, fp5, fp6, fp5
    psq_l fp9, 0x18(m), 0, 0
    ps_mul fp10, fp8, fp0
    psq_st fp6, 0x00(dst), 1, 0
    ps_madd fp11, fp9, fp1, fp10
    psq_l fp2, 0x20(m), 0, 0
    ps_sum0 fp12, fp11, fp12, fp11
    psq_l fp3, 0x28(m), 0, 0
    ps_mul fp4, fp2, fp0
    psq_st fp12, 0x04(dst), 1, 0
    ps_madd fp5, fp3, fp1, fp4
    ps_sum0 fp6, fp5, fp6, fp5
    psq_st fp6, 0x08(dst), 1, 0
    blr
}

// Works on the columns of the first two rows, and starts each vector while it finishes the previous one. It needs at
// least two vectors.
asm void PSMTXMultVecArray(const register Mtx m, const register Vec* src, register Vec* dst, register u32 count) {
    nofralloc
    psq_l fp13, 0x00(m), 0, 0
    psq_l fp12, 0x10(m), 0, 0
    subi count, count, 0x1
    psq_l fp11, 0x08(m), 0, 0
    ps_merge00 fp0, fp13, fp12
    subi dst, dst, 0x4
    psq_l fp10, 0x18(m), 0, 0
    ps_merge11 fp1, fp13, fp12
    mtctr count
    psq_l fp4, 0x20(m), 0, 0
    ps_merge00 fp2, fp11, fp10
    psq_l fp5, 0x28(m), 0, 0
    ps_merge11 fp3, fp11, fp10
    psq_l fp6, 0x00(src), 0, 0
    psq_lu fp7, 0x08(src), 1, 0
    ps_madds0 fp8, fp0, fp6, fp3
    ps_mul fp9, fp4, fp6
    ps_madds1 fp8, fp1, fp6, fp8
    ps_madd fp10, fp5, fp7, fp9
next:
    psq_lu fp6, 0x04(src), 0, 0
    ps_madds0 fp12, fp2, fp7, fp8
    psq_lu fp7, 0x08(src), 1, 0
    ps_sum0 fp13, fp10, fp9, fp10
    ps_madds0 fp8, fp0, fp6, fp3
    ps_mul fp9, fp4, fp6
    psq_stu fp12, 0x04(dst), 0, 0
    ps_madds1 fp8, fp1, fp6, fp8
    psq_stu fp13, 0x08(dst), 1, 0
    ps_madd fp10, fp5, fp7, fp9
    bdnz next
    ps_madds0 fp12, fp2, fp7, fp8
    ps_sum0 fp13, fp10, fp9, fp10
    psq_stu fp12, 0x04(dst), 0, 0
    psq_stu fp13, 0x08(dst), 1, 0
    blr
}

// Rotates and scales only, without the translation.
asm void PSMTXMultVecSR(const register Mtx m, const register Vec* src, register Vec* dst) {
    nofralloc
    psq_l fp0, 0x00(m), 0, 0
    psq_l fp6, 0x00(src), 0, 0
    psq_l fp2, 0x10(m), 0, 0
    ps_mul fp8, fp0, fp6
    psq_l fp4, 0x20(m), 0, 0
    ps_mul fp10, fp2, fp6
    psq_l fp7, 0x08(src), 1, 0
    ps_mul fp12, fp4, fp6
    psq_l fp3, 0x18(m), 0, 0
    ps_sum0 fp8, fp8, fp8, fp8
    psq_l fp5, 0x28(m), 0, 0
    ps_sum0 fp10, fp10, fp10, fp10
    psq_l fp1, 0x08(m), 0, 0
    ps_sum0 fp12, fp12, fp12, fp12
    ps_madd fp9, fp1, fp7, fp8
    psq_st fp9, 0x00(dst), 1, 0
    ps_madd fp11, fp3, fp7, fp10
    psq_st fp11, 0x04(dst), 1, 0
    ps_madd fp13, fp5, fp7, fp12
    psq_st fp13, 0x08(dst), 1, 0
    blr
}
