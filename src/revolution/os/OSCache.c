#include "revolution/os/OSCache.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/base/PPCArch.h"
#include "revolution/db.h"

#define HID0_ICE 0x8000
#define HID0_DCE 0x4000
#define L2CR_L2E 0x80000000
#define L2CR_L2I 0x00200000
#define L2CR_L2IP 0x00000001
#define HID2_DCHERR 0x00800000
#define HID2_DNCERR 0x00400000
#define HID2_DCMERR 0x00200000
#define HID2_DQOERR 0x00100000
#define HID2_DMA_ERRORS (HID2_DCHERR | HID2_DNCERR | HID2_DCMERR | HID2_DQOERR)
#define SRR1_DMA_BIT 0x00200000
#define MSR_IR_DR 0x30

void OSReport(const char* msg, ...);
void OSDumpContext(OSContext* context);

static char L2InvalidateWarning[] = ">>> L2 INVALIDATE : SHOULD NEVER HAPPEN\n";

static void L2Disable(void) {
    __sync();
    PPCMtl2cr(PPCMfl2cr() & ~L2CR_L2E);
    __sync();
}

static void L2GlobalInvalidate(void) {
    L2Disable();
    PPCMtl2cr(PPCMfl2cr() | L2CR_L2I);
    while (PPCMfl2cr() & L2CR_L2IP) {
    }
    PPCMtl2cr(PPCMfl2cr() & ~L2CR_L2I);
    while (PPCMfl2cr() & L2CR_L2IP) {
        DBPrintf(L2InvalidateWarning);
    }
}

asm void DCEnable(void) {
    nofralloc
    sync
    mfspr r3, HID0
    ori r3, r3, 0x4000
    mtspr HID0, r3
    blr
}

asm void DCInvalidateRange(register void* addr, register u32 nBytes) {
    nofralloc
    cmplwi nBytes, 0
    blelr
    clrlwi r5, addr, 27
    add nBytes, nBytes, r5
    addi nBytes, nBytes, 31
    srwi nBytes, nBytes, 5
    mtctr nBytes
@next_line:
    dcbi r0, addr
    addi addr, addr, 32
    bdnz @next_line
    blr
}

asm void DCFlushRange(register void* addr, register u32 nBytes) {
    nofralloc
    cmplwi nBytes, 0
    blelr
    clrlwi r5, addr, 27
    add nBytes, nBytes, r5
    addi nBytes, nBytes, 31
    srwi nBytes, nBytes, 5
    mtctr nBytes
@next_line:
    dcbf r0, addr
    addi addr, addr, 32
    bdnz @next_line
    sc
    blr
}

asm void DCStoreRange(register void* addr, register u32 nBytes) {
    nofralloc
    cmplwi nBytes, 0
    blelr
    clrlwi r5, addr, 27
    add nBytes, nBytes, r5
    addi nBytes, nBytes, 31
    srwi nBytes, nBytes, 5
    mtctr nBytes
@next_line:
    dcbst r0, addr
    addi addr, addr, 32
    bdnz @next_line
    sc
    blr
}

asm void DCFlushRangeNoSync(register void* addr, register u32 nBytes) {
    nofralloc
    cmplwi nBytes, 0
    blelr
    clrlwi r5, addr, 27
    add nBytes, nBytes, r5
    addi nBytes, nBytes, 31
    srwi nBytes, nBytes, 5
    mtctr nBytes
@next_line:
    dcbf r0, addr
    addi addr, addr, 32
    bdnz @next_line
    blr
}

asm void DCStoreRangeNoSync(register void* addr, register u32 nBytes) {
    nofralloc
    cmplwi nBytes, 0
    blelr
    clrlwi r5, addr, 27
    add nBytes, nBytes, r5
    addi nBytes, nBytes, 31
    srwi nBytes, nBytes, 5
    mtctr nBytes
@next_line:
    dcbst r0, addr
    addi addr, addr, 32
    bdnz @next_line
    blr
}

asm void DCZeroRange(register void* addr, register u32 nBytes) {
    nofralloc
    cmplwi nBytes, 0
    blelr
    clrlwi r5, addr, 27
    add nBytes, nBytes, r5
    addi nBytes, nBytes, 31
    srwi nBytes, nBytes, 5
    mtctr nBytes
@next_line:
    dcbz r0, addr
    addi addr, addr, 32
    bdnz @next_line
    blr
}

asm void ICInvalidateRange(register void* addr, register u32 nBytes) {
    nofralloc
    cmplwi nBytes, 0
    blelr
    clrlwi r5, addr, 27
    add nBytes, nBytes, r5
    addi nBytes, nBytes, 31
    srwi nBytes, nBytes, 5
    mtctr nBytes
@next_line:
    icbi r0, addr
    addi addr, addr, 32
    bdnz @next_line
    sync
    isync
    blr
}

asm void ICFlashInvalidate(void) {
    nofralloc
    mfspr r3, HID0
    ori r3, r3, 0x800
    mtspr HID0, r3
    blr
}

asm void ICEnable(void) {
    nofralloc
    isync
    mfspr r3, HID0
    ori r3, r3, 0x8000
    mtspr HID0, r3
    blr
}

