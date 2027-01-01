// Functions that the compiler calls: saving registers, and the operations with 64 bits that the processor does not have

void _savefpr_14(void);
void _savefpr_15(void);
void _savefpr_16(void);
void _savefpr_17(void);
void _savefpr_18(void);
void _savefpr_19(void);
void _savefpr_20(void);
void _savefpr_21(void);
void _savefpr_22(void);
void _savefpr_23(void);
void _savefpr_24(void);
void _savefpr_25(void);
void _savefpr_26(void);
void _savefpr_27(void);
void _savefpr_28(void);
void _savefpr_29(void);
void _savefpr_30(void);
void _savefpr_31(void);
void _restfpr_14(void);
void _restfpr_15(void);
void _restfpr_16(void);
void _restfpr_17(void);
void _restfpr_18(void);
void _restfpr_19(void);
void _restfpr_20(void);
void _restfpr_21(void);
void _restfpr_22(void);
void _restfpr_23(void);
void _restfpr_24(void);
void _restfpr_25(void);
void _restfpr_26(void);
void _restfpr_27(void);
void _restfpr_28(void);
void _restfpr_29(void);
void _restfpr_30(void);
void _restfpr_31(void);
void _savegpr_14(void);
void _savegpr_15(void);
void _savegpr_16(void);
void _savegpr_17(void);
void _savegpr_18(void);
void _savegpr_19(void);
void _savegpr_20(void);
void _savegpr_21(void);
void _savegpr_22(void);
void _savegpr_23(void);
void _savegpr_24(void);
void _savegpr_25(void);
void _savegpr_26(void);
void _savegpr_27(void);
void _savegpr_28(void);
void _savegpr_29(void);
void _savegpr_30(void);
void _savegpr_31(void);
void _restgpr_14(void);
void _restgpr_15(void);
void _restgpr_16(void);
void _restgpr_17(void);
void _restgpr_18(void);
void _restgpr_19(void);
void _restgpr_20(void);
void _restgpr_21(void);
void _restgpr_22(void);
void _restgpr_23(void);
void _restgpr_24(void);
void _restgpr_25(void);
void _restgpr_26(void);
void _restgpr_27(void);
void _restgpr_28(void);
void _restgpr_29(void);
void _restgpr_30(void);
void _restgpr_31(void);

static const unsigned long conversionConstants[] = {
    0x00000000, 0x00000000, // 0
    0x41F00000, 0x00000000, // 2**32
    0x41E00000, 0x00000000, // 2**31
};

asm unsigned long __cvt_fp2unsigned(register double value) {
    nofralloc
    stwu r1, -16(r1)
    lis r4, conversionConstants@ha
    addi r4, r4, conversionConstants@l
    li r3, 0
    lfd f0, 0(r4)
    lfd f3, 8(r4)
    lfd f4, 16(r4)
    fcmpu cr0, f1, f0
    fcmpu cr6, f1, f3
    blt label2
    subi r3, r3, 1
    bge cr6, label2
    fcmpu cr7, f1, f4
    fmr f2, f1
    blt cr7, label1
    fsub f2, f1, f4
label1:
    fctiwz f2, f2
    stfd f2, 8(r1)
    lwz r3, 12(r1)
    blt cr7, label2
    addis r3, r3, 0x8000
label2:
    addi r1, r1, 16
    blr
}

static asm void __save_fpr(void) {
    nofralloc
    entry _savefpr_14
    stfd f14, -144(r11)
    entry _savefpr_15
    stfd f15, -136(r11)
    entry _savefpr_16
    stfd f16, -128(r11)
    entry _savefpr_17
    stfd f17, -120(r11)
    entry _savefpr_18
    stfd f18, -112(r11)
    entry _savefpr_19
    stfd f19, -104(r11)
    entry _savefpr_20
    stfd f20, -96(r11)
    entry _savefpr_21
    stfd f21, -88(r11)
    entry _savefpr_22
    stfd f22, -80(r11)
    entry _savefpr_23
    stfd f23, -72(r11)
    entry _savefpr_24
    stfd f24, -64(r11)
    entry _savefpr_25
    stfd f25, -56(r11)
    entry _savefpr_26
    stfd f26, -48(r11)
    entry _savefpr_27
    stfd f27, -40(r11)
    entry _savefpr_28
    stfd f28, -32(r11)
    entry _savefpr_29
    stfd f29, -24(r11)
    entry _savefpr_30
    stfd f30, -16(r11)
    entry _savefpr_31
    stfd f31, -8(r11)
    blr
}

