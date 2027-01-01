#include "revolution/os/OSThread.h"
#include "trk.h"

typedef struct MemoryRange {
    u8* start;
    u8* end;
    BOOL isReadable;
    BOOL isWritable;
} MemoryRange;

const MemoryRange gTRKMemMap[1] = {{(u8*)0, (u8*)-1, TRUE, TRUE}};

// The exceptions of MetroTRK itself, when it uses an address that the computer gave
typedef struct TRKExceptionStatus {
    struct {
        u32 pc;
        u32 instruction;
        u16 exceptionId;
    };
    u8 isInTrk;
    u8 hasException;
} TRKExceptionStatus;

typedef enum StepType {
    STEP_INTO = 0x00,
    STEP_INTO_RANGE = 0x01,
    STEP_OVER = 0x10,
    STEP_OVER_RANGE = 0x11,
} StepType;

typedef struct StepStatus {
    BOOL isActive;
    StepType type;
    u32 count;
    u32 start;
    u32 end;
} __attribute__((aligned(8))) StepStatus;

typedef unsigned char Vector[16];

u8 gTRKRestoreFlags[9] = {FALSE, FALSE};
static TRKExceptionStatus gTRKExceptionStatus = {{0, 0, 0}, TRUE, 0};
static StepStatus sStep = {FALSE, STEP_INTO, 0, 0};
static u16 sExceptionId = 0;
TRKBaseRegisters gTRKSaveState = {0};
Vector TRKvalue128_temp = {0};
TRKState gTRKState = {0};
TRKCpu gTRKCPUState = {0};

// Instructions to run from the memory, because the number of a register is part of them
#define NOP 0x60000000
#define BLR 0x4E800020
#define PSQ_ST(reg, address) (0xF0000000 | (reg << 21) | (address << 16))
#define PSQ_L(reg, address) (0xE0000000 | (reg << 21) | (address << 16))
#define STW(reg, address) (0x90000000 | (reg << 21) | (address << 16))
#define LWZ(reg, address) (0x80000000 | (reg << 21) | (address << 16))
#define STFD(reg, address) (0xD8000000 | (reg << 21) | (address << 16))
#define LFD(reg, address) (0xC8000000 | (reg << 21) | (address << 16))
#define MFSPR(reg, spr) (0x7C000000 | (reg << 21) | ((spr & 0xFE0) << 6) | ((spr & 0x1F) << 16) | 0x2A6)
#define MTSPR(spr, reg) (0x7C000000 | (reg << 21) | ((spr & 0xFE0) << 6) | ((spr & 0x1F) << 16) | 0x3A6)

#define TRAP_INSTRUCTION 0x0FE00000 // Of trap.c

#define SPR_GQR0 912
#define SPR_HID2 920
#define SPR_FPECR 1022

static void GetThreadInfo(int* count, int* currentIndex);
static int AccessSpr(void* value, u32 spr, BOOL isRead);
static int AccessPaired(void* value, u32 reg, BOOL isRead);
static int AccessFloat(void* value, u32 reg, BOOL isRead);
static int RunAccess(void* value, u32* instructions, BOOL isRead);
static BOOL CheckStep();
static void TRKExceptionHandler(u16 exceptionId);
void ReadFpscr(register f64* value);
void WriteFpscr(register f64* value);

inline int ReadInstruction(void* instruction, u32 address) {
    int error;
    u32 size = 4;
    error = TRKAccessMemory(instruction, address, &size, FALSE, TRUE);
    if (error == TRK_OK && size != 4) {
        error = TRK_ERROR_MEMORY;
    }
    return error;
}

// The trace exception happens after each instruction
inline int EnableTrace(BOOL isEnabled) {
    if (isEnabled) {
        gTRKCPUState.msr = ((gTRKCPUState.msr | 0x400) & ~0x8000);
    } else {
        gTRKCPUState.msr = ((gTRKCPUState.msr & ~0x400) | 0x8000);
    }
    return TRK_OK;
}

inline BOOL IsStepDone() {
    BOOL isDone = TRUE;
    if (sStep.isActive && ((u16)gTRKCPUState.exceptionId) == 0xD00) {
        switch (sStep.type) {
        case STEP_INTO:
            if (sStep.count > 0) {
                isDone = FALSE;
            }
            break;
        case STEP_INTO_RANGE:
            if (gTRKCPUState.pc >= sStep.start && gTRKCPUState.pc <= sStep.end) {
                isDone = FALSE;
            }
            break;
        default:
            break;
        }
    }
    return isDone;
}

