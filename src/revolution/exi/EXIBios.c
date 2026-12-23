#include "revolution/exi.h"

#include "revolution/os/OSBoot.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSTime.h"
#include "string.h"

#define REGS_PER_CHANNEL 5

// Registers of one channel
#define EXI_CPR 0
#define EXI_MAR 1
#define EXI_LENGTH 2
#define EXI_CR 3
#define EXI_DATA 4

volatile u32 __EXIRegs[16] : 0xCD006800;
#define EXI_REG(chan, reg) (__EXIRegs[((chan) * REGS_PER_CHANNEL) + (reg)])

#define CPR_EXIINTMSK (1 << 0)
#define CPR_EXIINT (1 << 1)
#define CPR_TCINTMSK (1 << 2)
#define CPR_TCINT (1 << 3)
#define CPR_CLK_SHIFT 4
#define CPR_CLK_MASK (7 << CPR_CLK_SHIFT)
#define CPR_CS_SHIFT 7
#define CPR_CS0 (1 << 7)
#define CPR_EXTINTMSK (1 << 10)
#define CPR_EXTINT (1 << 11)
#define CPR_EXT (1 << 12)
#define CPR_ROMDIS (1 << 13)

#define CPR_INTERRUPT_MASKS (CPR_EXIINTMSK | CPR_TCINTMSK | CPR_EXTINTMSK)
#define CPR_KEEP (CPR_INTERRUPT_MASKS | CPR_CLK_MASK | (7 << CPR_CS_SHIFT))

#define CR_TSTART (1 << 0)
#define CR_DMA (1 << 1)
#define CR(start, dma, type, length)                                                                                   \
    (((u32)(start) << 0) | ((u32)(dma) << 1) | ((u32)(type) << 2) | ((u32)(length) << 4))
#define TRANSFER_RUNNING(chan) (((u32)EXI_REG(chan, EXI_CR) & CR_TSTART) >> 0)

#define STATE_DMA 0x01
#define STATE_IMM 0x02
#define STATE_BUSY (STATE_DMA | STATE_IMM)
#define STATE_SELECTED 0x04
#define STATE_ATTACHED 0x08
#define STATE_LOCKED 0x10

// Each channel has an EXI, a transfer complete and an external interrupt
#define INTERRUPT_EXI(chan) (9 + 3 * (chan))
#define INTERRUPT_TC(chan) (10 + 3 * (chan))
#define INTERRUPT_EXT(chan) (11 + 3 * (chan))
#define INTERRUPT_DEBUGGER 25
#define INTERRUPT_BIT(interrupt) (0x80000000u >> (interrupt))

#define MASK_EXI(chan) (INTERRUPT_BIT(INTERRUPT_EXI(0)) >> (3 * (chan)))
#define MASK_TC(chan) (INTERRUPT_BIT(INTERRUPT_TC(0)) >> (3 * (chan)))
#define MASK_EXT(chan) (INTERRUPT_BIT(INTERRUPT_EXT(0)) >> (3 * (chan)))
#define MASK_ALL 0x7F8000

#define ID_BARNACLE 0x07010000

#define DI_CONFIG_NONE 0xFF
#define CONSOLE_CLASS_MASK 0xF0000000
#define CONSOLE_CLASS_EMULATOR 0x20000000
#define DEVICE_CODE_NO_CHECK (0x8000 | 0x200)

// Time a card must stay in the slot before it counts as inserted, in tenths of a second
#define PROBE_TIME (300 / 100)

typedef struct EXIControl {
    EXICallback exiCallback;
    EXICallback tcCallback;
    EXICallback extCallback;
    volatile u32 state;
    int immLen;
    u8* immBuf;
    u32 dev;
    u32 id;
    s32 idTime;
    int items;
    struct {
        u32 dev;
        EXICallback callback;
    } queue[3];
} EXIControl;

s32 __EXIProbeStartTime[2] : 0x800030C0;
volatile u16 __OSDeviceCode : 0x800030E6;