static asm void __restore_fpr(void) {
    nofralloc
    entry _restfpr_14
    lfd f14, -144(r11)
    entry _restfpr_15
    lfd f15, -136(r11)
    entry _restfpr_16
    lfd f16, -128(r11)
    entry _restfpr_17
    lfd f17, -120(r11)
    entry _restfpr_18
    lfd f18, -112(r11)
    entry _restfpr_19
    lfd f19, -104(r11)
    entry _restfpr_20
    lfd f20, -96(r11)
    entry _restfpr_21
    lfd f21, -88(r11)
    entry _restfpr_22
    lfd f22, -80(r11)
    entry _restfpr_23
    lfd f23, -72(r11)
    entry _restfpr_24
    lfd f24, -64(r11)
    entry _restfpr_25
    lfd f25, -56(r11)
    entry _restfpr_26
    lfd f26, -48(r11)
    entry _restfpr_27
    lfd f27, -40(r11)
    entry _restfpr_28
    lfd f28, -32(r11)
    entry _restfpr_29
    lfd f29, -24(r11)
    entry _restfpr_30
    lfd f30, -16(r11)
    entry _restfpr_31
    lfd f31, -8(r11)
    blr
}

static asm void __save_gpr(void) {
    nofralloc
    entry _savegpr_14
    stw r14, -72(r11)
    entry _savegpr_15
    stw r15, -68(r11)
    entry _savegpr_16
    stw r16, -64(r11)
    entry _savegpr_17
    stw r17, -60(r11)
    entry _savegpr_18
    stw r18, -56(r11)
    entry _savegpr_19
    stw r19, -52(r11)
    entry _savegpr_20
    stw r20, -48(r11)
    entry _savegpr_21
    stw r21, -44(r11)
    entry _savegpr_22
    stw r22, -40(r11)
    entry _savegpr_23
    stw r23, -36(r11)
    entry _savegpr_24
    stw r24, -32(r11)
    entry _savegpr_25
    stw r25, -28(r11)
    entry _savegpr_26
    stw r26, -24(r11)
    entry _savegpr_27
    stw r27, -20(r11)
    entry _savegpr_28
    stw r28, -16(r11)
    entry _savegpr_29
    stw r29, -12(r11)
    entry _savegpr_30
    stw r30, -8(r11)
    entry _savegpr_31
    stw r31, -4(r11)
    blr
}

static asm void __restore_gpr(void) {
    nofralloc
    entry _restgpr_14
    lwz r14, -72(r11)
    entry _restgpr_15
    lwz r15, -68(r11)
    entry _restgpr_16
    lwz r16, -64(r11)
    entry _restgpr_17
    lwz r17, -60(r11)
    entry _restgpr_18
    lwz r18, -56(r11)
    entry _restgpr_19
    lwz r19, -52(r11)
    entry _restgpr_20
    lwz r20, -48(r11)
    entry _restgpr_21
    lwz r21, -44(r11)
    entry _restgpr_22
    lwz r22, -40(r11)
    entry _restgpr_23
    lwz r23, -36(r11)
    entry _restgpr_24
    lwz r24, -32(r11)
    entry _restgpr_25
    lwz r25, -28(r11)
    entry _restgpr_26
    lwz r26, -24(r11)
    entry _restgpr_27
    lwz r27, -20(r11)
    entry _restgpr_28
    lwz r28, -16(r11)
    entry _restgpr_29
    lwz r29, -12(r11)
    entry _restgpr_30
    lwz r30, -8(r11)
    entry _restgpr_31
    lwz r31, -4(r11)
    blr
}