inline int DoStep() {
    sStep.isActive = TRUE;
    EnableTrace(TRUE);
    if (sStep.type == STEP_INTO || sStep.type == STEP_OVER) {
        sStep.count--;
    }
    TRKTargetSetStopped(FALSE);
    return TRK_OK;
}

inline u8 ReadByte(const void* address) {
    u32 word = (u32)address & ~3;
    return (*(u32*)word >> ((3 - ((u32)address - word)) * 8)) & 0xFF;
}

inline void WriteByte(void* address, u8 value) {
    u32 word = (u32)address & ~3;
    u32 offset = (u32)address - word;
    u32 old = *(u32*)word;
    u32 mask = 0xFF << ((3 - offset) * 8);
    *(u32*)word = (old & ~mask) | ((value << ((3 - offset) * 8)) & mask);
}

asm u32 TRKGetMsr() {
    nofralloc
    mfmsr r3
    blr
}

asm void TRKSetMsr(register u32 msr) {
    nofralloc
    mtmsr r3
    blr
}

static int CheckMemory(const void* address, u32 size, BOOL isWrite) {
    int error = TRK_ERROR_MEMORY;
    const u8* start;
    const u8* end;
    s32 i;
    start = (const u8*)address;
    end = ((const u8*)address + (size - 1));
    if (end < start) {
        return TRK_ERROR_MEMORY;
    }
    for (i = 0; i < (s32)(sizeof(gTRKMemMap) / sizeof(MemoryRange)); i++) {
        if ((start <= (const u8*)gTRKMemMap[i].end) && (end >= (const u8*)gTRKMemMap[i].start)) {
            if (((isWrite == FALSE) && !gTRKMemMap[i].isReadable) ||
                ((isWrite == TRUE) && !gTRKMemMap[i].isWritable)) {
                error = TRK_ERROR_MEMORY;
            } else {
                error = TRK_OK;
                if (start < (const u8*)gTRKMemMap[i].start) {
                    error = CheckMemory(start, (u32)((const u8*)gTRKMemMap[i].start - start), isWrite);
                }
                if ((error == TRK_OK) && (end > (const u8*)gTRKMemMap[i].end)) {
                    error = CheckMemory((const u8*)gTRKMemMap[i].end, (u32)(end - (const u8*)gTRKMemMap[i].end),
                                        isWrite);
                }
            }
            break;
        }
    }
    return error;
}

// Each side can have its own address translation
static void CopyWithMsr(register void* dst, register const void* src, int size, u32 dstMsr, u32 srcMsr) {
    u32 savedMsr;
    const u8* from = src;
    u8* to = dst;
    u8 value;
    savedMsr = TRKGetMsr();
    while (size != 0) {
        TRKSetMsr(srcMsr);
        value = ReadByte(from);
        asm { sync }
        TRKSetMsr(dstMsr);
        WriteByte(to, value);
        asm { sync }
        from++;
        to++;
        size--;
    }
    TRKSetMsr(savedMsr);
}

int TRKAccessMemory(void* data, u32 address, u32* size, BOOL isSystem, BOOL isRead) {
    int error;
    u32 msr;
    void* memory;
    u32 memoryMsr;
    TRKExceptionStatus savedStatus = gTRKExceptionStatus;
    gTRKExceptionStatus.hasException = FALSE;
    memory = (void*)TRKTranslateAddress(address);
    error = CheckMemory(memory, *size, isRead == FALSE);
    if (error != TRK_OK) {
        *size = 0;
    } else {
        msr = TRKGetMsr();
        memoryMsr = msr | gTRKCPUState.msr & 0x10;
        if (isRead) {
            CopyWithMsr(data, memory, *size, msr, memoryMsr);
        } else {
            CopyWithMsr(memory, data, *size, memoryMsr, msr);
            TRKFlushCache((u32)memory, *size);
            if ((void*)address != memory) {
                TRKFlushCache(address, *size);
            }
        }
    }
    if (gTRKExceptionStatus.hasException) {
        *size = 0;
        error = TRK_ERROR_EXCEPTION;
    }
    gTRKExceptionStatus = savedStatus;
    return error;
}