static EXIControl Ecb[EXI_MAX_CHAN];
static u32 IDSerialPort1;
const char* __EXIVersion = "<< RVL_SDK - EXI \trelease build: Feb 27 2009 10:02:03 (0x4302_145) >>";

u32 __OSGetDIConfig(void);

static BOOL __EXIProbe(s32 chan);

static void SetExiInterruptMask(s32 chan, EXIControl* exi) {
    EXIControl* exi2;

    exi2 = &Ecb[2];
    switch (chan) {
        case 0:
            if ((exi->exiCallback == 0 && exi2->exiCallback == 0) || (exi->state & STATE_LOCKED)) {
                __OSMaskInterrupts(MASK_EXI(0) | MASK_EXI(2));
            } else {
                __OSUnmaskInterrupts(MASK_EXI(0) | MASK_EXI(2));
            }
            break;
        case 1:
            if (exi->exiCallback == 0 || (exi->state & STATE_LOCKED)) {
                __OSMaskInterrupts(MASK_EXI(1));
            } else {
                __OSUnmaskInterrupts(MASK_EXI(1));
            }
            break;
        case 2:
            if (__OSGetInterruptHandler(INTERRUPT_DEBUGGER) == NULL || (exi->state & STATE_LOCKED)) {
                __OSMaskInterrupts(INTERRUPT_BIT(INTERRUPT_DEBUGGER));
            } else {
                __OSUnmaskInterrupts(INTERRUPT_BIT(INTERRUPT_DEBUGGER));
            }
            break;
    }
}

static void CompleteTransfer(s32 chan) {
    EXIControl* exi = &Ecb[chan];
    u8* buffer;
    u32 data;
    int i;
    int length;

    if (exi->state & STATE_BUSY) {
        if ((exi->state & STATE_IMM) && exi->immLen != 0) {
            length = exi->immLen;
            buffer = exi->immBuf;
            data = EXI_REG(chan, EXI_DATA);
            for (i = 0; i < length; i++) {
                *buffer++ = (u8)((data >> ((3 - i) * 8)) & 0xFF);
            }
        }
        exi->state &= ~STATE_BUSY;
    }
}

