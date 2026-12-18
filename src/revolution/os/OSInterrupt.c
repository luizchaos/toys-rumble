#include <string.h>
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSThread.h"

#define REG16(addr) (*(volatile u16*)(addr))
#define REG32(addr) (*(volatile u32*)(addr))

#define OS_INTERRUPT_HANDLERS ((__OSInterruptHandler*)0x80003040)
#define OS_GLOBAL_MASK (*(OSInterruptMask*)0x800000C4)
#define OS_USER_MASK (*(OSInterruptMask*)0x800000C8)

#define MI_INT_MASK 0xCC00401C
#define MI_INT_CAUSE 0xCC00401E
#define DSP_CONTROL 0xCC00500A
#define PI_INT_CAUSE 0xCC003000
#define PI_INT_MASK 0xCC003004
#define AI_CONTROL 0xCD006C00
#define EXI0_STATUS 0xCD006800
#define EXI1_STATUS 0xCD006814
#define EXI2_STATUS 0xCD006828
#define HW_INT_ENABLE 0xCD000034

#define MASK_MEM 0xF8000000
#define MASK_DSP 0x07000000
#define MASK_AI 0x00800000
#define MASK_EXI0 0x00700000
#define MASK_EXI1 0x000E0000
#define MASK_EXI2 0x00018000
#define MASK_PI 0x00007FF0

#define BIT(n) (0x80000000u >> (n))

typedef void (*OSExceptionHandler)(u8 exception, OSContext* context);
OSExceptionHandler __OSSetExceptionHandler(u8 exception, OSExceptionHandler handler);
void OSLoadContext(OSContext* context);
void __OSReschedule(void);

static __OSInterruptHandler* InterruptHandlerTable;
OSTime __OSLastInterruptTime;
__OSInterrupt __OSLastInterrupt;
u32 __OSLastInterruptSrr0;

static OSInterruptMask InterruptPrioTable[] = {
    0x00000100, 0x00000040, 0xF8000000, 0x00000200,
    0x00000080, 0x00000010, 0x00003000, 0x00000020,
    0x03FF8C00, 0x04000000, 0x00004000, 0xFFFFFFFF,
};

void __RAS_OSDisableInterrupts_end(void);
static void ExternalInterruptHandler(u8 exception, OSContext* context);

asm BOOL OSDisableInterrupts(void) {
    nofralloc
    mfmsr r3
    rlwinm r4, r3, 0, 17, 15
    mtmsr r4
entry __RAS_OSDisableInterrupts_end
    rlwinm r3, r3, 17, 31, 31
    blr
}

asm BOOL OSEnableInterrupts(void) {
    nofralloc
    mfmsr r3
    ori r4, r3, 0x8000
    mtmsr r4
    rlwinm r3, r3, 17, 31, 31
    blr
}

asm BOOL OSRestoreInterrupts(register BOOL level) {
    nofralloc
    cmpwi level, 0
    mfmsr r4
    beq @disable
    ori r5, r4, 0x8000
    b @apply
@disable:
    rlwinm r5, r4, 0, 17, 15
@apply:
    mtmsr r5
    rlwinm r3, r4, 17, 31, 31
    blr
}

__OSInterruptHandler __OSSetInterruptHandler(__OSInterrupt interrupt, __OSInterruptHandler handler) {
    __OSInterruptHandler old = InterruptHandlerTable[interrupt];
    InterruptHandlerTable[interrupt] = handler;
    return old;
}

__OSInterruptHandler __OSGetInterruptHandler(__OSInterrupt interrupt) {
    return InterruptHandlerTable[interrupt];
}

void __OSInterruptInit(void) {
    InterruptHandlerTable = OS_INTERRUPT_HANDLERS;
    memset(InterruptHandlerTable, 0, 32 * sizeof(__OSInterruptHandler));

    OS_GLOBAL_MASK = 0;
    OS_USER_MASK = 0;

    REG32(PI_INT_MASK) = 0xF0;
    REG32(HW_INT_ENABLE) = 0x40000000;

    __OSMaskInterrupts(0xFFFFFFF0);
    __OSSetExceptionHandler(4, ExternalInterruptHandler);
}