// Division without sign
asm void __div2u(void) {
    nofralloc
    cmpwi r3, 0
    cntlzw r0, r3
    cntlzw r9, r4
    bne label1
    addi r0, r9, 32
label1:
    cmpwi r5, 0
    cntlzw r9, r5
    cntlzw r10, r6
    bne label2
    addi r9, r10, 32
label2:
    cmpw r0, r9
    subfic r10, r0, 64
    bgt label9
    addi r9, r9, 1
    subfic r9, r9, 64
    add r0, r0, r9
    subf r9, r9, r10
    mtctr r9
    cmpwi r9, 32
    subi r7, r9, 32
    blt label3
    srw r8, r3, r7
    li r7, 0
    b label4
label3:
    srw r8, r4, r9
    subfic r7, r9, 32
    slw r7, r3, r7
    or r8, r8, r7
    srw r7, r3, r9
label4:
    cmpwi r0, 32
    subic r9, r0, 32
    blt label5
    slw r3, r4, r9
    li r4, 0
    b label6
label5:
    slw r3, r3, r0
    subfic r9, r0, 32
    srw r9, r4, r9
    or r3, r3, r9
    slw r4, r4, r0
label6:
    li r10, -1
    addic r7, r7, 0
label7:
    adde r4, r4, r4
    adde r3, r3, r3
    adde r8, r8, r8
    adde r7, r7, r7
    subfc r0, r6, r8
    subfe. r9, r5, r7
    blt label8
    mr r8, r0
    mr r7, r9
    addic r0, r10, 1
label8:
    bdnz label7
    adde r4, r4, r4
    adde r3, r3, r3
    blr
label9:
    li r4, 0
    li r3, 0
    blr
}

// Division with sign
asm void __div2i(void) {
    nofralloc
    stwu r1, -16(r1)
    clrrwi. r9, r3, 31
    beq label1
    subfic r4, r4, 0
    subfze r3, r3
label1:
    stw r9, 8(r1)
    clrrwi. r10, r5, 31
    beq label2
    subfic r6, r6, 0
    subfze r5, r5
label2:
    stw r10, 12(r1)
    cmpwi r3, 0
    cntlzw r0, r3
    cntlzw r9, r4
    bne label3
    addi r0, r9, 32
label3:
    cmpwi r5, 0
    cntlzw r9, r5
    cntlzw r10, r6
    bne label4
    addi r9, r10, 32
label4:
    cmpw r0, r9
    subfic r10, r0, 64
    bgt label12
    addi r9, r9, 1
    subfic r9, r9, 64
    add r0, r0, r9
    subf r9, r9, r10
    mtctr r9
    cmpwi r9, 32
    subi r7, r9, 32
    blt label5
    srw r8, r3, r7
    li r7, 0
    b label6
label5:
    srw r8, r4, r9
    subfic r7, r9, 32
    slw r7, r3, r7
    or r8, r8, r7
    srw r7, r3, r9
label6:
    cmpwi r0, 32
    subic r9, r0, 32
    blt label7
    slw r3, r4, r9
    li r4, 0
    b label8
label7:
    slw r3, r3, r0
    subfic r9, r0, 32
    srw r9, r4, r9
    or r3, r3, r9
    slw r4, r4, r0
label8:
    li r10, -1
    addic r7, r7, 0
label9:
    adde r4, r4, r4
    adde r3, r3, r3
    adde r8, r8, r8
    adde r7, r7, r7
    subfc r0, r6, r8
    subfe. r9, r5, r7
    blt label10
    mr r8, r0
    mr r7, r9
    addic r0, r10, 1
label10:
    bdnz label9
    adde r4, r4, r4
    adde r3, r3, r3
    lwz r9, 8(r1)
    lwz r10, 12(r1)
    xor. r7, r9, r10
    beq label11
    cmpwi r9, 0
    subfic r4, r4, 0
    subfze r3, r3
label11:
    b label13
label12:
    li r4, 0
    li r3, 0
label13:
    addi r1, r1, 16
    blr
}

