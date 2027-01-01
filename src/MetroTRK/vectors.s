.include "macros.inc"

# The code that TRKCopyVectors() puts in the exception vectors. Each vector goes to TRKInterruptHandler() with the
# number of the exception in r3, and with the address translation enabled. SPRG1, SPRG2 and SPRG3 keep r2, r3 and r4.

.macro enter_debugger exception
    mtsprg 1, r2
    mtsprg 2, r3
    mtsprg 3, r4
    mfsrr0 r2
    mfsrr1 r4
    mfmsr r3
    ori r3, r3, 0x30
    mtsrr1 r3
    lis r3, TRKInterruptHandler@h
    ori r3, r3, TRKInterruptHandler@l
    mtsrr0 r3
    li r3, \exception
    rfi
.endm

# The 603e uses other registers in these exceptions, until the bit 17 of the MSR is 0
.macro enter_debugger_from_tlb_miss exception
    mtsprg 1, r2
    mfcr r2
    mtsprg 2, r2
    mfmsr r2
    andis. r2, r2, 2
    beq .Lnormal\@
    mfmsr r2
    xoris r2, r2, 2
    sync
    mtmsr r2
    sync
    mtsprg 1, r2
.Lnormal\@:
    mfsprg r2, 2
    mtcrf 255, r2
    mfsprg r2, 1
    enter_debugger \exception
.endm

.section .init, "ax"
.balign 4

.fn gTRKInterruptVectorTable, global
    .asciz "Metrowerks Target Resident Kernel for PowerPC"

.org 0x0100
    b TRKResetSystem

.org 0x0200
    mtsprg 1, r2
    mfsrr0 r2
    icbi r0, r2
    mfdar r2
    dcbi r0, r2
    mfsprg r2, 1
    enter_debugger 0x0200

.org 0x0300
    enter_debugger 0x0300

.org 0x0400
    enter_debugger 0x0400

.org 0x0500
    enter_debugger 0x0500

.org 0x0600
    enter_debugger 0x0600

.org 0x0700
    enter_debugger 0x0700

.org 0x0800
    enter_debugger 0x0800

.org 0x0900
    enter_debugger 0x0900

.org 0x0C00
    enter_debugger 0x0C00

.org 0x0D00
    enter_debugger 0x0D00

.org 0x0E00
    enter_debugger 0x0E00

.org 0x0F00
    b .Lperformance_monitor

.org 0x0F20
    enter_debugger 0x0F20
.Lperformance_monitor:
    enter_debugger 0x0F00

.org 0x1000
    enter_debugger_from_tlb_miss 0x1000

.org 0x1100
    enter_debugger_from_tlb_miss 0x1100

.org 0x1200
    enter_debugger_from_tlb_miss 0x1200

.org 0x1300
    enter_debugger 0x1300

.org 0x1400
    enter_debugger 0x1400

.org 0x1600
    enter_debugger 0x1600

.org 0x1700
    enter_debugger 0x1700

.org 0x1C00
    enter_debugger 0x1C00

.org 0x1D00
    enter_debugger 0x1D00

.org 0x1E00
    enter_debugger 0x1E00

.org 0x1F00
    enter_debugger 0x1F00
.endfn gTRKInterruptVectorTable

.global gTRKInterruptVectorTableEnd
gTRKInterruptVectorTableEnd:
