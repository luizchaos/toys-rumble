#include "revolution/os/OSInterrupt.h"
#include "revolution/wpad/WPADInternal.h"
#include "string.h"

// The remote takes up to 16 bytes per command
#define BLOCK_SIZE 16

#define TITLE_LENGTH 16

// Commands needed to write the game information twice and to start the data
#define GAME_DATA_COMMANDS 9

static u16 sGameTitle[TITLE_LENGTH + 1];

static s32 WriteBlock(s32 chan, u16 length);

void WPADiClearMemBlock(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];

    wpd->transfer.active = FALSE;
    wpd->transfer.data = NULL;
    wpd->transfer.length = 0;
    wpd->transfer.address = 0;
    wpd->transfer.callback = NULL;
}

static void FinishCallback(s32 chan, s32 result) {
    WPADControlBlock* wpd = _wpdcb[chan];
    WPADCallback callback;

    wpd->transfer.active = FALSE;
    callback = wpd->transfer.callback;
    wpd->transfer.callback = NULL;

    if (callback) {
        callback(chan, result);
    }
}

static void WriteNextCallback(s32 chan, s32 result) {
    WPADControlBlock* wpd = _wpdcb[chan];
    u16 length;

    if (wpd->transfer.length == 0) {
        FinishCallback(chan, result);
        return;
    }

    length = (u16)(wpd->transfer.length > BLOCK_SIZE ? BLOCK_SIZE : wpd->transfer.length);

    if (result == WPAD_ERR_NONE) {
        wpd->transfer.length -= length;
        wpd->transfer.address += BLOCK_SIZE;
        wpd->transfer.data += BLOCK_SIZE;
        WriteBlock(chan, length);
    } else if (result == WPAD_ERR_BUSY) {
        WriteBlock(chan, length);
    } else {
        FinishCallback(chan, result);
    }
}

static s32 WriteBlock(s32 chan, u16 length) {
    BOOL enabled;
    s32 result;
    WPADControlBlock* wpd = _wpdcb[chan];

    enabled = OSDisableInterrupts();
    result = WPADWriteMemoryAsync(chan, wpd->transfer.data, length, wpd->transfer.address, WriteNextCallback);
    OSRestoreInterrupts(enabled);
    return result;
}

// The data is only written when at least one copy of the game information was
static void GameInfoWrittenCallback(s32 chan, s32 result) {
    WPADControlBlock* wpd = _wpdcb[chan];
    u16 length;

    if (wpd->gameInfoResults[1] == WPAD_ERR_NONE) {
        wpd->gameInfoResults[1] = result == WPAD_ERR_NONE ? WPAD_ERR_NONE : WPAD_ERR_TRANSFER;
    }

    if (result == WPAD_ERR_NONE) {
        if (wpd->gameInfoResults[0] == WPAD_ERR_NONE || wpd->gameInfoResults[1] == WPAD_ERR_NONE) {
            length = (u16)(wpd->transfer.length > BLOCK_SIZE ? BLOCK_SIZE : wpd->transfer.length);
            wpd->transfer.length -= length;
            WriteBlock(chan, length);
            return;
        }

        result = WPAD_ERR_TRANSFER;
    }

    if (wpd->transfer.callback) {
        wpd->transfer.active = FALSE;
        wpd->transfer.callback(chan, result);
        wpd->transfer.callback = NULL;
    }
}

static void FirstCopyCallback(s32 chan, s32 result) {
    WPADControlBlock* wpd = _wpdcb[chan];

    if (wpd->gameInfoResults[0] == WPAD_ERR_NONE) {
        wpd->gameInfoResults[0] = result == WPAD_ERR_NONE ? WPAD_ERR_NONE : WPAD_ERR_TRANSFER;
    }
}

static void SecondCopyCallback(s32 chan, s32 result) {
    WPADControlBlock* wpd = _wpdcb[chan];

    if (wpd->gameInfoResults[1] == WPAD_ERR_NONE) {
        wpd->gameInfoResults[1] = result == WPAD_ERR_NONE ? WPAD_ERR_NONE : WPAD_ERR_TRANSFER;
    }
}