// Remainder without sign
asm void __mod2u(void) {
    nofralloc
    cmpwi r3, 0
    cntlzw r0, r3
    cntlzw r9, r4
    bne label1
    addi r0, r9, 32
label1:
    cmpwi r5, 0
    cntlzw r9, r5
    cntlzw r10, r6
    bne label2
    addi r9, r10, 32
label2:
    cmpw r0, r9
    subfic r10, r0, 64
    bgt label9
    addi r9, r9, 1
    subfic r9, r9, 64
    add r0, r0, r9
    subf r9, r9, r10
    mtctr r9
    cmpwi r9, 32
    subi r7, r9, 32
    blt label3
    srw r8, r3, r7
    li r7, 0
    b label4
label3:
    srw r8, r4, r9
    subfic r7, r9, 32
    slw r7, r3, r7
    or r8, r8, r7
    srw r7, r3, r9
label4:
    cmpwi r0, 32
    subic r9, r0, 32
    blt label5
    slw r3, r4, r9
    li r4, 0
    b label6
label5:
    slw r3, r3, r0
    subfic r9, r0, 32
    srw r9, r4, r9
    or r3, r3, r9
    slw r4, r4, r0
label6:
    li r10, -1
    addic r7, r7, 0
label7:
    adde r4, r4, r4
    adde r3, r3, r3
    adde r8, r8, r8
    adde r7, r7, r7
    subfc r0, r6, r8
    subfe. r9, r5, r7
    blt label8
    mr r8, r0
    mr r7, r9
    addic r0, r10, 1
label8:
    bdnz label7
    mr r4, r8
    mr r3, r7
    blr
label9:
    blr
}

// Remainder with sign
asm void __mod2i(void) {
    nofralloc
    cmpwi cr7, r3, 0
    bge cr7, label1
    subfic r4, r4, 0
    subfze r3, r3
label1:
    cmpwi r5, 0
    bge label2
    subfic r6, r6, 0
    subfze r5, r5
label2:
    cmpwi r3, 0
    cntlzw r0, r3
    cntlzw r9, r4
    bne label3
    addi r0, r9, 32
label3:
    cmpwi r5, 0
    cntlzw r9, r5
    cntlzw r10, r6
    bne label4
    addi r9, r10, 32
label4:
    cmpw r0, r9
    subfic r10, r0, 64
    bgt label11
    addi r9, r9, 1
    subfic r9, r9, 64
    add r0, r0, r9
    subf r9, r9, r10
    mtctr r9
    cmpwi r9, 32
    subi r7, r9, 32
    blt label5
    srw r8, r3, r7
    li r7, 0
    b label6
label5:
    srw r8, r4, r9
    subfic r7, r9, 32
    slw r7, r3, r7
    or r8, r8, r7
    srw r7, r3, r9
label6:
    cmpwi r0, 32
    subic r9, r0, 32
    blt label7
    slw r3, r4, r9
    li r4, 0
    b label8
label7:
    slw r3, r3, r0
    subfic r9, r0, 32
    srw r9, r4, r9
    or r3, r3, r9
    slw r4, r4, r0
label8:
    li r10, -1
    addic r7, r7, 0
label9:
    adde r4, r4, r4
    adde r3, r3, r3
    adde r8, r8, r8
    adde r7, r7, r7
    subfc r0, r6, r8
    subfe. r9, r5, r7
    blt label10
    mr r8, r0
    mr r7, r9
    addic r0, r10, 1
label10:
    bdnz label9
    mr r4, r8
    mr r3, r7
label11:
    bge cr7, label12
    subfic r4, r4, 0
    subfze r3, r3
label12:
    blr
}

// Shift to the left
asm void __shl2i(void) {
    nofralloc
    subfic r8, r5, 32
    subic r9, r5, 32
    slw r3, r3, r5
    srw r10, r4, r8
    or r3, r3, r10
    slw r10, r4, r9
    or r3, r3, r10
    slw r4, r4, r5
    blr
}