int TRKAccessBase(u32 first, u32 last, TRKBuffer* buffer, u32* size, BOOL isRead) {
    int error;
    u32 count;
    u32* registers;
    TRKExceptionStatus savedStatus;
    if (last > 36) {
        return TRK_ERROR_REGISTER;
    }
    savedStatus = gTRKExceptionStatus;
    gTRKExceptionStatus.hasException = FALSE;
    registers = gTRKCPUState.gpr + first;
    count = (last - first) + 1;
    *size = count * sizeof(u32);
    if (isRead) {
        error = TRKAppendArray32(buffer, registers, count);
    } else {
        error = TRKTakeArray32(buffer, registers, count);
    }
    if (gTRKExceptionStatus.hasException) {
        *size = 0;
        error = TRK_ERROR_EXCEPTION;
    }
    gTRKExceptionStatus = savedStatus;
    return error;
}

int TRKAccessFloat(u32 first, u32 last, TRKBuffer* buffer, u32* size, BOOL isRead) {
    u64 value;
    int error;
    TRKExceptionStatus savedStatus;
    u32 i;
    if (last > 33) {
        return TRK_ERROR_REGISTER;
    }
    savedStatus = gTRKExceptionStatus;
    gTRKExceptionStatus.hasException = FALSE;
    TRKSetMsr(TRKGetMsr() | 0x2000);
    *size = 0;
    error = TRK_OK;
    for (i = first; (i <= last) && (error == TRK_OK); i++, *size += sizeof(f64)) {
        if (isRead) {
            AccessFloat(&value, i, isRead);
            error = TRKAppend64(buffer, value);
        } else {
            TRKTake64(buffer, &value);
            error = AccessFloat(&value, i, isRead);
        }
    }
    if (gTRKExceptionStatus.hasException) {
        *size = 0;
        error = TRK_ERROR_EXCEPTION;
    }
    gTRKExceptionStatus = savedStatus;
    return error;
}

int TRKAccessSystem(u32 first, u32 last, TRKBuffer* buffer, u32* size, BOOL isRead) {
    TRKExceptionStatus savedStatus;
    int error;
    u32* registers;
    int count;
    if (last > 96) {
        return TRK_ERROR_REGISTER;
    }
    savedStatus = gTRKExceptionStatus;
    gTRKExceptionStatus.hasException = FALSE;
    *size = 0;
    if (first <= last) {
        registers = (u32*)&gTRKCPUState.sr + first;
        count = last - first + 1;
        *size += count * sizeof(u32);
        if (isRead) {
            error = TRKAppendArray32(buffer, registers, count);
        } else {
            if (registers <= &gTRKCPUState.tbu && (registers + count - 1) >= &gTRKCPUState.tbl) {
                gTRKRestoreFlags[0] = 1;
            }
            if (registers <= &gTRKCPUState.dec && (registers + count - 1) >= &gTRKCPUState.dec) {
                gTRKRestoreFlags[1] = 1;
            }
            error = TRKTakeArray32(buffer, registers, count);
        }
    }
    if (gTRKExceptionStatus.hasException) {
        *size = 0;
        error = TRK_ERROR_EXCEPTION;
    }
    gTRKExceptionStatus = savedStatus;
    return error;
}

int TRKAccessPaired(u32 first, u32 last, TRKBuffer* buffer, u32* size, BOOL isRead) {
    TRKExceptionStatus savedStatus;
    u32 i;
    u32 spr[1];
    u32 value[2];
    int error;
    u32 unused[10];
    if (last > 31) {
        return TRK_ERROR_REGISTER;
    }
    savedStatus = gTRKExceptionStatus;
    gTRKExceptionStatus.hasException = FALSE;

    // Enables the paired singles, as two floats
    AccessSpr(spr, SPR_HID2, TRUE);
    spr[0] |= 0xA0000000;
    AccessSpr(spr, SPR_HID2, FALSE);
    spr[0] = 0;
    AccessSpr(spr, SPR_GQR0, FALSE);

    *size = 0;
    error = TRK_OK;
    for (i = first; (i <= last) && (error == TRK_OK); i++) {
        if (isRead) {
            error = AccessPaired((u64*)value, i, isRead);
            error = TRKAppend64(buffer, *(u64*)value);
        } else {
            error = TRKTake64(buffer, (u64*)value);
            error = AccessPaired((u64*)value, i, isRead);
        }
        *size += sizeof(u64);
    }
    if (gTRKExceptionStatus.hasException) {
        *size = 0;
        error = TRK_ERROR_EXCEPTION;
    }
    gTRKExceptionStatus = savedStatus;
    return error;
}

