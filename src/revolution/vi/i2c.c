#include "revolution/vi/i2c.h"

#include "revolution/hw_regs.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSTime.h"

// Bit-banged I2C bus to the A/V encoder, on the Hollywood GPIO pins
#define GPIO_OUT HW_REG32(0xCD8000C0)
#define GPIO_DIR HW_REG32(0xCD8000C4)
#define GPIO_IN HW_REG32(0xCD8000C8)

#define SCL_SHIFT 14
#define SDA_SHIFT 15

#define DIR_READ 0
#define DIR_WRITE 1

#define HALF_CLOCK 2

// The SDK build of this file assumes a 243 MHz bus instead of reading the clock
#define TICKS_TO_USEC(ticks) (((ticks) * 8) / 486)

volatile u32 __i2c_ident_flag = 1;
volatile u32 __i2c_ident_first = 0;

void WaitMicroTime(s32 usec) {
    OSTime start = __OSGetSystemTime();

    while (TICKS_TO_USEC(__OSGetSystemTime() - start) < usec) {
    }
}

static void DetectPolarity(void) {
    __i2c_ident_flag = 1;
}

static BOOL SetClock(u32 level) {
    u32 reg;

    level &= 1;
    reg = GPIO_OUT;
    reg &= ~(1 << SCL_SHIFT);
    reg = (u32)(reg | (level << SCL_SHIFT));
    GPIO_OUT = reg;
    return TRUE;
}

static BOOL SetData(u32 level) {
    u32 reg;

    level &= 1;
    reg = GPIO_OUT;
    reg &= ~(1 << SDA_SHIFT);
    reg = (u32)(reg | (level << SDA_SHIFT));
    GPIO_OUT = reg;
    return TRUE;
}

static u32 GetData(void) {
    u32 reg = GPIO_IN;

    return (reg >> SDA_SHIFT) & 1;
}

static void OpenBus(u32 direction) {
    u32 reg = GPIO_DIR;

    reg &= ~(1 << SDA_SHIFT);
    reg |= (1 << SCL_SHIFT) | (direction << SDA_SHIFT);
    GPIO_DIR = reg;
}

static BOOL WaitClockHigh(void) {
    WaitMicroTime(HALF_CLOCK);
    return TRUE;
}

// The data line is inverted when __i2c_ident_flag is 0
#define SET_DATA_HIGH()                                                                                                \
    if (__i2c_ident_flag == 0) {                                                                                       \
        SetData(0);                                                                                                    \
    } else {                                                                                                           \
        SetData(1);                                                                                                    \
    }

#define SET_DATA_LOW()                                                                                                 \
    if (__i2c_ident_flag == 0) {                                                                                       \
        SetData(1);                                                                                                    \
    } else {                                                                                                           \
        SetData(0);                                                                                                    \
    }

BOOL sendSlaveAddr(u8 address) {
    int i;

    SET_DATA_LOW();
    WaitMicroTime(HALF_CLOCK);
    SetClock(0);

    for (i = 0; i < 8; i++) {
        if (address & 0x80) {
            SET_DATA_HIGH();
        } else {
            SET_DATA_LOW();
        }
        WaitMicroTime(HALF_CLOCK);
        SetClock(1);
        if (!WaitClockHigh()) {
            return FALSE;
        }
        SetClock(0);
        address <<= 1;
    }

    OpenBus(DIR_READ);
    WaitMicroTime(HALF_CLOCK);
    SetClock(1);
    if (!WaitClockHigh()) {
        return FALSE;
    }
    if (__i2c_ident_flag == 1 && GetData() != 0) {
        return FALSE;
    }

    SET_DATA_LOW();
    OpenBus(DIR_WRITE);
    SetClock(0);
    return TRUE;
}

BOOL __VISendI2CData(u8 address, u8* data, s32 size) {
    int i;
    u8 value;
    BOOL enabled;

    if (__i2c_ident_first == 0) {
        DetectPolarity();
        __i2c_ident_first = 1;
    }

    enabled = OSDisableInterrupts();

    // Start condition
    OpenBus(DIR_WRITE);
    SetClock(1);
    SET_DATA_HIGH();
    WaitMicroTime(HALF_CLOCK);
    WaitMicroTime(HALF_CLOCK);

    if (!sendSlaveAddr(address)) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    OpenBus(DIR_WRITE);
    while (size != 0) {
        value = *data++;
        for (i = 0; i < 8; i++) {
            if (value & 0x80) {
                SET_DATA_HIGH();
            } else {
                SET_DATA_LOW();
            }
            WaitMicroTime(HALF_CLOCK);
            SetClock(1);
            if (!WaitClockHigh()) {
                OSRestoreInterrupts(enabled);
                return FALSE;
            }
            SetClock(0);
            value <<= 1;
        }

        OpenBus(DIR_READ);
        WaitMicroTime(HALF_CLOCK);
        SetClock(1);
        if (!WaitClockHigh()) {
            OSRestoreInterrupts(enabled);
            return FALSE;
        }
        if (__i2c_ident_flag == 1 && GetData() != 0) {
            OSRestoreInterrupts(enabled);
            return FALSE;
        }

        SET_DATA_LOW();
        OpenBus(DIR_WRITE);
        SetClock(0);
        size--;
    }

    // Stop condition
    OpenBus(DIR_WRITE);
    SET_DATA_LOW();
    WaitMicroTime(HALF_CLOCK);
    SetClock(1);
    WaitMicroTime(HALF_CLOCK);
    SET_DATA_HIGH();

    OSRestoreInterrupts(enabled);
    return TRUE;
}