// To a double
asm void __cvt_sll_dbl(void) {
    nofralloc
    stwu r1, -16(r1)
    clrrwi. r5, r3, 31
    beq label1
    subfic r4, r4, 0
    subfze r3, r3
label1:
    or. r7, r3, r4
    li r6, 0
    beq label4
    cntlzw r7, r3
    cntlzw r8, r4
    extlwi r9, r7, 5, 26
    srawi r9, r9, 31
    and r9, r9, r8
    add r7, r7, r9
    subfic r8, r7, 32
    subic r9, r7, 32
    slw r3, r3, r7
    srw r10, r4, r8
    or r3, r3, r10
    slw r10, r4, r9
    or r3, r3, r10
    slw r4, r4, r7
    subf r6, r7, r6
    clrlwi r7, r4, 21
    cmpwi r7, 0x400
    addi r6, r6, 0x43e
    blt label3
    bgt label2
    rlwinm. r7, r4, 0, 20, 20
    beq label3
label2:
    addic r4, r4, 0x800
    addze r3, r3
    addze r6, r6
label3:
    rotrwi r4, r4, 11
    rlwimi r4, r3, 21, 0, 10
    extrwi r3, r3, 20, 1
    slwi r6, r6, 20
    or r3, r6, r3
    or r3, r5, r3
label4:
    stw r3, 8(r1)
    stw r4, 12(r1)
    lfd f1, 8(r1)
    addi r1, r1, 16
    blr
}

// From a double, with sign
asm void __cvt_dbl_usll(void) {
    nofralloc
    stwu r1, -16(r1)
    stfd f1, 8(r1)
    lwz r3, 8(r1)
    lwz r4, 12(r1)
    extrwi r5, r3, 11, 1
    cmplwi r5, 0x3ff
    bge label1
    li r3, 0
    li r4, 0
    b label6
label1:
    mr r6, r3
    clrlwi r3, r3, 12
    oris r3, r3, 16
    subi r5, r5, 0x433
    cmpwi r5, 0
    bge label2
    neg r5, r5
    subfic r8, r5, 32
    subic r9, r5, 32
    srw r4, r4, r5
    slw r10, r3, r8
    or r4, r4, r10
    srw r10, r3, r9
    or r4, r4, r10
    srw r3, r3, r5
    b label5
label2:
    cmpwi r5, 10
    ble+ label4
    clrrwi. r6, r6, 31
    beq label3
    lis r3, 0x8000
    li r4, 0
    b label6
label3:
    lis r3, 0x7fff
    ori r3, r3, 0xffff
    li r4, -1
    b label6
label4:
    subfic r8, r5, 32
    subic r9, r5, 32
    slw r3, r3, r5
    srw r10, r4, r8
    or r3, r3, r10
    slw r10, r4, r9
    or r3, r3, r10
    slw r4, r4, r5
label5:
    clrrwi. r6, r6, 31
    beq label6
    subfic r4, r4, 0
    subfze r3, r3
label6:
    addi r1, r1, 16
    blr
}

// From a double, without sign
asm void __cvt_dbl_ull(void) {
    nofralloc
    stwu r1, -16(r1)
    stfd f1, 8(r1)
    lwz r3, 8(r1)
    lwz r4, 12(r1)
    extrwi r5, r3, 11, 1
    cmplwi r5, 0x3ff
    bge label2
label1:
    li r3, 0
    li r4, 0
    b label5
label2:
    clrrwi. r6, r3, 31
    bne label1
    clrlwi r3, r3, 12
    oris r3, r3, 16
    subi r5, r5, 0x433
    cmpwi r5, 0
    bge label3
    neg r5, r5
    subfic r8, r5, 32
    subic r9, r5, 32
    srw r4, r4, r5
    slw r10, r3, r8
    or r4, r4, r10
    srw r10, r3, r9
    or r4, r4, r10
    srw r3, r3, r5
    b label5
label3:
    cmpwi r5, 11
    ble+ label4
    li r3, -1
    li r4, -1
    b label5
label4:
    subfic r8, r5, 32
    subic r9, r5, 32
    slw r3, r3, r5
    srw r10, r4, r8
    or r3, r3, r10
    slw r10, r4, r9
    or r3, r3, r10
    slw r4, r4, r5
label5:
    addi r1, r1, 16
    blr
}
