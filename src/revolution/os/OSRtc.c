#include "revolution/exi.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSRtc.h"

#define RTC_SRAM_SIZE 64

#define RTC_CMD_READ_SRAM 0x20000100
#define RTC_CMD_READ_FLAGS 0x21000800
#define RTC_CMD_WRITE_FLAGS 0xA1000800
#define RTC_CMD_WRITE_SRAM 0xA0000000
#define RTC_SRAM_ADDRESS 0x100

#define GBS_MODE_IS_INVALID(mode) (((mode) & 0x7C00u) == 0x5000 || ((mode) & 0xC0u) == 0xC0)

typedef struct SramControl {
    u8 sram[RTC_SRAM_SIZE];
    u32 offset;
    BOOL enabled;
    BOOL locked;
    BOOL sync;
    void (*callback)(void);
} SramControl;

static SramControl Scb __attribute__((aligned(32)));

static BOOL ReadSram(void* buffer) {
    BOOL err;
    u32 cmd;

    DCInvalidateRange(buffer, RTC_SRAM_SIZE);

    if (!EXILock(EXI_CHAN_0, EXI_DEV_RTC, NULL)) {
        return FALSE;
    }
    if (!EXISelect(EXI_CHAN_0, EXI_DEV_RTC, EXI_FREQ_8MHZ)) {
        EXIUnlock(EXI_CHAN_0);
        return FALSE;
    }

    cmd = RTC_CMD_READ_SRAM;
    err = FALSE;
    err |= !EXIImm(EXI_CHAN_0, &cmd, sizeof(cmd), EXI_WRITE, NULL);
    err |= !EXISync(EXI_CHAN_0);
    err |= !EXIDma(EXI_CHAN_0, buffer, RTC_SRAM_SIZE, EXI_READ, NULL);
    err |= !EXISync(EXI_CHAN_0);
    err |= !EXIDeselect(EXI_CHAN_0);
    EXIUnlock(EXI_CHAN_0);

    return !err;
}

static BOOL WriteSram(void* buffer, u32 offset, u32 size);

void WriteSramCallback(s32 chan, OSContext* context) {
    Scb.sync = WriteSram(Scb.sram + Scb.offset, Scb.offset, RTC_SRAM_SIZE - Scb.offset);
    if (Scb.sync) {
        Scb.offset = RTC_SRAM_SIZE;
    }
}

static BOOL WriteSram(void* buffer, u32 offset, u32 size) {
    BOOL err;
    u32 cmd;

    if (!EXILock(EXI_CHAN_0, EXI_DEV_RTC, WriteSramCallback)) {
        return FALSE;
    }
    if (!EXISelect(EXI_CHAN_0, EXI_DEV_RTC, EXI_FREQ_8MHZ)) {
        EXIUnlock(EXI_CHAN_0);
        return FALSE;
    }

    offset <<= 6;
    cmd = (offset + RTC_SRAM_ADDRESS) | RTC_CMD_WRITE_SRAM;
    err = FALSE;
    err |= !EXIImm(EXI_CHAN_0, &cmd, sizeof(cmd), EXI_WRITE, NULL);
    err |= !EXISync(EXI_CHAN_0);
    err |= !EXIImmEx(EXI_CHAN_0, buffer, size, EXI_WRITE);
    err |= !EXIDeselect(EXI_CHAN_0);
    EXIUnlock(EXI_CHAN_0);

    return !err;
}

static void* LockSram(u32 offset) {
    BOOL enabled;

    enabled = OSDisableInterrupts();
    if (Scb.locked) {
        OSRestoreInterrupts(enabled);
        return NULL;
    }

    Scb.enabled = enabled;
    Scb.locked = TRUE;
    return Scb.sram + offset;
}

static BOOL UnlockSram(BOOL commit, u32 offset);

static OSSramEx* __OSLockSramEx(void) {
    return LockSram(sizeof(OSSram));
}

static BOOL __OSUnlockSramEx(BOOL commit) {
    return UnlockSram(commit, sizeof(OSSram));
}

static u16 OSGetGbsMode(void) {
    OSSramEx* sram;
    u16 mode;

    sram = __OSLockSramEx();
    mode = sram->gbs;
    __OSUnlockSramEx(FALSE);
    return mode;
}

static void OSSetGbsMode(u16 mode) {
    OSSramEx* sram;

    if (GBS_MODE_IS_INVALID(mode)) {
        mode = 0;
    }

    sram = __OSLockSramEx();
    if (mode == sram->gbs) {
        __OSUnlockSramEx(FALSE);
        return;
    }
    sram->gbs = mode;
    __OSUnlockSramEx(TRUE);
}

void __OSInitSram(void) {
    Scb.enabled = FALSE;
    Scb.locked = FALSE;
    Scb.sync = ReadSram(Scb.sram);
    Scb.offset = RTC_SRAM_SIZE;
    OSSetGbsMode(OSGetGbsMode());
}