static OSInterruptMask SetInterruptMask(OSInterruptMask mask, OSInterruptMask current) {
    u32 reg;

    switch (__cntlzw(mask)) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 4:
        reg = 0;
        if (!(current & BIT(0))) {
            reg |= 0x1;
        }
        if (!(current & BIT(1))) {
            reg |= 0x2;
        }
        if (!(current & BIT(2))) {
            reg |= 0x4;
        }
        if (!(current & BIT(3))) {
            reg |= 0x8;
        }
        if (!(current & BIT(4))) {
            reg |= 0x10;
        }
        REG16(MI_INT_MASK) = reg;
        mask &= ~MASK_MEM;
        break;

    case 5:
    case 6:
    case 7:
        reg = REG16(DSP_CONTROL);
        reg &= ~0x1F8;
        if (!(current & BIT(5))) {
            reg |= 0x10;
        }
        if (!(current & BIT(6))) {
            reg |= 0x40;
        }
        if (!(current & BIT(7))) {
            reg |= 0x100;
        }
        REG16(DSP_CONTROL) = reg;
        mask &= ~MASK_DSP;
        break;

    case 8:
        reg = REG32(AI_CONTROL);
        reg &= ~0x2C;
        if (!(current & BIT(8))) {
            reg |= 0x4;
        }
        REG32(AI_CONTROL) = reg;
        mask &= ~MASK_AI;
        break;

    case 9:
    case 10:
    case 11:
        reg = REG32(EXI0_STATUS);
        reg &= ~0x2C0F;
        if (!(current & BIT(9))) {
            reg |= 0x1;
        }
        if (!(current & BIT(10))) {
            reg |= 0x4;
        }
        if (!(current & BIT(11))) {
            reg |= 0x400;
        }
        REG32(EXI0_STATUS) = reg;
        mask &= ~MASK_EXI0;
        break;

    case 12:
    case 13:
    case 14:
        reg = REG32(EXI1_STATUS);
        reg &= ~0xC0F;
        if (!(current & BIT(12))) {
            reg |= 0x1;
        }
        if (!(current & BIT(13))) {
            reg |= 0x4;
        }
        if (!(current & BIT(14))) {
            reg |= 0x400;
        }
        REG32(EXI1_STATUS) = reg;
        mask &= ~MASK_EXI1;
        break;

    case 15:
    case 16:
        reg = REG32(EXI2_STATUS);
        reg &= ~0xF;
        if (!(current & BIT(15))) {
            reg |= 0x1;
        }
        if (!(current & BIT(16))) {
            reg |= 0x4;
        }
        REG32(EXI2_STATUS) = reg;
        mask &= ~MASK_EXI2;
        break;

    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 22:
    case 23:
    case 24:
    case 25:
    case 26:
    case 27:
        reg = 0xF0;
        if (!(current & BIT(17))) {
            reg |= 0x800;
        }
        if (!(current & BIT(20))) {
            reg |= 0x8;
        }
        if (!(current & BIT(21))) {
            reg |= 0x4;
        }
        if (!(current & BIT(22))) {
            reg |= 0x2;
        }
        if (!(current & BIT(23))) {
            reg |= 0x1;
        }
        if (!(current & BIT(24))) {
            reg |= 0x100;
        }
        if (!(current & BIT(25))) {
            reg |= 0x1000;
        }
        if (!(current & BIT(18))) {
            reg |= 0x200;
        }
        if (!(current & BIT(19))) {
            reg |= 0x400;
        }
        if (!(current & BIT(26))) {
            reg |= 0x2000;
        }
        if (!(current & BIT(27))) {
            reg |= 0x4000;
        }
        REG32(PI_INT_MASK) = reg;
        mask &= ~MASK_PI;
        break;

    default:
        break;
    }

    return mask;
}

OSInterruptMask __OSMaskInterrupts(OSInterruptMask global) {
    BOOL level = OSDisableInterrupts();
    OSInterruptMask prev = OS_GLOBAL_MASK;
    OSInterruptMask user = OS_USER_MASK;
    OSInterruptMask pending = global & ~(prev | user);

    global |= prev;
    OS_GLOBAL_MASK = global;
    while (pending != 0) {
        pending = SetInterruptMask(pending, global | user);
    }

    OSRestoreInterrupts(level);
    return prev;
}

OSInterruptMask __OSUnmaskInterrupts(OSInterruptMask global) {
    BOOL level = OSDisableInterrupts();
    OSInterruptMask prev = OS_GLOBAL_MASK;
    OSInterruptMask user = OS_USER_MASK;
    OSInterruptMask pending = global & (prev | user);

    global = prev & ~global;
    OS_GLOBAL_MASK = global;
    while (pending != 0) {
        pending = SetInterruptMask(pending, global | user);
    }

    OSRestoreInterrupts(level);
    return prev;
}