// The vectors jump here, with the number of the exception in r3. A packet of the computer stops the program too. The
// exceptions of MetroTRK itself go to TRKExceptionHandler().
asm void TRKInterruptHandler() {
    nofralloc
    mtsrr0 r2
    mtsrr1 r4
    mfsprg r4, 3
    mfcr r2
    mtsprg 3, r2
    lis r2, gTRKState@h
    ori r2, r2, gTRKState@l
    lwz r2, TRKState.msr(r2)
    ori r2, r2, 0x8002
    xori r2, r2, 0x8002
    sync
    mtmsr r2
    sync
    lis r2, sExceptionId@h
    ori r2, r2, sExceptionId@l
    sth r3, 0(r2)
    cmpwi r3, 0x500
    bne label2
    lis r2, gTRKCPUState@h
    ori r2, r2, gTRKCPUState@l
    mflr r3
    stw r3, TRKCpu.savedLr(r2)
    bl TRKUARTInterruptHandler
    lis r2, gTRKCPUState@h
    ori r2, r2, gTRKCPUState@l
    lwz r3, TRKCpu.savedLr(r2)
    mtlr r3
    lis r2, gTRKState@h
    ori r2, r2, gTRKState@l
    lwz r2, TRKState.input(r2)
    lbz r2, 0(r2)
    cmpwi r2, 0
    beq label1
    lis r2, gTRKExceptionStatus@h
    ori r2, r2, gTRKExceptionStatus@l
    lbz r2, TRKExceptionStatus.isInTrk(r2)
    cmpwi r2, 1
    beq label1
    lis r2, gTRKState@h
    ori r2, r2, gTRKState@l
    li r3, 1
    stb r3, TRKState.hasInput(r2)
    b label2
label1:
    lis r2, gTRKSaveState@h
    ori r2, r2, gTRKSaveState@l
    lwz r3, TRKBaseRegisters.cr(r2)
    mtcrf 255, r3
    lwz r3, TRKBaseRegisters.gpr[3](r2)
    lwz r2, TRKBaseRegisters.gpr[2](r2)
    rfi
label2:
    lis r2, sExceptionId@h
    ori r2, r2, sExceptionId@l
    lhz r3, 0(r2)
    lis r2, gTRKExceptionStatus@h
    ori r2, r2, gTRKExceptionStatus@l
    lbz r2, TRKExceptionStatus.isInTrk(r2)
    cmpwi r2, 0
    bne TRKExceptionHandler
    lis r2, gTRKCPUState@h
    ori r2, r2, gTRKCPUState@l
    stw r0, TRKCpu.gpr[0](r2)
    stw r1, TRKCpu.gpr[1](r2)
    mfsprg r0, 1
    stw r0, TRKCpu.gpr[2](r2)
    sth r3, TRKCpu.exceptionId(r2)
    sth r3, (TRKCpu.exceptionId + 2)(r2)
    mfsprg r0, 2
    stw r0, TRKCpu.gpr[3](r2)
    stmw r4, TRKCpu.gpr[4](r2)
    mfsrr0 r27
    mflr r28
    mfsprg r29, 3
    mfctr r30
    mfxer r31
    stmw r27, TRKCpu.pc(r2)
    bl TRKSaveExtended1Block
    lis r2, gTRKExceptionStatus@h
    ori r2, r2, gTRKExceptionStatus@l
    li r3, 1
    stb r3, TRKExceptionStatus.isInTrk(r2)
    lis r2, gTRKState@h
    ori r2, r2, gTRKState@l
    lwz r0, TRKState.msr(r2)
    sync
    mtmsr r0
    sync
    lwz r0, TRKState.lr(r2)
    mtlr r0
    lwz r0, TRKState.ctr(r2)
    mtctr r0
    lwz r0, TRKState.xer(r2)
    mtxer r0
    lwz r0, TRKState.dsisr(r2)
    mtdsisr r0
    lwz r0, TRKState.dar(r2)
    mtdar r0
    lmw r3, TRKState.gpr[3](r2)
    lwz r0, TRKState.gpr[0](r2)
    lwz r1, TRKState.gpr[1](r2)
    lwz r2, TRKState.gpr[2](r2)
    b TRKPostInterruptEvent
}

