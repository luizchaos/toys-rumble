#include <stddef.h>

#pragma section code_type ".init"

// Copies from the end when `dst` is after `src`. Uses doubles and words when both have the same alignment.
asm void* memcpy(void* dst, const void* src, size_t count) {
    nofralloc
    cmplwi cr1, r5, 0
    beqlr cr1
    cmplw cr1, r4, r3
    blt cr1, label11
    beqlr cr1
    li r6, 128
    cmplw cr5, r5, r6
    blt cr5, label5
    clrlwi r9, r4, 29
    clrlwi r10, r3, 29
    subf r8, r10, r3
    dcbt r0, r4
    xor. r11, r10, r9
    bne label9
    andi. r10, r10, 7
    beq+ label2
    li r6, 8
    subf r9, r9, r6
    addi r8, r3, 0
    mtctr r9
    subf r5, r9, r5
label1:
    lbz r9, 0(r4)
    addi r4, r4, 1
    stb r9, 0(r8)
    addi r8, r8, 1
    bdnz label1
label2:
    srwi r6, r5, 5
    mtctr r6
label3:
    lfd f1, 0(r4)
    lfd f2, 8(r4)
    lfd f3, 16(r4)
    lfd f4, 24(r4)
    addi r4, r4, 32
    stfd f1, 0(r8)
    stfd f2, 8(r8)
    stfd f3, 16(r8)
    stfd f4, 24(r8)
    addi r8, r8, 32
    bdnz label3
    andi. r6, r5, 31
    beqlr
    subi r4, r4, 1
    mtctr r6
    subi r8, r8, 1
label4:
    lbzu r9, 1(r4)
    stbu r9, 1(r8)
    bdnz label4
    blr
label5:
    li r6, 20
    cmplw cr5, r5, r6
    ble cr5, label9
    clrlwi r9, r4, 30
    clrlwi r10, r3, 30
    xor. r11, r10, r9
    bne label9
    li r6, 4
    subf r9, r9, r6
    addi r8, r3, 0
    subf r5, r9, r5
    mtctr r9
label6:
    lbz r9, 0(r4)
    addi r4, r4, 1
    stb r9, 0(r8)
    addi r8, r8, 1
    bdnz label6
    srwi r6, r5, 4
    mtctr r6
label7:
    lwz r9, 0(r4)
    lwz r10, 4(r4)
    lwz r11, 8(r4)
    lwz r12, 12(r4)
    addi r4, r4, 16
    stw r9, 0(r8)
    stw r10, 4(r8)
    stw r11, 8(r8)
    stw r12, 12(r8)
    addi r8, r8, 16
    bdnz label7
    andi. r6, r5, 15
    beqlr
    subi r4, r4, 1
    mtctr r6
    subi r8, r8, 1
label8:
    lbzu r9, 1(r4)
    stbu r9, 1(r8)
    bdnz label8
    blr
label9:
    subi r7, r4, 1
    subi r8, r3, 1
    mtctr r5
label10:
    lbzu r9, 1(r7)
    stbu r9, 1(r8)
    bdnz label10
    blr
label11:
    add r4, r4, r5
    add r12, r3, r5
    li r6, 128
    cmplw cr5, r5, r6
    blt cr5, label16
    clrlwi r9, r4, 29
    clrlwi r10, r12, 29
    xor. r11, r10, r9
    bne label21
    andi. r10, r10, 7
    beq+ label13
    mtctr r10
label12:
    lbzu r9, -1(r4)
    stbu r9, -1(r12)
    bdnz label12
label13:
    subf r5, r10, r5
    srwi r6, r5, 5
    mtctr r6
label14:
    lfd f1, -8(r4)
    lfd f2, -16(r4)
    lfd f3, -24(r4)
    lfd f4, -32(r4)
    subi r4, r4, 32
    stfd f1, -8(r12)
    stfd f2, -16(r12)
    stfd f3, -24(r12)
    stfdu f4, -32(r12)
    bdnz label14
    andi. r6, r5, 31
    beqlr
    mtctr r6
label15:
    lbzu r9, -1(r4)
    stbu r9, -1(r12)
    bdnz label15
    blr
label16:
    li r6, 20
    cmplw cr5, r5, r6
    ble cr5, label21
    clrlwi r9, r4, 30
    clrlwi r10, r12, 30
    xor. r11, r10, r9
    bne label21
    andi. r10, r10, 7
    beq+ label18
    mtctr r10
label17:
    lbzu r9, -1(r4)
    stbu r9, -1(r12)
    bdnz label17
label18:
    subf r5, r10, r5
    srwi r6, r5, 4
    mtctr r6
label19:
    lwz r9, -4(r4)
    lwz r10, -8(r4)
    lwz r11, -12(r4)
    lwz r8, -16(r4)
    subi r4, r4, 16
    stw r9, -4(r12)
    stw r10, -8(r12)
    stw r11, -12(r12)
    stwu r8, -16(r12)
    bdnz label19
    andi. r6, r5, 15
    beqlr
    mtctr r6
label20:
    lbzu r9, -1(r4)
    stbu r9, -1(r12)
    bdnz label20
    blr
label21:
    mtctr r5
label22:
    lbzu r9, -1(r4)
    stbu r9, -1(r12)
    bdnz label22
    blr
}

void __fill_mem(void* dst, int value, unsigned long count) {
    unsigned long fill = (unsigned char)value;
    unsigned long i;

    ((unsigned char*)dst) = (unsigned char*)dst - 1;
    if (count >= 32) {
        i = ~(unsigned long)dst & 3;
        if (i) {
            count -= i;
            do {
                *++((unsigned char*)dst) = fill;
            } while (--i);
        }
        if (fill != 0) {
            fill |= fill << 24 | fill << 16 | fill << 8;
        }
        ((unsigned long*)dst) = (unsigned long*)((unsigned char*)dst + 1) - 1;

        i = count >> 5;
        if (i != 0) {
            do {
                *++((unsigned long*)dst) = fill;
                *++((unsigned long*)dst) = fill;
                *++((unsigned long*)dst) = fill;
                *++((unsigned long*)dst) = fill;
                *++((unsigned long*)dst) = fill;
                *++((unsigned long*)dst) = fill;
                *++((unsigned long*)dst) = fill;
                *++((unsigned long*)dst) = fill;
            } while (--i);
        }
        i = (count & 31) >> 2;
        if (i) {
            do {
                *++((unsigned long*)dst) = fill;
            } while (--i);
        }
        ((unsigned char*)dst) = (unsigned char*)((unsigned long*)dst + 1) - 1;
        count &= 3;
    }
    if (count) {
        do {
            *++((unsigned char*)dst) = fill;
        } while (--count);
    }
}

void* memset(void* dst, int value, size_t count) {
    __fill_mem(dst, value, count);
    return dst;
}

#pragma section code_type ".text"

__declspec(weak) size_t strlen(const char* str) {
    size_t length = -1;
    const unsigned char* p = (const unsigned char*)str - 1;
    do {
        length++;
    } while (*++p);
    return length;
}