BOOL EXIImm(s32 chan, void* buffer, s32 length, u32 type, EXICallback callback) {
    EXIControl* exi = &Ecb[chan];
    BOOL enabled;

    enabled = OSDisableInterrupts();
    if ((exi->state & STATE_BUSY) || !(exi->state & STATE_SELECTED)) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    exi->tcCallback = callback;
    if (exi->tcCallback) {
        EXIClearInterrupts(chan, FALSE, TRUE, FALSE);
        __OSUnmaskInterrupts(MASK_TC(chan));
    }
    exi->state |= STATE_IMM;

    if (type != EXI_READ) {
        u32 data;
        int i;

        data = 0;
        for (i = 0; i < length; i++) {
            data |= ((u8*)buffer)[i] << ((3 - i) * 8);
        }
        EXI_REG(chan, EXI_DATA) = data;
    }
    exi->immBuf = buffer;
    exi->immLen = (type != EXI_WRITE) ? length : 0;
    EXI_REG(chan, EXI_CR) = CR(1, 0, type, length - 1);

    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL EXIImmEx(s32 chan, void* buffer, s32 length, u32 type) {
    s32 chunk;

    while (length != 0) {
        chunk = (length < 4) ? length : 4;
        if (!EXIImm(chan, buffer, chunk, type, NULL)) {
            return FALSE;
        }
        if (!EXISync(chan)) {
            return FALSE;
        }
        (u8*)buffer += chunk;
        length -= chunk;
    }
    return TRUE;
}

BOOL EXIDma(s32 chan, void* buffer, s32 length, u32 type, EXICallback callback) {
    EXIControl* exi = &Ecb[chan];
    BOOL enabled;

    enabled = OSDisableInterrupts();
    if ((exi->state & STATE_BUSY) || !(exi->state & STATE_SELECTED)) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    exi->tcCallback = callback;
    if (exi->tcCallback) {
        EXIClearInterrupts(chan, FALSE, TRUE, FALSE);
        __OSUnmaskInterrupts(MASK_TC(chan));
    }
    exi->state |= STATE_DMA;

    EXI_REG(chan, EXI_MAR) = (u32)buffer & 0xFFFFFFE0;
    EXI_REG(chan, EXI_LENGTH) = length;
    EXI_REG(chan, EXI_CR) = (4 * type) | (CR_DMA | CR_TSTART);

    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL EXISync(s32 chan) {
    EXIControl* exi = &Ecb[chan];
    BOOL success = FALSE;
    BOOL enabled;

    while (exi->state & STATE_SELECTED) {
        if (TRANSFER_RUNNING(chan) == 0) {
            enabled = OSDisableInterrupts();
            if (exi->state & STATE_SELECTED) {
                CompleteTransfer(chan);
                // The ID of a debug adapter counts as a failed read, unless one of these exceptions applies
                if (__OSGetDIConfig() != DI_CONFIG_NONE ||
                    (OSGetConsoleType() & CONSOLE_CLASS_MASK) == CONSOLE_CLASS_EMULATOR || exi->immLen != 4 ||
                    (EXI_REG(chan, EXI_CPR) & CPR_CLK_MASK) != 0 ||
                    (EXI_REG(chan, EXI_DATA) != 0x01010000 && EXI_REG(chan, EXI_DATA) != 0x05070000 &&
                     EXI_REG(chan, EXI_DATA) != 0x04220001) ||
                    __OSDeviceCode == DEVICE_CODE_NO_CHECK) {
                    success = TRUE;
                }
            }
            OSRestoreInterrupts(enabled);
            break;
        }
    }
    return success;
}

u32 EXIClearInterrupts(s32 chan, BOOL exi, BOOL tc, BOOL ext) {
    u32 cpr;
    u32 previous;

    previous = cpr = EXI_REG(chan, EXI_CPR);
    cpr &= CPR_KEEP;
    if (exi) {
        cpr |= CPR_EXIINT;
    }
    if (tc) {
        cpr |= CPR_TCINT;
    }
    if (ext) {
        cpr |= CPR_EXTINT;
    }
    EXI_REG(chan, EXI_CPR) = cpr;
    return previous;
}

EXICallback EXISetExiCallback(s32 chan, EXICallback callback) {
    EXIControl* exi = &Ecb[chan];
    EXICallback previous;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    previous = exi->exiCallback;
    exi->exiCallback = callback;
    if (chan != EXI_CHAN_2) {
        SetExiInterruptMask(chan, exi);
    } else {
        SetExiInterruptMask(0, &Ecb[0]);
    }
    OSRestoreInterrupts(enabled);
    return previous;
}

void EXIProbeReset(void) {
    __EXIProbeStartTime[0] = __EXIProbeStartTime[1] = 0;
    Ecb[0].idTime = Ecb[1].idTime = 0;
    __EXIProbe(0);
    __EXIProbe(1);
}

static BOOL __EXIProbe(s32 chan) {
    EXIControl* exi = &Ecb[chan];
    BOOL enabled;
    BOOL present;
    u32 cpr;
    s32 now;

    if (chan == EXI_CHAN_2) {
        return TRUE;
    }

    present = TRUE;
    enabled = OSDisableInterrupts();
    cpr = EXI_REG(chan, EXI_CPR);
    if (!(exi->state & STATE_ATTACHED)) {
        if (cpr & CPR_EXTINT) {
            EXIClearInterrupts(chan, FALSE, FALSE, TRUE);
            __EXIProbeStartTime[chan] = exi->idTime = 0;
        }
        if (cpr & CPR_EXT) {
            now = (s32)(OSTicksToMilliseconds(OSGetTime()) / 100) + 1;
            if (__EXIProbeStartTime[chan] == 0) {
                __EXIProbeStartTime[chan] = now;
            }
            if (now - __EXIProbeStartTime[chan] < PROBE_TIME) {
                present = FALSE;
            }
        } else {
            __EXIProbeStartTime[chan] = exi->idTime = 0;
            present = FALSE;
        }
    } else if (!(cpr & CPR_EXT) || (cpr & CPR_EXTINT)) {
        __EXIProbeStartTime[chan] = exi->idTime = 0;
        present = FALSE;
    }
    OSRestoreInterrupts(enabled);
    return present;
}

BOOL EXIProbe(s32 chan) {
    EXIControl* exi = &Ecb[chan];
    BOOL present;
    u32 id;

    present = __EXIProbe(chan);
    if (present && exi->idTime == 0) {
        present = EXIGetID(chan, 0, &id) ? TRUE : FALSE;
    }
    return present;
}

static BOOL __EXIAttach(s32 chan, EXICallback callback) {
    EXIControl* exi = &Ecb[chan];
    BOOL enabled;

    enabled = OSDisableInterrupts();
    if ((exi->state & STATE_ATTACHED) || __EXIProbe(chan) == FALSE) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }
    EXIClearInterrupts(chan, TRUE, FALSE, FALSE);
    exi->extCallback = callback;
    __OSUnmaskInterrupts(MASK_EXT(chan));
    exi->state |= STATE_ATTACHED;
    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL EXIAttach(s32 chan, EXICallback callback) {
    EXIControl* exi = &Ecb[chan];
    BOOL enabled;
    BOOL attached;

    EXIProbe(chan);
    enabled = OSDisableInterrupts();
    if (exi->idTime == 0) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }
    attached = __EXIAttach(chan, callback);
    OSRestoreInterrupts(enabled);
    return attached;
}

BOOL EXIDetach(s32 chan) {
    EXIControl* exi = &Ecb[chan];
    BOOL enabled;

    enabled = OSDisableInterrupts();
    if (!(exi->state & STATE_ATTACHED)) {
        OSRestoreInterrupts(enabled);
        return TRUE;
    }
    if ((exi->state & STATE_LOCKED) && exi->dev == 0) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }
    exi->state &= ~STATE_ATTACHED;
    __OSMaskInterrupts((INTERRUPT_BIT(INTERRUPT_EXI(0)) | INTERRUPT_BIT(INTERRUPT_EXT(0))) >> (3 * chan));
    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL EXISelect(s32 chan, u32 dev, u32 freq) {
    EXIControl* exi = &Ecb[chan];
    u32 cpr;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    if ((exi->state & STATE_SELECTED) ||
        (chan != EXI_CHAN_2 && ((dev == 0 && !(exi->state & STATE_ATTACHED) && !__EXIProbe(chan)) ||
                                !(exi->state & STATE_LOCKED) || exi->dev != dev))) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    exi->state |= STATE_SELECTED;
    cpr = EXI_REG(chan, EXI_CPR);
    cpr &= CPR_INTERRUPT_MASKS;
    cpr |= (1 << dev << CPR_CS_SHIFT) | (freq << CPR_CLK_SHIFT);
    EXI_REG(chan, EXI_CPR) = cpr;

    if (exi->state & STATE_ATTACHED) {
        switch (chan) {
            case 0:
                __OSMaskInterrupts(MASK_EXT(0));
                break;
            case 1:
                __OSMaskInterrupts(MASK_EXT(1));
                break;
        }
    }
    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL EXIDeselect(s32 chan) {
    EXIControl* exi = &Ecb[chan];
    u32 cpr;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    if (!(exi->state & STATE_SELECTED)) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    exi->state &= ~STATE_SELECTED;
    cpr = EXI_REG(chan, EXI_CPR);
    EXI_REG(chan, EXI_CPR) = cpr & CPR_INTERRUPT_MASKS;

    if (exi->state & STATE_ATTACHED) {
        switch (chan) {
            case 0:
                __OSUnmaskInterrupts(MASK_EXT(0));
                break;
            case 1:
                __OSUnmaskInterrupts(MASK_EXT(1));
                break;
        }
    }
    OSRestoreInterrupts(enabled);

    if (chan != EXI_CHAN_2 && (cpr & CPR_CS0)) {
        return __EXIProbe(chan) ? TRUE : FALSE;
    }
    return TRUE;
}

static void EXIIntrruptHandler(__OSInterrupt interrupt, OSContext* context) {
    s32 chan;
    EXIControl* exi;
    EXICallback callback;

    chan = (interrupt - INTERRUPT_EXI(0)) / 3;
    exi = &Ecb[chan];
    EXIClearInterrupts(chan, TRUE, FALSE, FALSE);
    callback = exi->exiCallback;
    if (callback) {
        OSContext exceptionContext;

        OSClearContext(&exceptionContext);
        OSSetCurrentContext(&exceptionContext);
        callback(chan, context);
        OSClearContext(&exceptionContext);
        OSSetCurrentContext(context);
    }
}

static void TCIntrruptHandler(__OSInterrupt interrupt, OSContext* context) {
    s32 chan;
    EXIControl* exi;
    EXICallback callback;

    chan = (interrupt - INTERRUPT_TC(0)) / 3;
    exi = &Ecb[chan];
    __OSMaskInterrupts(INTERRUPT_BIT(interrupt));
    EXIClearInterrupts(chan, FALSE, TRUE, FALSE);
    callback = exi->tcCallback;
    if (callback) {
        OSContext exceptionContext;

        exi->tcCallback = 0;
        CompleteTransfer(chan);
        OSClearContext(&exceptionContext);
        OSSetCurrentContext(&exceptionContext);
        callback(chan, context);
        OSClearContext(&exceptionContext);
        OSSetCurrentContext(context);
    }
}

static void EXTIntrruptHandler(__OSInterrupt interrupt, OSContext* context) {
    s32 chan;
    EXIControl* exi;
    EXICallback callback;

    chan = (interrupt - INTERRUPT_EXT(0)) / 3;
    __OSMaskInterrupts((INTERRUPT_BIT(INTERRUPT_EXI(0)) | INTERRUPT_BIT(INTERRUPT_EXT(0))) >> (3 * chan));
    exi = &Ecb[chan];
    callback = exi->extCallback;
    exi->state &= ~STATE_ATTACHED;
    if (callback) {
        OSContext exceptionContext;

        OSClearContext(&exceptionContext);
        OSSetCurrentContext(&exceptionContext);
        exi->extCallback = 0;
        callback(chan, context);
        OSClearContext(&exceptionContext);
        OSSetCurrentContext(context);
    }
}

void EXIInit(void) {
    u32 id;

    while (TRANSFER_RUNNING(0) == 1 || TRANSFER_RUNNING(1) == 1 || TRANSFER_RUNNING(2) == 1) {
    }

    __OSMaskInterrupts(MASK_ALL);
    EXI_REG(0, EXI_CPR) = 0;
    EXI_REG(1, EXI_CPR) = 0;
    EXI_REG(2, EXI_CPR) = 0;
    EXI_REG(0, EXI_CPR) = CPR_ROMDIS;

    __OSSetInterruptHandler(INTERRUPT_EXI(0), EXIIntrruptHandler);
    __OSSetInterruptHandler(INTERRUPT_TC(0), TCIntrruptHandler);
    __OSSetInterruptHandler(INTERRUPT_EXT(0), EXTIntrruptHandler);
    __OSSetInterruptHandler(INTERRUPT_EXI(1), EXIIntrruptHandler);
    __OSSetInterruptHandler(INTERRUPT_TC(1), TCIntrruptHandler);
    __OSSetInterruptHandler(INTERRUPT_EXT(1), EXTIntrruptHandler);
    __OSSetInterruptHandler(INTERRUPT_EXI(2), EXIIntrruptHandler);
    __OSSetInterruptHandler(INTERRUPT_TC(2), TCIntrruptHandler);

    EXIGetID(0, 2, &IDSerialPort1);
    if (__OSInIPL) {
        EXIProbeReset();
    } else {
        if (EXIGetID(0, 0, &id) && id == ID_BARNACLE) {
            __OSEnableBarnacle(1, 0);
        } else if (EXIGetID(1, 0, &id) && id == ID_BARNACLE) {
            __OSEnableBarnacle(0, 2);
        }
    }
    OSRegisterVersion(__EXIVersion);
}

BOOL EXILock(s32 chan, u32 dev, EXICallback callback) {
    EXIControl* exi = &Ecb[chan];
    BOOL enabled;
    int i;

    enabled = OSDisableInterrupts();
    if (exi->state & STATE_LOCKED) {
        if (callback) {
            for (i = 0; i < exi->items; i++) {
                if (exi->queue[i].dev == dev) {
                    OSRestoreInterrupts(enabled);
                    return FALSE;
                }
            }
            exi->queue[exi->items].callback = callback;
            exi->queue[exi->items].dev = dev;
            exi->items++;
        }
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    exi->state |= STATE_LOCKED;
    exi->dev = dev;
    SetExiInterruptMask(chan, exi);
    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL EXIUnlock(s32 chan) {
    EXIControl* exi = &Ecb[chan];
    BOOL enabled;
    EXICallback callback;

    enabled = OSDisableInterrupts();
    if (!(exi->state & STATE_LOCKED)) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    exi->state &= ~STATE_LOCKED;
    SetExiInterruptMask(chan, exi);
    if (0 < exi->items) {
        callback = exi->queue[0].callback;
        if (0 < --exi->items) {
            memmove(&exi->queue[0], &exi->queue[1], sizeof(exi->queue[0]) * exi->items);
        }
        callback(chan, 0);
    }
    OSRestoreInterrupts(enabled);
    return TRUE;
}

static void UnlockedHandler(s32 chan, OSContext* context) {
    u32 id;

    EXIGetID(chan, 0, &id);
}

s32 EXIGetID(s32 chan, u32 dev, u32* id) {
    EXIControl* exi = &Ecb[chan];
    BOOL error;
    u32 command;
    s32 startTime;
    BOOL enabled;

    if (chan == 0 && dev == 2 && IDSerialPort1 != 0) {
        *id = IDSerialPort1;
        return 1;
    }

    if (chan < 2 && dev == 0) {
        if (!__EXIProbe(chan)) {
            return 0;
        }
        if (exi->idTime == __EXIProbeStartTime[chan]) {
            *id = exi->id;
            return exi->idTime;
        }
        if (!__EXIAttach(chan, 0)) {
            return 0;
        }
        startTime = __EXIProbeStartTime[chan];
    }

    enabled = OSDisableInterrupts();
    error = !EXILock(chan, dev, (chan < 2 && dev == 0) ? UnlockedHandler : 0);
    if (error == 0) {
        error = !EXISelect(chan, dev, EXI_FREQ_1MHZ);
        if (error == 0) {
            command = 0;
            error |= !EXIImm(chan, &command, 2, EXI_WRITE, 0);
            error |= !EXISync(chan);
            error |= !EXIImm(chan, id, 4, EXI_READ, 0);
            error |= !EXISync(chan);
            error |= !EXIDeselect(chan);
        }
        EXIUnlock(chan);
    }
    OSRestoreInterrupts(enabled);

    if (chan < 2 && dev == 0) {
        EXIDetach(chan);
        enabled = OSDisableInterrupts();
        error |= (startTime != __EXIProbeStartTime[chan]);
        if (error == 0) {
            exi->id = *id;
            exi->idTime = startTime;
        }
        OSRestoreInterrupts(enabled);
        return error ? 0 : exi->idTime;
    }
    return error ? 0 : 1;
}