void __OSDispatchInterrupt(u8 exception, OSContext* context) {
    u32 status;
    u32 enabled;
    u32 reg;
    OSInterruptMask cause;
    OSInterruptMask unmasked;
    OSInterruptMask* prio;
    __OSInterrupt interrupt;
    __OSInterruptHandler handler;

    status = REG32(PI_INT_CAUSE);
    enabled = REG32(PI_INT_MASK);
    status &= ~0x10000;
    if (status == 0 || (status & enabled) == 0) {
        OSLoadContext(context);
    }

    cause = 0;

    if (status & 0x80) {
        reg = REG16(MI_INT_CAUSE);
        if (reg & 0x1) {
            cause |= BIT(0);
        }
        if (reg & 0x2) {
            cause |= BIT(1);
        }
        if (reg & 0x4) {
            cause |= BIT(2);
        }
        if (reg & 0x8) {
            cause |= BIT(3);
        }
        if (reg & 0x10) {
            cause |= BIT(4);
        }
    }

    if (status & 0x40) {
        reg = REG16(DSP_CONTROL);
        if (reg & 0x8) {
            cause |= BIT(5);
        }
        if (reg & 0x20) {
            cause |= BIT(6);
        }
        if (reg & 0x80) {
            cause |= BIT(7);
        }
    }

    if (status & 0x20) {
        reg = REG32(AI_CONTROL);
        if (reg & 0x8) {
            cause |= BIT(8);
        }
    }

    if (status & 0x10) {
        reg = REG32(EXI0_STATUS);
        if (reg & 0x2) {
            cause |= BIT(9);
        }
        if (reg & 0x8) {
            cause |= BIT(10);
        }
        if (reg & 0x800) {
            cause |= BIT(11);
        }
        reg = REG32(EXI1_STATUS);
        if (reg & 0x2) {
            cause |= BIT(12);
        }
        if (reg & 0x8) {
            cause |= BIT(13);
        }
        if (reg & 0x800) {
            cause |= BIT(14);
        }
        reg = REG32(EXI2_STATUS);
        if (reg & 0x2) {
            cause |= BIT(15);
        }
        if (reg & 0x8) {
            cause |= BIT(16);
        }
    }

    if (status & 0x2000) {
        cause |= BIT(26);
    }
    if (status & 0x1000) {
        cause |= BIT(25);
    }
    if (status & 0x400) {
        cause |= BIT(19);
    }
    if (status & 0x200) {
        cause |= BIT(18);
    }
    if (status & 0x100) {
        cause |= BIT(24);
    }
    if (status & 0x8) {
        cause |= BIT(20);
    }
    if (status & 0x4) {
        cause |= BIT(21);
    }
    if (status & 0x2) {
        cause |= BIT(22);
    }
    if (status & 0x800) {
        cause |= BIT(17);
    }
    if (status & 0x1) {
        cause |= BIT(23);
    }
    if (status & 0x4000) {
        cause |= BIT(27);
    }

    unmasked = cause & ~(OS_GLOBAL_MASK | OS_USER_MASK);
    if (unmasked != 0) {
        for (prio = InterruptPrioTable;; prio++) {
            if (unmasked & *prio) {
                interrupt = (__OSInterrupt)__cntlzw(unmasked & *prio);
                break;
            }
        }

        handler = __OSGetInterruptHandler(interrupt);
        if (handler != NULL) {
            if (interrupt > 4) {
                __OSLastInterrupt = interrupt;
                __OSLastInterruptTime = OSGetTime();
                __OSLastInterruptSrr0 = context->srr0;
            }
            OSDisableScheduler();
            handler(interrupt, context);
            OSEnableScheduler();
            __OSReschedule();
            OSLoadContext(context);
        }
    }

    OSLoadContext(context);
}

static asm void ExternalInterruptHandler(register u8 exception, register OSContext* context) {
    nofralloc
    stw r0, OSContext.gpr[0](context)
    stw r1, OSContext.gpr[1](context)
    stw r2, OSContext.gpr[2](context)
    stmw r6, OSContext.gpr[6](context)
    mfspr r0, GQR1
    stw r0, OSContext.gqr[1](context)
    mfspr r0, GQR2
    stw r0, OSContext.gqr[2](context)
    mfspr r0, GQR3
    stw r0, OSContext.gqr[3](context)
    mfspr r0, GQR4
    stw r0, OSContext.gqr[4](context)
    mfspr r0, GQR5
    stw r0, OSContext.gqr[5](context)
    mfspr r0, GQR6
    stw r0, OSContext.gqr[6](context)
    mfspr r0, GQR7
    stw r0, OSContext.gqr[7](context)
    stwu r1, -8(r1)
    b __OSDispatchInterrupt
}