#define WRITE_GAME_INFO(offset, length, copy, callback) \
    WPADWriteMemoryAsync(chan, (u8*)&wpd->gameInfo + (offset), length, (copy) + (offset), callback)

s32 WPADWriteGameData(s32 chan, void* data, u16 length, u16 offset, WPADCallback callback) {
    BOOL enabled;
    WPADControlBlock* wpd = _wpdcb[chan];
    s32 status;
    BOOL setup;
    u8 i;

    enabled = OSDisableInterrupts();
    status = wpd->status;
    setup = wpd->setup;

    if (status == WPAD_ERR_NO_CONTROLLER) {
        goto end;
    }

    if (!setup) {
        status = WPAD_ERR_BUSY;
        goto end;
    }

    if (!wpd->transfer.active) {
        if (!WPADiIsAvailableCmdQueue(&wpd->queue, GAME_DATA_COMMANDS)) {
            status = WPAD_ERR_BUSY;
            goto end;
        }

        wpd->transfer.active = TRUE;
        wpd->transfer.callback = callback;
        wpd->transfer.length = length;
        wpd->transfer.address = (u32)(offset + MEMORY_GAME_DATA);
        wpd->transfer.data = (u8*)data;

        memcpy(wpd->gameInfo.code, WPADiGetGameCode(), sizeof(wpd->gameInfo.code));
        memcpy(wpd->gameInfo.title, sGameTitle, sizeof(wpd->gameInfo.title));
        wpd->gameInfo.time = OSGetTime();
        wpd->gameInfo.type = WPADiGetGameType();

        wpd->gameInfo.checksum = 0;
        for (i = 0; i < WPAD_GAME_INFO_CHECKED_SIZE; i++) {
            wpd->gameInfo.checksum += ((u8*)&wpd->gameInfo)[i];
        }
        wpd->gameInfo.checksum += 0x55;

        wpd->gameInfoResults[1] = wpd->gameInfoResults[0] = WPAD_ERR_NONE;

        WRITE_GAME_INFO(0x00, 16, MEMORY_GAME_INFO, FirstCopyCallback);
        WRITE_GAME_INFO(0x10, 16, MEMORY_GAME_INFO, FirstCopyCallback);
        WRITE_GAME_INFO(0x20, 16, MEMORY_GAME_INFO, FirstCopyCallback);
        WRITE_GAME_INFO(0x30, 8, MEMORY_GAME_INFO, FirstCopyCallback);
        WRITE_GAME_INFO(0x00, 16, MEMORY_GAME_INFO_COPY, SecondCopyCallback);
        WRITE_GAME_INFO(0x10, 16, MEMORY_GAME_INFO_COPY, SecondCopyCallback);
        WRITE_GAME_INFO(0x20, 16, MEMORY_GAME_INFO_COPY, SecondCopyCallback);
        WRITE_GAME_INFO(0x30, 8, MEMORY_GAME_INFO_COPY, GameInfoWrittenCallback);

        OSRestoreInterrupts(enabled);
        return WPAD_ERR_NONE;
    } else {
        status = WPAD_ERR_BUSY;
    }

end:
    OSRestoreInterrupts(enabled);

    if (callback) {
        callback(chan, status);
    }

    return status;
}