// Goes to the next instruction, and leaves a note of the exception
static asm void TRKExceptionHandler(u16 exceptionId) {
    nofralloc
    lis r2, gTRKExceptionStatus@h
    ori r2, r2, gTRKExceptionStatus@l
    sth r3, TRKExceptionStatus.exceptionId(r2)
    mfsrr0 r3
    stw r3, TRKExceptionStatus.pc(r2)
    lhz r3, TRKExceptionStatus.exceptionId(r2)
    cmpwi r3, 0x200
    beq label1
    cmpwi r3, 0x300
    beq label1
    cmpwi r3, 0x400
    beq label1
    cmpwi r3, 0x600
    beq label1
    cmpwi r3, 0x700
    beq label1
    cmpwi r3, 0x800
    beq label1
    cmpwi r3, 0x1000
    beq label1
    cmpwi r3, 0x1100
    beq label1
    cmpwi r3, 0x1200
    beq label1
    cmpwi r3, 0x1300
    beq label1
    b label2
label1:
    mfsrr0 r3
    addi r3, r3, 4
    mtsrr0 r3
label2:
    lis r2, gTRKExceptionStatus@h
    ori r2, r2, gTRKExceptionStatus@l
    li r3, 1
    stb r3, TRKExceptionStatus.hasException(r2)
    mfsprg r3, 3
    mtcrf 255, r3
    mfsprg r2, 1
    mfsprg r3, 2
    rfi
}

void TRKPostInterruptEvent(void) {
    int type;
    int instruction;
    u32 size;
    TRKEvent event;
    if (gTRKState.hasInput) {
        gTRKState.hasInput = FALSE;
    } else {
        switch ((int)(gTRKCPUState.exceptionId & 0xFFFF)) {
        case 0x700:
        case 0xD00:
            size = 4;
            ReadInstruction(&instruction, gTRKCPUState.pc);
            if (instruction == TRAP_INSTRUCTION) {
                type = TRK_EVENT_FILE;
            } else {
                type = TRK_EVENT_BREAKPOINT;
            }
            break;
        default:
            type = TRK_EVENT_EXCEPTION;
            break;
        }
        TRKConstructEvent(&event, (TRKEventType)type);
        TRKPostEvent(&event);
    }
}

// Saves the registers of MetroTRK, and loads the ones of the program
asm void TRKSwapAndGo() {
    nofralloc
    lis r3, gTRKState@h
    ori r3, r3, gTRKState@l
    stmw r0, TRKState.gpr[0](r3)
    mfmsr r0
    stw r0, TRKState.msr(r3)
    mflr r0
    stw r0, TRKState.lr(r3)
    mfctr r0
    stw r0, TRKState.ctr(r3)
    mfxer r0
    stw r0, TRKState.xer(r3)
    mfdsisr r0
    stw r0, TRKState.dsisr(r3)
    mfdar r0
    stw r0, TRKState.dar(r3)
    li r1, -0x7FFE
    nor r1, r1, r1
    mfmsr r3
    and r3, r3, r1
    mtmsr r3
    lis r2, gTRKState@h
    ori r2, r2, gTRKState@l
    lwz r2, TRKState.input(r2)
    lbz r2, 0(r2)
    cmpwi r2, 0
    beq label1
    lis r2, gTRKState@h
    ori r2, r2, gTRKState@l
    li r3, 1
    stb r3, TRKState.hasInput(r2)
    b TRKInterruptHandlerEnableInterrupts
label1:
    lis r2, gTRKExceptionStatus@h
    ori r2, r2, gTRKExceptionStatus@l
    li r3, 0
    stb r3, TRKExceptionStatus.isInTrk(r2)
    bl TRKRestoreExtended1Block
    lis r2, gTRKCPUState@h
    ori r2, r2, gTRKCPUState@l
    lmw r27, TRKCpu.pc(r2)
    mtsrr0 r27
    mtlr r28
    mtcrf 255, r29
    mtctr r30
    mtxer r31
    lmw r3, TRKCpu.gpr[3](r2)
    lwz r0, TRKCpu.gpr[0](r2)
    lwz r1, TRKCpu.gpr[1](r2)
    lwz r2, TRKCpu.gpr[2](r2)
    rfi
}

