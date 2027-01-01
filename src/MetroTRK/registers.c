#include "trk.h"

// The registers by their numbers, because the 750 does not have all of them, or only the console has them

asm void TRKSaveExtended1Block() {
    nofralloc
    lis r2, gTRKCPUState@h
    ori r2, r2, gTRKCPUState@l
    mfsr r16, 0
    mfsr r17, 1
    mfsr r18, 2
    mfsr r19, 3
    mfsr r20, 4
    mfsr r21, 5
    mfsr r22, 6
    mfsr r23, 7
    mfsr r24, 8
    mfsr r25, 9
    mfsr r26, 10
    mfsr r27, 11
    mfsr r28, 12
    mfsr r29, 13
    mfsr r30, 14
    mfsr r31, 15
    stmw r16, TRKCpu.sr[0](r2)
    mftb r27, 268
    mftb r28, 269
    mfspr r29, 1008
    mfspr r30, 1009
    mfsrr1 r31
    stmw r27, TRKCpu.tbl(r2)
    mfspr r15, 287
    mfibatu r16, 0
    mfibatl r17, 0
    mfibatu r18, 1
    mfibatl r19, 1
    mfibatu r20, 2
    mfibatl r21, 2
    mfibatu r22, 3
    mfibatl r23, 3
    mfdbatu r24, 0
    mfdbatl r25, 0
    mfdbatu r26, 1
    mfdbatl r27, 1
    mfdbatu r28, 2
    mfdbatl r29, 2
    mfdbatu r30, 3
    mfdbatl r31, 3
    stmw r15, TRKCpu.pvr(r2)
    mfspr r24, 560
    mfspr r25, 561
    mfspr r26, 562
    mfspr r27, 563
    mfspr r28, 564
    mfspr r29, 565
    mfspr r30, 566
    mfspr r31, 567
    stmw r24, TRKCpu.tlb[0](r2)
    mfsdr1 r22
    mfdar r23
    mfdsisr r24
    mfsprg r25, 0
    mfsprg r26, 1
    mfsprg r27, 2
    mfsprg r28, 3
    mfdec r29
    mfspr r30, 1010
    mfear r31
    stmw r22, TRKCpu.sdr1(r2)
    mfspr r24, 1013
    mfspr r25, 953
    mfspr r26, 954
    mfspr r27, 957
    mfspr r28, 958
    mfspr r29, 955
    mfspr r30, 952
    mfspr r31, 956
    stmw r24, TRKCpu.dabr(r2)
    mfspr r29, 567
    mfspr r30, 568
    mfspr r31, 569
    stmw r29, TRKCpu.thrm[0](r2)
    mfspr r30, 1019
    mfspr r31, 1017
    stmw r30, TRKCpu.ictc(r2)
    mfsrr0 r16
    stw r16, TRKCpu.userMonitor[0](r2)
    mfspr r17, 570
    stw r17, TRKCpu.userMonitor[1](r2)
    mfspr r25, 936
    mfspr r26, 937
    mfspr r27, 938
    mfspr r28, 939
    mfspr r29, 940
    mfspr r30, 941
    mfspr r31, 942
    stmw r25, TRKCpu.userMonitor[2](r2)
    mfspr r25, 571
    mfspr r26, 572
    mfspr r27, 573
    mfspr r28, 574
    mfspr r29, 575
    mfspr r30, 920
    mfspr r31, 1011
    stmw r25, TRKCpu.userMonitor[9](r2)
    mfspr r20, 912
    mfspr r21, 913
    mfspr r22, 914
    mfspr r23, 915
    mfspr r24, 916
    mfspr r25, 917
    mfspr r26, 918
    mfspr r27, 919
    mfspr r28, 920
    mfspr r29, 921
    mfspr r30, 922
    mfspr r31, 923
    stmw r20, TRKCpu.gqr[0](r2)
    blr
}

asm void TRKRestoreExtended1Block() {
    nofralloc
    lis r2, gTRKCPUState@h
    ori r2, r2, gTRKCPUState@l
    lis r5, gTRKRestoreFlags@h
    ori r5, r5, gTRKRestoreFlags@l
    lbz r3, 0(r5)
    lbz r6, 1(r5)
    li r0, 0
    stb r0, 0(r5)
    stb r0, 1(r5)
    cmpwi r3, 0
    beq label1
    lwz r24, TRKCpu.tbl(r2)
    lwz r25, TRKCpu.tbu(r2)
    mttbl r24
    mttbu r25
label1:
    lmw r20, TRKCpu.gqr[0](r2)
    mtspr 912, r20
    mtspr 913, r21
    mtspr 914, r22
    mtspr 915, r23
    mtspr 916, r24
    mtspr 917, r25
    mtspr 918, r26
    mtspr 919, r27
    mtspr 920, r28
    mtspr 922, r30
    mtspr 923, r31
    b label2
label2:
    lmw r19, TRKCpu.dabr(r2)
    mtspr 1013, r19
    mtspr 953, r20
    mtspr 954, r21
    mtspr 957, r22
    mtspr 958, r23
    mtspr 955, r24
    mtspr 952, r25
    mtspr 956, r26
    mtspr 1019, r30
    mtspr 1017, r31
    b label3
label3:
    lmw r16, TRKCpu.sr[0](r2)
    mtsr 0, r16
    mtsr 1, r17
    mtsr 2, r18
    mtsr 3, r19
    mtsr 4, r20
    mtsr 5, r21
    mtsr 6, r22
    mtsr 7, r23
    mtsr 8, r24
    mtsr 9, r25
    mtsr 10, r26
    mtsr 11, r27
    mtsr 12, r28
    mtsr 13, r29
    mtsr 14, r30
    mtsr 15, r31
    lmw r12, TRKCpu.hid0(r2)
    mtspr 1008, r12
    mtspr 1009, r13
    mtsrr1 r14
    mtspr 287, r15
    mtibatu 0, r16
    mtibatl 0, r17
    mtibatu 1, r18
    mtibatl 1, r19
    mtibatu 2, r20
    mtibatl 2, r21
    mtibatu 3, r22
    mtibatl 3, r23
    mtdbatu 0, r24
    mtdbatl 0, r25
    mtdbatu 1, r26
    mtdbatl 1, r27
    mtdbatu 2, r28
    mtdbatl 2, r29
    mtdbatu 3, r30
    mtdbatl 3, r31
    lmw r22, TRKCpu.sdr1(r2)
    mtsdr1 r22
    mtdar r23
    mtdsisr r24
    mtsprg 0, r25
    mtsprg 1, r26
    mtsprg 2, r27
    mtsprg 3, r28
    mtspr 1010, r30
    mtear r31
    blr
}
