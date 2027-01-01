#include "revolution/os/OSReset.h"
#include "trk.h"

extern u32 _db_stack_addr;
extern u8 gTRKInterruptVectorTable[];

#define LOCKED_CACHE_SIZE 0x4000

// The exceptions that the program wants to leave to the debugger, one in each bit
#define EXCEPTION_MASK 0x44

static u32 sLockedCache;

static u32 sVectorOffsets[15] = {
    0x0100, // System reset
    0x0200, // Machine check
    0x0300, // Data storage
    0x0400, // Instruction storage
    0x0500, // External interrupt
    0x0600, // Alignment
    0x0700, // Program
    0x0800, // Floating point unavailable
    0x0900, // Decrementer
    0x0C00, // System call
    0x0D00, // Trace
    0x0F00, // Performance monitor
    0x1300, // Instruction breakpoint
    0x1400, // System management
    0x1700, // Thermal management
};

// Saves the registers, and goes to the stack of the debugger. r5 is the hardware. In the case of an error it uses r3 as
// the address of the registers, but r3 is already the result of the function.
asm void InitMetroTRK(void) {
    nofralloc
    subi r1, r1, 4
    stw r3, 0(r1)
    lis r3, gTRKCPUState@h
    ori r3, r3, gTRKCPUState@l
    stmw r0, TRKCpu.gpr[0](r3)
    lwz r4, 0(r1)
    addi r1, r1, 4
    stw r1, TRKCpu.gpr[1](r3)
    stw r4, TRKCpu.gpr[3](r3)
    mflr r4
    stw r4, TRKCpu.lr(r3)
    stw r4, TRKCpu.pc(r3)
    mfcr r4
    stw r4, TRKCpu.cr(r3)
    mfmsr r4
    ori r3, r4, 0x8000
    xori r3, r3, 0x8000
    mtmsr r3
    mtsrr1 r4
    bl TRKSaveExtended1Block
    lis r3, gTRKCPUState@h
    ori r3, r3, gTRKCPUState@l
    lmw r0, TRKCpu.gpr[0](r3)
    li r0, 0
    mtspr 1010, r0
    mtspr 1013, r0
    lis r1, _db_stack_addr@h
    ori r1, r1, _db_stack_addr@l
    mr r3, r5
    bl InitMetroTRKCommTable
    cmpwi r3, 1
    bne label1
    lwz r4, 132(r3)
    mtlr r4
    lmw r0, 0(r3)
    blr
label1:
    b TRK_main
    blr
}

// The same, with the network adapter
asm void InitMetroTRK_BBA(void) {
    nofralloc
    subi r1, r1, 4
    stw r3, 0(r1)
    lis r3, gTRKCPUState@h
    ori r3, r3, gTRKCPUState@l
    stmw r0, TRKCpu.gpr[0](r3)
    lwz r4, 0(r1)
    addi r1, r1, 4
    stw r1, TRKCpu.gpr[1](r3)
    stw r4, TRKCpu.gpr[3](r3)
    mflr r4
    stw r4, TRKCpu.lr(r3)
    stw r4, TRKCpu.pc(r3)
    mfcr r4
    stw r4, TRKCpu.cr(r3)
    mfmsr r4
    ori r3, r4, 0x8000
    mtmsr r3
    mtsrr1 r4
    bl TRKSaveExtended1Block
    lis r3, gTRKCPUState@h
    ori r3, r3, gTRKCPUState@l
    lmw r0, TRKCpu.gpr[0](r3)
    li r0, 0
    mtspr 1010, r0
    mtspr 1013, r0
    lis r1, _db_stack_addr@h
    ori r1, r1, _db_stack_addr@l
    li r3, 2
    bl InitMetroTRKCommTable
    cmpwi r3, 1
    bne label1
    lwz r4, 132(r3)
    mtlr r4
    lmw r0, 0(r3)
    blr
label1:
    b TRK_main
    blr
}

void EnableMetroTRKInterrupts(void) {
    TRKEnableExiInterrupts();
}

u32 TRKTranslateAddress(u32 address) {
    if (address >= sLockedCache) {
        if (address < sLockedCache + LOCKED_CACHE_SIZE && (gTRKCPUState.dbat[6] & 3) != 0) {
            return address;
        }
    }
    if (address < 0x03000000) { // MEM1
        return (address & 0x3FFFFFFF) | 0x80000000;
    }
    if ((const void*)address >= (const void*)0x10000000) { // MEM2
        if ((const void*)address < (const void*)0x1C000000) {
            return (address & 0x3FFFFFFF) | 0x90000000;
        }
    }
    return address;
}

void TRKCopyVector(u32 offset) {
    void* vector = (void*)TRKTranslateAddress(offset);
    TRKCopyMemory(vector, (void*)(gTRKInterruptVectorTable + offset), 0x100);
    TRKFlushCache((u32)vector, 0x100);
}

void TRKCopyVectors(void) {
    u32 address = sLockedCache;
    u32* offsets;
    int i;
    u32 mask;
    if (address <= EXCEPTION_MASK && address + LOCKED_CACHE_SIZE > EXCEPTION_MASK && gTRKCPUState.dbat[6] & 3) {
        address = EXCEPTION_MASK;
    } else {
        address = 0x80000000 + EXCEPTION_MASK;
    }
    i = 0;
    mask = *(u32*)address;
    offsets = sVectorOffsets;
    do {
        if ((mask & (1 << i)) && i != 4) {
            TRKCopyVector(offsets[i]);
        }
        i++;
    } while (i <= 14);
}

int TRKInitializeTarget(void) {
    gTRKState.isStopped = TRUE;
    gTRKState.msr = TRKGetMsr();
    sLockedCache = 0xE0000000;
    return TRK_OK;
}

void TRKResetSystem(void) {
    OSResetSystem(FALSE, 0, FALSE);
}