s32 WPADReadGameData(s32 chan, void* data, u16 length, u16 offset, WPADCallback callback) {
    WPADControlBlock* wpd = _wpdcb[chan];
    s32 status;
    BOOL enabled;
    BOOL setup;

    enabled = OSDisableInterrupts();
    status = wpd->status;
    setup = wpd->setup;

    if (status == WPAD_ERR_NO_CONTROLLER) {
        goto end;
    }

    if (!setup) {
        status = WPAD_ERR_BUSY;
        goto end;
    }

    if (!wpd->transfer.active) {
        status = (wpd->gameInfoResults[0] == WPAD_ERR_NONE || wpd->gameInfoResults[1] == WPAD_ERR_NONE)
                     ? WPAD_ERR_NONE
                     : WPAD_ERR_BROKEN;

        // A game can only read its own data
        if (status == WPAD_ERR_NONE) {
            if (memcmp(wpd->gameInfo.code, WPADiGetGameCode(), sizeof(wpd->gameInfo.code)) == 0) {
                wpd->transfer.active = TRUE;
                wpd->transfer.callback = callback;
                OSRestoreInterrupts(enabled);
                return WPADReadMemoryAsync(chan, data, length, (u32)(offset + MEMORY_GAME_DATA), FinishCallback);
            } else {
                status = WPAD_ERR_NOPERM;
            }
        }
    } else {
        status = WPAD_ERR_BUSY;
    }

end:
    OSRestoreInterrupts(enabled);

    if (callback) {
        callback(chan, status);
    }

    return status;
}

s32 WPADReadMemoryAsync(s32 chan, void* data, u16 length, u32 address, WPADCallback callback) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL sent;
    BOOL enabled;
    BOOL setup;
    s32 status = WPAD_ERR_NONE;

    enabled = OSDisableInterrupts();
    status = wpd->status;
    setup = wpd->setup;
    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        goto end;
    }

    if (!setup) {
        status = WPAD_ERR_BUSY;
        goto end;
    }

    sent = WPADiSendReadData(&wpd->queue, data, length, address, callback);
    status = sent ? WPAD_ERR_NONE : WPAD_ERR_BUSY;

end:
    if (status != WPAD_ERR_NONE && callback) {
        callback(chan, status);
    }

    return status;
}

s32 WPADWriteMemoryAsync(s32 chan, void* data, u16 length, u32 address, WPADCallback callback) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL sent;
    BOOL enabled;
    BOOL setup;
    s32 status = WPAD_ERR_NONE;

    enabled = OSDisableInterrupts();
    status = wpd->status;
    setup = wpd->setup;
    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        goto end;
    }

    if (!setup) {
        status = WPAD_ERR_BUSY;
        goto end;
    }

    sent = WPADiSendWriteData(&wpd->queue, data, length, address, callback);
    status = sent ? WPAD_ERR_NONE : WPAD_ERR_BUSY;

end:
    if (status != WPAD_ERR_NONE && callback) {
        callback(chan, status);
    }

    return status;
}

s32 WPADGetGameTitleUtf16(s32 chan, u16** title) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled;
    s32 status;

    enabled = OSDisableInterrupts();

    status = (wpd->gameInfoResults[0] == WPAD_ERR_NONE || wpd->gameInfoResults[1] == WPAD_ERR_NONE)
                 ? WPAD_ERR_NONE
                 : WPAD_ERR_INVALID;
    if (status == WPAD_ERR_NONE) {
        *title = wpd->gameInfo.title;
    } else {
        *title = NULL;
    }

    OSRestoreInterrupts(enabled);
    return status;
}

void WPADSetGameTitleUtf16(const u16* title) {
    int i;

    for (i = 0; i < TITLE_LENGTH; i++) {
        sGameTitle[i] = title[i];
        if (title[i] == 0) {
            break;
        }
    }

    sGameTitle[TITLE_LENGTH] = 0;
}

s32 WPADWriteExtReg(s32 chan, void* data, u16 length, u16 address, WPADCallback callback) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL sent;
    BOOL enabled;
    BOOL setup;
    s32 status = WPAD_ERR_NONE;

    enabled = OSDisableInterrupts();
    status = wpd->status;
    setup = wpd->setup;
    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        goto end;
    }

    if (!setup) {
        status = WPAD_ERR_BUSY;
        goto end;
    }

    sent = WPADiSendWriteData(&wpd->queue, data, length, address | EXTENSION_BASE, callback);
    status = sent ? WPAD_ERR_NONE : WPAD_ERR_BUSY;

end:
    if (status != WPAD_ERR_NONE && callback) {
        callback(chan, status);
    }

    return status;
}
