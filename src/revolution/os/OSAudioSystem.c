#include "revolution/hw_regs.h"
#include "revolution/os/OSArena.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSTime.h"
#include "string.h"

#define AI_CONTROL_REG HW_REG32(0xCD800180)
#define AI_PLL_REG HW_REG32(0xCD8001CC)
#define AI_PLL_CONTROL_REG HW_REG32(0xCD8001D0)

#define ARAM_DMA_MAIN_ADDR HW_REG32(0xCC005020)
#define ARAM_DMA_ARAM_ADDR HW_REG32(0xCC005024)
#define ARAM_DMA_SIZE HW_REG32(0xCC005028)

#define DSP_BOOT_ADDR ((void*)0x81000000)
#define DSP_MAIL_FULL 0x80000000

#define DSP_CR_RESET 0x1
#define DSP_CR_HALT 0x4
#define DSP_CR_ARAM_INT 0x20
#define DSP_CR_DMA_BUSY 0x200
#define DSP_CR_INIT_BUSY 0x400
#define DSP_CR_INIT 0x800

extern BOOL __OSInIPL;

static u8 DSPInitCode[128] = {
    0x02, 0x9F, 0x00, 0x10, 0x02, 0x9F, 0x00, 0x33, 0x02, 0x9F, 0x00, 0x34, 0x02, 0x9F, 0x00, 0x35,
    0x02, 0x9F, 0x00, 0x36, 0x02, 0x9F, 0x00, 0x37, 0x02, 0x9F, 0x00, 0x38, 0x02, 0x9F, 0x00, 0x39,
    0x12, 0x06, 0x12, 0x03, 0x12, 0x04, 0x12, 0x05, 0x00, 0x80, 0x80, 0x00, 0x00, 0x88, 0xFF, 0xFF,
    0x00, 0x84, 0x10, 0x00, 0x00, 0x64, 0x00, 0x1D, 0x02, 0x18, 0x00, 0x00, 0x81, 0x00, 0x1C, 0x1E,
    0x00, 0x44, 0x1B, 0x1E, 0x00, 0x84, 0x08, 0x00, 0x00, 0x64, 0x00, 0x27, 0x19, 0x1E, 0x00, 0x00,
    0x00, 0xDE, 0xFF, 0xFC, 0x02, 0xA0, 0x80, 0x00, 0x02, 0x9C, 0x00, 0x28, 0x16, 0xFC, 0x00, 0x54,
    0x16, 0xFD, 0x43, 0x48, 0x00, 0x21, 0x02, 0xFF, 0x02, 0xFF, 0x02, 0xFF, 0x02, 0xFF, 0x02, 0xFF,
    0x02, 0xFF, 0x02, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

#define WAIT_USEC(usec)                                                                                                \
    {                                                                                                                  \
        OSTick start = OSGetTick();                                                                                    \
        while (OSTicksToMicroseconds(OSGetTick() - start) < (usec)) {                                                  \
        }                                                                                                              \
    }

static void __AIClockInit(BOOL is48KHz) {
    u32 reg;

    reg = AI_CONTROL_REG;
    reg &= ~0x100;
    reg |= is48KHz << 8;
    reg &= ~0x80;
    AI_CONTROL_REG = reg;

    AI_PLL_CONTROL_REG &= ~0xC0000000;
    WAIT_USEC(100);

    if (!is48KHz) {
        reg = AI_PLL_REG;
        reg = (reg & ~0x3FFC0) | 0xFC0;
        reg &= ~0x3F;
        reg = (reg & ~0x7FC0000) | 0x4640000;
        AI_PLL_REG = reg;
    } else {
        reg = AI_PLL_REG;
        reg = (reg & ~0x3FFC0) | 0xFFC0;
        reg = (reg & ~0x3F) | 0xE;
        reg = (reg & ~0x7FC0000) | 0x4B00000;
        AI_PLL_REG = reg;
    }
    WAIT_USEC(100);

    AI_PLL_CONTROL_REG &= ~0x10000000;
    WAIT_USEC(1000);

    AI_PLL_CONTROL_REG = (AI_PLL_CONTROL_REG & ~0x40000000) | 0x40000000;
    WAIT_USEC(1000);

    AI_PLL_CONTROL_REG = (AI_PLL_CONTROL_REG & ~0x80000000) | 0x80000000;
    WAIT_USEC(1000);
}

void __OSInitAudioSystem(void) {
    OSTick start;
    u16 status;

    if (!__OSInIPL) {
        __AIClockInit(TRUE);
    }

    memcpy((u8*)OSGetArenaHi() - sizeof(DSPInitCode), DSP_BOOT_ADDR, sizeof(DSPInitCode));
    memcpy(DSP_BOOT_ADDR, DSPInitCode, sizeof(DSPInitCode));
    DCFlushRange(DSP_BOOT_ADDR, sizeof(DSPInitCode));

    DSP_REGS[9] = 0x43;
    DSP_REGS[5] = 0x8AC;
    DSP_REGS[5] |= DSP_CR_RESET;
    while (DSP_REGS[5] & DSP_CR_RESET) {
    }

    DSP_REGS[0] = 0;
    while (((DSP_REGS[2] << 16) | DSP_REGS[3]) & DSP_MAIL_FULL) {
    }

    ARAM_DMA_MAIN_ADDR = 0x1000000;
    ARAM_DMA_ARAM_ADDR = 0;
    ARAM_DMA_SIZE = 32;
    status = DSP_REGS[5];
    while (!(status & DSP_CR_ARAM_INT)) {
        status = DSP_REGS[5];
    }
    DSP_REGS[5] = status;

    start = OSGetTick();
    while ((s32)(OSGetTick() - start) < 0x892) {
    }

    ARAM_DMA_MAIN_ADDR = 0x1000000;
    ARAM_DMA_ARAM_ADDR = 0;
    ARAM_DMA_SIZE = 32;
    status = DSP_REGS[5];
    while (!(status & DSP_CR_ARAM_INT)) {
        status = DSP_REGS[5];
    }
    DSP_REGS[5] = status;

    DSP_REGS[5] &= ~DSP_CR_INIT;
    while (DSP_REGS[5] & DSP_CR_INIT_BUSY) {
    }

    DSP_REGS[5] &= ~DSP_CR_HALT;
    status = DSP_REGS[2];
    while (!(status & 0x8000)) {
        status = DSP_REGS[2];
    }
    status = DSP_REGS[3];

    DSP_REGS[5] |= DSP_CR_HALT;
    DSP_REGS[5] = 0x8AC;
    DSP_REGS[5] |= DSP_CR_RESET;
    while (DSP_REGS[5] & DSP_CR_RESET) {
    }

    memcpy(DSP_BOOT_ADDR, (u8*)OSGetArenaHi() - sizeof(DSPInitCode), sizeof(DSPInitCode));
}

void __OSStopAudioSystem(void) {
    OSTick start;
    u32 status;

    DSP_REGS[5] = 0x804;
    DSP_REGS[27] &= ~0x8000;

    status = DSP_REGS[5];
    while (status & DSP_CR_INIT_BUSY) {
        status = DSP_REGS[5];
    }
    status = DSP_REGS[5];
    while (status & DSP_CR_DMA_BUSY) {
        status = DSP_REGS[5];
    }

    DSP_REGS[5] = 0x8AC;
    DSP_REGS[0] = 0;
    while (((DSP_REGS[2] << 16) | DSP_REGS[3]) & DSP_MAIL_FULL) {
    }

    start = OSGetTick();
    while ((s32)(OSGetTick() - start) < 0x2C) {
    }

    DSP_REGS[5] |= DSP_CR_RESET;
    status = DSP_REGS[5];
    while (status & DSP_CR_RESET) {
        status = DSP_REGS[5];
    }
}