asm void __LCEnable(void) {
    nofralloc
    mfmsr r5
    ori r5, r5, 0x1000
    mtmsr r5
    lis r3, 0x8000
    li r4, 0x400
    mtctr r4
@touch:
    dcbt r0, r3
    dcbst r0, r3
    addi r3, r3, 32
    bdnz @touch
    mfspr r4, 920
    oris r4, r4, 0x100F
    mtspr 920, r4
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    lis r3, 0xE000
    ori r3, r3, 0x2
    mtdbatl 3, r3
    ori r3, r3, 0x1FE
    mtdbatu 3, r3
    isync
    lis r3, 0xE000
    li r6, 0x200
    mtctr r6
    li r6, 0
@zero:
    dcbz_l r6, r3
    addi r3, r3, 32
    bdnz @zero
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    blr
}

void LCEnable(void) {
    BOOL level = OSDisableInterrupts();
    __LCEnable();
    OSRestoreInterrupts(level);
}

asm void LCDisable(void) {
    nofralloc
    lis r3, 0xE000
    li r4, 0x200
    mtctr r4
@drop:
    dcbi r0, r3
    addi r3, r3, 32
    bdnz @drop
    mfspr r4, 920
    rlwinm r4, r4, 0, 4, 2
    mtspr 920, r4
    blr
}

asm void LCLoadBlocks(register void* destTag, register void* srcAddr, register u32 numBlocks) {
    nofralloc
    rlwinm r6, numBlocks, 30, 27, 31
    clrlwi srcAddr, srcAddr, 3
    or r6, r6, srcAddr
    mtspr DMA_U, r6
    rlwinm r6, numBlocks, 2, 28, 29
    or r6, r6, destTag
    ori r6, r6, 0x12
    mtspr DMA_L, r6
    blr
}

asm void LCStoreBlocks(register void* destAddr, register void* srcTag, register u32 numBlocks) {
    nofralloc
    rlwinm r6, numBlocks, 30, 27, 31
    clrlwi destAddr, destAddr, 3
    or r6, r6, destAddr
    mtspr DMA_U, r6
    rlwinm r6, numBlocks, 2, 28, 29
    or r6, r6, srcTag
    ori r6, r6, 0x2
    mtspr DMA_L, r6
    blr
}

u32 LCStoreData(void* destAddr, void* srcAddr, u32 nBytes) {
    u32 blocks = (nBytes + 31) / 32;
    u32 transfers = (blocks + 127) / 128;

    while (blocks != 0) {
        if (blocks < 128) {
            LCStoreBlocks(destAddr, srcAddr, blocks);
            blocks = 0;
        } else {
            LCStoreBlocks(destAddr, srcAddr, 0);
            blocks -= 128;
            destAddr = (u8*)destAddr + 4096;
            srcAddr = (u8*)srcAddr + 4096;
        }
    }
    return transfers;
}

asm u32 LCQueueLength(void) {
    nofralloc
    mfspr r4, 920
    rlwinm r3, r4, 8, 28, 31
    blr
}

asm void LCQueueWait(register u32 len) {
    nofralloc
@wait:
    mfspr r4, 920
    rlwinm r4, r4, 8, 28, 31
    cmpw r4, len
    bgt @wait
    blr
}

void DMAErrorHandler(OSError error, OSContext* context, ...) {
    u32 hid2 = PPCMfhid2();

    OSReport("Machine check received\n");
    OSReport("HID2 = 0x%x   SRR1 = 0x%x\n", hid2, context->srr1);

    if (!(hid2 & HID2_DMA_ERRORS) || !(context->srr1 & SRR1_DMA_BIT)) {
        OSReport("Machine check was not DMA/locked cache related\n");
        OSDumpContext(context);
        PPCHalt();
    }

    OSReport("DMAErrorHandler(): An error occurred while processing DMA.\n");
    OSReport("The following errors have been detected and cleared :\n");

    if (hid2 & HID2_DCHERR) {
        OSReport("\t- Requested a locked cache tag that was already in the cache\n");
    }
    if (hid2 & HID2_DNCERR) {
        OSReport("\t- DMA attempted to access normal cache\n");
    }
    if (hid2 & HID2_DCMERR) {
        OSReport("\t- DMA missed in data cache\n");
    }
    if (hid2 & HID2_DQOERR) {
        OSReport("\t- DMA queue overflowed\n");
    }

    PPCMthid2(hid2);
}

void __OSCacheInit(void) {
    if (!(PPCMfhid0() & HID0_ICE)) {
        ICEnable();
        DBPrintf("L1 i-caches initialized\n");
    }
    if (!(PPCMfhid0() & HID0_DCE)) {
        DCEnable();
        DBPrintf("L1 d-caches initialized\n");
    }

    if (!(PPCMfl2cr() & L2CR_L2E)) {
        u32 msr = PPCMfmsr();
        __sync();
        PPCMtmsr(MSR_IR_DR);
        __sync();
        L2Disable();
        L2GlobalInvalidate();
        PPCMtmsr(msr);
        PPCMtl2cr((PPCMfl2cr() | L2CR_L2E) & ~L2CR_L2I);
        DBPrintf("L2 cache initialized\n");
    }

    OSSetErrorHandler(OS_ERROR_MACHINE_CHECK, (OSErrorHandler)DMAErrorHandler);
    DBPrintf("Locked cache machine check handler installed\n");
}