// Loads the registers of MetroTRK
asm void TRKInterruptHandlerEnableInterrupts(void) {
    nofralloc
    lis r2, gTRKState@h
    ori r2, r2, gTRKState@l
    lwz r0, TRKState.msr(r2)
    sync
    mtmsr r0
    sync
    lwz r0, TRKState.lr(r2)
    mtlr r0
    lwz r0, TRKState.ctr(r2)
    mtctr r0
    lwz r0, TRKState.xer(r2)
    mtxer r0
    lwz r0, TRKState.dsisr(r2)
    mtdsisr r0
    lwz r0, TRKState.dar(r2)
    mtdar r0
    lmw r3, TRKState.gpr[3](r2)
    lwz r0, TRKState.gpr[0](r2)
    lwz r1, TRKState.gpr[1](r2)
    lwz r2, TRKState.gpr[2](r2)
    b TRKPostInterruptEvent
}

int TRKTargetInterrupt(TRKEvent* event) {
    int error = TRK_OK;
    switch (event->type) {
    case TRK_EVENT_BREAKPOINT:
    case TRK_EVENT_EXCEPTION:
        if (CheckStep() == FALSE) {
            TRKTargetSetStopped(TRUE);
            error = TRKNotifyStopped(TRK_COMMAND_STOPPED);
        }
        break;
    default:
        break;
    }
    return error;
}

// The registers, the state of the threads, and the instructions around the program counter
int TRKAppendStopInfo(register TRKBuffer* buffer) {
    int error;
    TRKPacket packet;
    u32 instruction;
    u32 value;
    int threadCount;
    int currentThread;
    u8 instructions[0x400];
    u32 size;
    int i;
    TRKFillMemory(&packet, 0, sizeof(TRKPacket));
    packet.size = 0x4E8;
    packet.command.byte = TRK_COMMAND_STOPPED;
    packet.argument.word = gTRKCPUState.pc;
    GetThreadInfo(&threadCount, &currentThread);
    *(u32*)(packet.rest + 4) = threadCount;
    *(u32*)(packet.rest + 8) = *(u32*)TRKGetCachedAddress(0xE4);
    ReadInstruction(&instruction, gTRKCPUState.pc);
    packet.argument2.word = instruction;
    *(u32*)packet.rest = gTRKCPUState.exceptionId & 0xFFFF;
    error = TRKAppendArray8(buffer, (u8*)&packet, sizeof(TRKPacket));

    if (error == TRK_OK) {
        for (i = 0; i < 32; i++) {
            TRKAppend32(buffer, gTRKCPUState.gpr[i]);
        }
        TRKAppend32(buffer, gTRKCPUState.pc);
        TRKAppend32(buffer, gTRKCPUState.lr);
        TRKAppend32(buffer, gTRKCPUState.cr);
        TRKAppend32(buffer, gTRKCPUState.ctr);
        error = TRKAppend32(buffer, gTRKCPUState.xer);
    }

    if (error == TRK_OK) { // The contexts and the threads of the OS
        value = *(u32*)TRKGetCachedAddress(0xD4);
        TRKAppend32(buffer, value);
        value = *(u32*)TRKGetCachedAddress(0xD8);
        TRKAppend32(buffer, value);
        value = *(u32*)TRKGetCachedAddress(0xDC);
        TRKAppend32(buffer, value);
        value = *(u32*)TRKGetCachedAddress(0xE0);
        TRKAppend32(buffer, value);
        value = *(u32*)TRKGetCachedAddress(0xE4);
        error = TRKAppend32(buffer, value);
    }

    if (error == TRK_OK) {
        size = sizeof(instructions);
        error = TRKAccessMemory(instructions, gTRKCPUState.pc & ~0x3FF, &size, FALSE, TRUE);
        TRKAppend(buffer, instructions, sizeof(instructions));
    }
    return error;
}