static BOOL UnlockSram(BOOL commit, u32 offset) {
    if (commit) {
        if (offset == 0) {
            u16* word;
            OSSram* sram = (OSSram*)Scb.sram;

            if ((sram->flags & 3u) > 2) {
                sram->flags &= ~3;
            }

            sram->checkSum = sram->checkSumInv = 0;
            for (word = (u16*)&sram->counterBias; word < (u16*)(Scb.sram + sizeof(OSSram)); word++) {
                sram->checkSum += *word;
                sram->checkSumInv += ~*word;
            }
        }

        if (offset < Scb.offset) {
            Scb.offset = offset;
        }

        if (Scb.offset <= sizeof(OSSram)) {
            OSSramEx* sram = (OSSramEx*)(Scb.sram + sizeof(OSSram));

            if (GBS_MODE_IS_INVALID(sram->gbs)) {
                sram->gbs = 0;
            }
        }

        Scb.sync = WriteSram(Scb.sram + Scb.offset, Scb.offset, RTC_SRAM_SIZE - Scb.offset);
        if (Scb.sync) {
            Scb.offset = RTC_SRAM_SIZE;
        }
    }

    Scb.locked = FALSE;
    OSRestoreInterrupts(Scb.enabled);
    return Scb.sync;
}

BOOL __OSSyncSram(void) {
    return Scb.sync;
}

BOOL __OSReadROM(void* buffer, s32 length, s32 offset) {
    BOOL err;
    u32 cmd;

    DCInvalidateRange(buffer, length);

    if (!EXILock(EXI_CHAN_0, EXI_DEV_RTC, NULL)) {
        return FALSE;
    }
    if (!EXISelect(EXI_CHAN_0, EXI_DEV_RTC, EXI_FREQ_8MHZ)) {
        EXIUnlock(EXI_CHAN_0);
        return FALSE;
    }

    cmd = offset << 6;
    err = FALSE;
    err |= !EXIImm(EXI_CHAN_0, &cmd, sizeof(cmd), EXI_WRITE, NULL);
    err |= !EXISync(EXI_CHAN_0);
    err |= !EXIDma(EXI_CHAN_0, buffer, length, EXI_READ, NULL);
    err |= !EXISync(EXI_CHAN_0);
    err |= !EXIDeselect(EXI_CHAN_0);
    EXIUnlock(EXI_CHAN_0);

    return !err;
}

u16 OSGetWirelessID(s32 chan) {
    OSSramEx* sram;
    u16 id;

    sram = __OSLockSramEx();
    id = sram->wirelessPadID[chan];
    __OSUnlockSramEx(FALSE);
    return id;
}

void OSSetWirelessID(s32 chan, u16 id) {
    OSSramEx* sram;

    sram = __OSLockSramEx();
    if (sram->wirelessPadID[chan] != id) {
        sram->wirelessPadID[chan] = id;
        __OSUnlockSramEx(TRUE);
        return;
    }
    __OSUnlockSramEx(FALSE);
}

BOOL __OSGetRTCFlags(u32* flags) {
    BOOL err;
    u32 cmd;

    if (!EXILock(EXI_CHAN_0, EXI_DEV_RTC, NULL)) {
        return FALSE;
    }
    if (!EXISelect(EXI_CHAN_0, EXI_DEV_RTC, EXI_FREQ_8MHZ)) {
        EXIUnlock(EXI_CHAN_0);
        return FALSE;
    }

    cmd = RTC_CMD_READ_FLAGS;
    err = FALSE;
    err |= !EXIImm(EXI_CHAN_0, &cmd, sizeof(cmd), EXI_WRITE, NULL);
    err |= !EXISync(EXI_CHAN_0);
    err |= !EXIImm(EXI_CHAN_0, &cmd, sizeof(cmd), EXI_READ, NULL);
    err |= !EXISync(EXI_CHAN_0);
    err |= !EXIDeselect(EXI_CHAN_0);
    EXIUnlock(EXI_CHAN_0);

    *flags = cmd;
    return !err;
}

BOOL __OSClearRTCFlags(void) {
    BOOL err;
    u32 cmd;
    u32 flags = 0;

    if (!EXILock(EXI_CHAN_0, EXI_DEV_RTC, NULL)) {
        return FALSE;
    }
    if (!EXISelect(EXI_CHAN_0, EXI_DEV_RTC, EXI_FREQ_8MHZ)) {
        EXIUnlock(EXI_CHAN_0);
        return FALSE;
    }

    cmd = RTC_CMD_WRITE_FLAGS;
    err = FALSE;
    err |= !EXIImm(EXI_CHAN_0, &cmd, sizeof(cmd), EXI_WRITE, NULL);
    err |= !EXISync(EXI_CHAN_0);
    err |= !EXIImm(EXI_CHAN_0, &flags, sizeof(flags), EXI_WRITE, NULL);
    err |= !EXISync(EXI_CHAN_0);
    err |= !EXIDeselect(EXI_CHAN_0);
    EXIUnlock(EXI_CHAN_0);

    return !err;
}