void TRKAppendExceptionInfo(TRKBuffer* buffer) {
    u32 size;
    u32 instruction;
    TRKPacket packet;
    TRKFillMemory(&packet, 0, sizeof(TRKPacket));
    packet.size = sizeof(TRKPacket);
    packet.command.byte = TRK_COMMAND_EXCEPTION;
    packet.argument.word = gTRKExceptionStatus.pc;
    ReadInstruction(&instruction, gTRKExceptionStatus.pc);
    packet.argument2.word = instruction;
    *(u32*)packet.rest = gTRKExceptionStatus.exceptionId;
    TRKAppendArray8(buffer, (u8*)&packet, sizeof(TRKPacket));
}

static BOOL CheckStep() {
    if (sStep.isActive) {
        EnableTrace(FALSE);
        if (IsStepDone()) {
            sStep.isActive = FALSE;
        } else {
            DoStep();
        }
    }
    return sStep.isActive;
}

int TRKStep(u32 count, BOOL isOver) {
    int error = TRK_OK;
    if (isOver) {
        error = TRK_ERROR_UNSUPPORTED;
    } else {
        sStep.type = STEP_INTO;
        sStep.count = count;
        error = DoStep();
    }
    return error;
}

int TRKStepOutOfRange(u32 start, u32 end, BOOL isOver) {
    int error = TRK_OK;
    if (isOver) {
        error = TRK_ERROR_UNSUPPORTED;
    } else {
        sStep.type = STEP_INTO_RANGE;
        sStep.start = start;
        sStep.end = end;
        error = DoStep();
    }
    return error;
}

u32 TRKGetPc() {
    return gTRKCPUState.pc;
}

// The program used a function of trap.c, whose arguments are in the registers
int TRKTargetSupportRequest() {
    TRKFileResult result;
    u32* size;
    TRKCommand command;
    int error;
    u32 position;
    TRKEvent event;
    command = (TRKCommand)gTRKCPUState.gpr[3];
    if (command != TRK_COMMAND_READ_FILE && command != TRK_COMMAND_WRITE_FILE && command != TRK_COMMAND_OPEN_FILE &&
        command != TRK_COMMAND_CLOSE_FILE && command != TRK_COMMAND_SEEK_FILE) {
        TRKConstructEvent(&event, TRK_EVENT_EXCEPTION);
        TRKPostEvent(&event);
        return TRK_OK;
    } else if (command == TRK_COMMAND_OPEN_FILE) {
        error = TRKRequestOpen((const char*)gTRKCPUState.gpr[4], gTRKCPUState.gpr[5] & 0xFF,
                               (u32*)gTRKCPUState.gpr[6], &result);
        if (result == TRK_FILE_OK && error != TRK_OK) {
            result = TRK_FILE_ERROR;
        }
        gTRKCPUState.gpr[3] = result;
    } else if (command == TRK_COMMAND_CLOSE_FILE) {
        error = TRKRequestClose(gTRKCPUState.gpr[4], &result);
        if (result == TRK_FILE_OK && error != TRK_OK) {
            result = TRK_FILE_ERROR;
        }
        gTRKCPUState.gpr[3] = result;
    } else if (command == TRK_COMMAND_SEEK_FILE) {
        position = *(u32*)gTRKCPUState.gpr[5];
        error = TRKRequestSeek(gTRKCPUState.gpr[4], &position, (u8)gTRKCPUState.gpr[6], &result);
        if (result == TRK_FILE_OK && error != TRK_OK) {
            result = TRK_FILE_ERROR;
        }
        gTRKCPUState.gpr[3] = result;
        *(u32*)gTRKCPUState.gpr[5] = position;
    } else {
        size = (u32*)gTRKCPUState.gpr[5];
        error = TRKTransferFile(gTRKCPUState.gpr[4], (u8*)gTRKCPUState.gpr[6], size, &result, TRUE,
                                command == TRK_COMMAND_READ_FILE);
        if (result == TRK_FILE_OK && error != TRK_OK) {
            result = TRK_FILE_ERROR;
        }
        gTRKCPUState.gpr[3] = result;
        if (command == TRK_COMMAND_READ_FILE) {
            TRKFlushCache(gTRKCPUState.gpr[6], *size);
        }
    }
    gTRKCPUState.pc += 4;
    return error;
}

BOOL TRKTargetStopped() {
    return gTRKState.isStopped;
}

void TRKTargetSetStopped(unsigned int isStopped) {
    gTRKState.isStopped = isStopped;
}

int TRKStop() {
    gTRKState.isStopped = TRUE;
    return TRK_OK;
}

static int AccessSpr(void* value, u32 spr, BOOL isRead) {
    u32 instructions[10] = {NOP, NOP, NOP, NOP, NOP, NOP, NOP, NOP, NOP, NOP};
    if (isRead) {
        instructions[0] = MFSPR(4, spr);
        instructions[1] = (u32)STW(4, 3);
    } else {
        instructions[0] = (u32)LWZ(4, 3);
        instructions[1] = MTSPR(spr, 4);
    }
    return RunAccess(value, instructions, isRead);
}

static int AccessPaired(void* value, u32 reg, BOOL isRead) {
    u32 instructions[] = {NOP, NOP, NOP, NOP, NOP, NOP, NOP, NOP, NOP, NOP};
    if (isRead) {
        instructions[0] = PSQ_ST(reg, 3);
    } else {
        instructions[0] = PSQ_L(reg, 3);
    }
    return RunAccess(value, instructions, isRead);
}

asm void ReadFpscr(register f64* value) {
    nofralloc
    stwu r1, -64(r1)
    stfd f31, 16(r1)
    psq_st f31, 32(r1), 0, 0
    mffs f31
    stfd f31, 0(r3)
    psq_l f31, 32(r1), 0, 0
    lfd f31, 16(r1)
    addi r1, r1, 64
    blr
}

asm void WriteFpscr(register f64* value) {
    nofralloc
    stwu r1, -64(r1)
    stfd f31, 16(r1)
    psq_st f31, 32(r1), 0, 0
    lfd f31, 0(r3)
    mtfsf 255, f31
    psq_l f31, 32(r1), 0, 0
    lfd f31, 16(r1)
    addi r1, r1, 64
    blr
}

// After the 32 registers there are the FPSCR and the FPECR
static int AccessFloat(void* value, u32 reg, BOOL isRead) {
    int error = TRK_OK;
    u32 instructions[] = {NOP, NOP, NOP, NOP, NOP, NOP, NOP, NOP, NOP, NOP};
    if (reg < 32) {
        if (isRead) {
            instructions[0] = STFD(reg, 3);
        } else {
            instructions[0] = LFD(reg, 3);
        }
        error = RunAccess(value, instructions, isRead);
    } else if (reg == 32) {
        if (isRead) {
            ReadFpscr(value);
        } else {
            WriteFpscr(value);
        }
        *(u64*)value &= 0xFFFFFFFF;
    } else if (reg == 33) {
        if (!isRead) {
            *(u32*)value = *((u32*)value + 1);
        }
        error = AccessSpr(value, SPR_FPECR, isRead);
        if (isRead) {
            *(u64*)value = *(u32*)value & 0xFFFFFFFFLL;
        }
    }
    return error;
}

static int RunAccess(void* value, u32* instructions, BOOL isRead) {
    typedef void (*AccessFunc)(void* value, void* temp);
    AccessFunc func;
    instructions[9] = BLR;
    func = (AccessFunc)instructions;
    TRKFlushCache((u32)instructions, sizeof(instructions) * 10);
    (*func)((u32*)value, (void*)&TRKvalue128_temp);
    return TRK_OK;
}

void TRKTargetSetInputPendingPtr(u8* input) {
    gTRKState.input = input;
}

u32 TRKGetCachedAddress(u32 address) {
    return address | 0x80000000;
}

#define ACTIVE_THREADS 0x800000DC
#define CURRENT_THREAD 0x800000E4
#define IS_NO_THREAD(thread) (thread == (OSThread*)-1 || thread == NULL || thread == (OSThread*)0x80000000)

static void GetThreadInfo(int* count, int* currentIndex) {
    int i;
    OSThread* thread;
    *count = 1;
    *currentIndex = 0;
    thread = *(OSThread**)ACTIVE_THREADS;
    if (IS_NO_THREAD(thread)) {
        return;
    }
    for (i = 0; thread != NULL;) {
        if (thread == *(OSThread**)CURRENT_THREAD) {
            *currentIndex = i;
        }
        thread = (OSThread*)TRKGetCachedAddress((u32)thread->linkActive.next);
        i++;
        if (IS_NO_THREAD(thread)) {
            break;
        }
    }
    *count = i;
}
