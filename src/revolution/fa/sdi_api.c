#include "revolution/fa_system.h"
#include "revolution/ios.h"
#include "revolution/ipc.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSMutex.h"
#include <string.h>

// The SD card through IOS. Only one request at a time.

#define MAX_SLOTS 3
#define PATH_LENGTH 32
#define HEAP_SIZE 2048
#define REQUEST_SIZE 0x24

#define ERROR_FATAL 0xC1000000
#define ERROR_NOT_SELECTED 0xC1000003
#define ERROR_CANCELED 0xC2100000

#define IOCTL_WRITE_REGISTER 1
#define IOCTL_READ_REGISTER 2
#define IOCTL_RESET 4
#define IOCTL_SET_CLOCK 6
#define IOCTL_COMMAND 7
#define IOCTL_GET_STATUS 11
#define IOCTL_GET_OCR 12

#define REGISTER_HOST_CONTROL 0x28

enum {
    STATE_CLOSED,
    STATE_SELECTED,
    STATE_READY,
};

typedef struct CallbackArg {
    FaSdIpcCallback callback;
    void* arg;
    FaSdCard* card;
    u32 command;
    u32 isRegister;
    u32* response;
    u8* request;
} CallbackArg;

u32 gFaSdCardStatus = 0;
static u32 sIsBusy = FALSE;
static u32* sResult = NULL;
static u32* sResponse = NULL;
static u32* sAsyncResponse = NULL;
static u32* sRegister = NULL;
static IOSIoVector* sVectors = NULL;
static IOSHeapId sHeap = -1;
static char sPaths[MAX_SLOTS][PATH_LENGTH] __attribute__((aligned(32)));
static OSMutex sMutex;

s32 FaSdCardReadController(FaSdCard* card, u32 address, u32* value, u32 size) __attribute__((never_inline));

static IOSFd OpenSlot(u32 slot);
static IOSError CommandV(s32 fd, u32 command, u32 type, u32 responseType, u32 arg, u32 data, u32 count, u32 size,
                         u32 flag, u32* response, void* callback, void* callbackArg);
static s32 Command(s32 fd, u32 command, u32 type, u32 responseType, u32 arg, u32 data, u32 count, u32 size, u32 flag,
                   u32* response, void* callback, void* callbackArg);
static s32 SetWidth(FaSdCard* card, u32 width) __attribute__((never_inline));
static s32 GetConfiguration(FaSdCard* card, u32* data);
static s32 GetConditions(FaSdCard* card, u32* data);

IOSError FaSdCardOnEnd(s32 result, void* arg) {
    CallbackArg* data = (CallbackArg*)arg;
    switch (data->command) {
    case FA_SD_RESET: {
        if (result != 0) {
            OSReport("   +++ SD RESET Failed: %d +++\n", result);
            data->card->address = 0;
        } else {
            if (data->card != NULL) {
                data->card->address = *data->response;
                gFaSdCardStatus = FA_SD_STATUS_MEMORY;
                data->card->state = STATE_READY;
            }
        }
        sIsBusy = FALSE;
        break;
    }
    case FA_SD_WRITE:
    case FA_SD_READ:
    case FA_SD_ERASE: {
        sIsBusy = FALSE;
        break;
    }
    }
    if (data->callback != NULL && result != ERROR_CANCELED) {
        data->callback(result, data->arg);
    }
    if (data->request != NULL) {
        iosFree(sHeap, data->request);
    }
    iosFree(sHeap, data);
    return result;
}

s32 FaSdCardReadController(FaSdCard* card, u32 address, u32* value, u32 size) {
    IOSError result;
    if (sHeap < 0) {
        return ERROR_FATAL;
    }
    sRegister[0] = address;
    sRegister[3] = size;
    sRegister[4] = 0;
    if (value != NULL) {
        result = IOS_Ioctl(card->fd, IOCTL_READ_REGISTER, sRegister, 0x18, sResult, 4);
        if (result != IOS_ERROR_OK) {
            return ERROR_FATAL;
        }
        *value = *sResult;
        return result;
    }
    return ERROR_FATAL;
}

s32 FaSdCardGetStatus(FaSdCard* card, u32* status) {
    IOSError result = ERROR_FATAL;
    if (sHeap >= 0 && status != NULL) {
        OSLockMutex(&sMutex);
        if (sIsBusy != FALSE) {
            OSUnlockMutex(&sMutex);
        } else {
            sIsBusy = TRUE;
            OSUnlockMutex(&sMutex);
            result = IOS_Ioctl(card->fd, IOCTL_GET_STATUS, NULL, 0, sResult, 4);
            if (result != IOS_ERROR_OK) {
                sIsBusy = FALSE;
            } else {
                *status = *sResult;
                sIsBusy = FALSE;
            }
        }
    }
    return result;
}

static IOSError CommandV(s32 fd, u32 command, u32 type, u32 responseType, u32 arg, u32 data, u32 count, u32 size,
                         u32 flag, u32* response, void* callback, void* callbackArg) {
    IOSError result;
    u32 inCount, outCount;
    u32* request;
    if (flag != 0) {
        inCount = 2;
        outCount = 1;
    } else {
        inCount = 1;
        outCount = 2;
    }
    request = iosAlloc(sHeap, ((REQUEST_SIZE + 31) & ~31));
    if (request == NULL) {
        result = IOS_ERROR_FAIL_ALLOC;
    } else {
        request[0] = command;
        request[1] = type;
        request[2] = responseType;
        request[3] = arg;
        request[6] = data;
        request[4] = count;
        request[5] = size;
        request[7] = 1;
        sVectors->base = (u8*)request;
        sVectors->length = REQUEST_SIZE;
        sVectors[1].base = (u8*)data;
        sVectors[1].length = count * size;
        sVectors[2].base = (u8*)sResponse;
        sVectors[2].length = 0x10;
        if (callback != NULL) {
            CallbackArg* ipcArg = iosAlloc(sHeap, sizeof(CallbackArg));
            if (ipcArg == NULL) {
                result = IOS_ERROR_FAIL_ALLOC;
            } else {
                ipcArg->callback = callback;
                ipcArg->arg = callbackArg;
                ipcArg->response = response;
                ipcArg->command = command;
                ipcArg->request = (u8*)request;
                result = IOS_IoctlvAsync(fd, IOCTL_COMMAND, inCount, outCount, sVectors, FaSdCardOnEnd, ipcArg);
            }
        } else {
            result = IOS_Ioctlv(fd, IOCTL_COMMAND, inCount, outCount, sVectors);
            if (result == IOS_ERROR_OK && response != NULL) {
                response[0] = sResponse[0];
            }
        }
    }
    if ((callback == NULL || result != IOS_ERROR_OK) && request != NULL) {
        iosFree(sHeap, request);
    }
    return result;
}

static s32 Command(s32 fd, u32 command, u32 type, u32 responseType, u32 arg, u32 data, u32 count, u32 size, u32 flag,
                   u32* response, void* callback, void* callbackArg) {
    s32 result;
    u32* request;
    request = iosAlloc(sHeap, ((REQUEST_SIZE + 63) & ~63));
    if (request == NULL) {
        result = IOS_ERROR_FAIL_ALLOC;
    } else {
        request[0] = command;
        request[1] = type;
        request[2] = responseType;
        request[3] = arg;
        request[6] = data;
        request[4] = count;
        request[5] = size;
        request[7] = flag;
        if (response != NULL) {
            if (callback != NULL) {
                CallbackArg* ipcArg = iosAlloc(sHeap, sizeof(CallbackArg));
                if (ipcArg == NULL) {
                    result = IOS_ERROR_FAIL_ALLOC;
                } else {
                    ipcArg->callback = callback;
                    ipcArg->arg = callbackArg;
                    ipcArg->response = response;
                    ipcArg->command = command;
                    ipcArg->isRegister = TRUE;
                    ipcArg->request = (u8*)request;
                    result = IOS_IoctlAsync(fd, IOCTL_COMMAND, request, REQUEST_SIZE, sResponse, 0x10, FaSdCardOnEnd,
                                            ipcArg);
                    if (result != IOS_ERROR_OK) {
                        result = ERROR_FATAL;
                    }
                }
            } else {
                result = IOS_Ioctl(fd, IOCTL_COMMAND, request, REQUEST_SIZE, sResponse, 0x10);
                if (result != IOS_ERROR_OK) {
                    if (command == FA_SD_SELECT) {
                        result = 0;
                    }
                } else {
                    response[0] = sResponse[0];
                    response[1] = sResponse[1];
                    response[2] = sResponse[2];
                    response[3] = sResponse[3];
                }
            }
        } else {
            result = ERROR_FATAL;
        }
    }
    if ((response == NULL || callback == NULL || result != 0) && request != NULL) {
        iosFree(sHeap, request);
    }
    return result;
}

s32 FaSdCardReset(FaSdCard* card) {
    IOSError result;
    if (sHeap < 0) {
        return ERROR_FATAL;
    }
    OSLockMutex(&sMutex);
    if (sIsBusy != FALSE) {
        OSUnlockMutex(&sMutex);
        return ERROR_FATAL;
    }
    sIsBusy = TRUE;
    OSUnlockMutex(&sMutex);
    result = IOS_Ioctl(card->fd, IOCTL_RESET, NULL, 0, sResult, 4);
    if (result != IOS_ERROR_OK) {
        card->address = 0;
        sIsBusy = FALSE;
        return result;
    }
    card->address = *sResult;
    gFaSdCardStatus = FA_SD_STATUS_MEMORY;
    card->state = STATE_READY;
    sIsBusy = FALSE;
    return result;
}

static IOSFd OpenSlot(u32 slot) {
    IOSError result = IOS_Open(sPaths[slot], 0);
    switch (result) {
    case IOS_ERROR_ACCESS:
    case IOS_ERROR_EXISTS:
        return result;
    }
    return result;
}

static s32 SetClock(s32 fd, u32 divisor) {
    s32 result;
    *sResult = divisor;
    result = IOS_Ioctl(fd, IOCTL_SET_CLOCK, sResult, 4, NULL, 0);
    if (result != 0) {
        result = ERROR_FATAL;
    }
    return result;
}

s32 FaSdCardReadOne(FaSdCard* card, u32 sector, u8* data, u32 count) {
    return FaSdCardReadAsync(card, sector, data, count, NULL, NULL);
}

s32 FaSdCardWriteOne(FaSdCard* card, u32 sector, u8* data, u32 count) {
    return FaSdCardWriteAsync(card, sector, data, count, NULL, NULL);
}

s32 FaSdCardRead(FaSdCard* card, u32 sector, u8* data, u32 count) {
    return FaSdCardReadAsync(card, sector, data, count, NULL, NULL);
}

s32 FaSdCardWrite(FaSdCard* card, u32 sector, u8* data, u32 count) {
    return FaSdCardWriteAsync(card, sector, data, count, NULL, NULL);
}

s32 FaSdCardReadAsync(FaSdCard* card, u32 sector, u8* data, u32 count, FaSdIpcCallback callback, void* arg) {
    s32 result;
    u32 status;
    if (sHeap < 0) {
        return ERROR_FATAL;
    }
    if (card->state == STATE_CLOSED) {
        return ERROR_FATAL;
    }
    if (card->sectors == 0) {
        result = FaSdCardGetSize(card, NULL, NULL, NULL);
        if (result < 0) {
            goto end;
        }
    }
    if (sector + count > card->sectors) {
        result = IOS_ERROR_INVALID;
        goto end;
    }
    OSLockMutex(&sMutex);
    if (sIsBusy) {
        OSUnlockMutex(&sMutex);
        result = ERROR_FATAL;
        goto end;
    }
    sIsBusy = TRUE;
    OSUnlockMutex(&sMutex);
    if (card->state == STATE_READY) {
        u32 blockResponse[4];
        u32 response[4];
        result = Command(card->fd, FA_SD_SELECT, 3, 2, card->address, 0, 0, 0, 0, response, NULL, NULL);
        if (result == 0) {
            card->state = STATE_SELECTED;
            result =
                Command(card->fd, FA_SD_SET_BLOCK_SIZE, 3, 1, FA_SECTOR_SIZE, 0, 0, 0, 0, blockResponse, NULL, NULL);
            if (result == 0) {
                result = SetWidth(card, 4);
                if (result == 0) {
                    result = SetClock(card->fd, 1);
                }
            }
        }
        if (result != 0) {
            sIsBusy = FALSE;
            goto end;
        }
    }
    result = IOS_Ioctl(card->fd, IOCTL_GET_STATUS, NULL, 0, &status, 4);
    if (result < 0) {
        goto end;
    }
    if (!(status & FA_SD_STATUS_LARGE)) {
        sector <<= 9; // The small cards want the offset in bytes
    }
    DCInvalidateRange(data, count << 9);
    result = CommandV(card->fd, FA_SD_READ, 3, 1, sector, (u32)data, count, FA_SECTOR_SIZE, 1, sAsyncResponse,
                      callback, arg);
    if (result != 0) {
        sIsBusy = FALSE;
    }
    if (callback == NULL) {
        sIsBusy = FALSE;
    }
end:
    return result;
}

s32 FaSdCardWriteAsync(FaSdCard* card, u32 sector, u8* data, u32 count, FaSdIpcCallback callback, void* arg) {
    s32 result;
    u32 status;
    if (sHeap < 0) {
        return ERROR_FATAL;
    }
    if (card->state == STATE_CLOSED) {
        return ERROR_FATAL;
    }
    if (card->sectors == 0) {
        result = FaSdCardGetSize(card, NULL, NULL, NULL);
        if (result < 0) {
            goto end;
        }
    }
    if (sector + count > card->sectors) {
        result = IOS_ERROR_INVALID;
        goto end;
    }
    OSLockMutex(&sMutex);
    if (sIsBusy) {
        OSUnlockMutex(&sMutex);
        result = ERROR_FATAL;
        goto end;
    }
    sIsBusy = TRUE;
    OSUnlockMutex(&sMutex);
    if (card->state == STATE_READY) {
        u32 blockResponse[4];
        u32 response[4];
        result = Command(card->fd, FA_SD_SELECT, 3, 2, card->address, 0, 0, 0, 0, response, NULL, NULL);
        if (result == 0) {
            card->state = STATE_SELECTED;
            result =
                Command(card->fd, FA_SD_SET_BLOCK_SIZE, 3, 1, FA_SECTOR_SIZE, 0, 0, 0, 0, blockResponse, NULL, NULL);
            if (result == 0) {
                result = SetWidth(card, 4);
                if (result == 0) {
                    result = SetClock(card->fd, 1);
                }
            }
        }
        if (result != 0) {
            sIsBusy = FALSE;
            goto end;
        }
    }
    result = IOS_Ioctl(card->fd, IOCTL_GET_STATUS, NULL, 0, &status, 4);
    if (result < 0) {
        goto end;
    }
    if (!(status & FA_SD_STATUS_LARGE)) {
        sector <<= 9; // The small cards want the offset in bytes
    }
    DCFlushRange(data, count << 9);
    result = Command(card->fd, FA_SD_WRITE, 3, 1, sector, (u32)data, count, FA_SECTOR_SIZE, 1, sAsyncResponse,
                     callback, arg);
    if (result != 0) {
        sIsBusy = FALSE;
    }
    if (callback == NULL) {
        sIsBusy = FALSE;
    }
end:
    return result;
}

s32 FaSdCardMount(u32 slot, FaSdCard** card) {
    IOSError result = IOS_ERROR_OK;
    if (sHeap < 0) {
        result = ERROR_FATAL;
        goto end;
    }
    if (slot >= MAX_SLOTS + 1) {
        return IOS_ERROR_INVALID;
    }
    if (*card == NULL) {
        return IOS_ERROR_INVALID;
    }
    (*card)->fd = OpenSlot(slot);
    if ((*card)->fd < 0) {
        result = (*card)->fd;
    }
    (*card)->state = STATE_CLOSED;
    (*card)->blockSectors = 0x4000;
    (*card)->sectors = 0;
end:
    return result;
}

// It has no return: the result is the one of IOS_Close
s32 FaSdCardUnmount(FaSdCard* card) {
    card->state = STATE_CLOSED;
    IOS_Close(card->fd);
    card->fd = -1;
}

s32 FaSdCardInit(void) {
    static void* sLow;
    s32 result = 0;
    BOOL isEnabled = OSDisableInterrupts();
    if (sHeap >= 0) {
        OSRestoreInterrupts(isEnabled);
        goto end;
    }
    OSRestoreInterrupts(isEnabled);
    sIsBusy = FALSE;
    OSInitMutex(&sMutex);
    sLow = IPCGetBufferLo();
    IPCGetBufferHi();
    sHeap = iosCreateHeap(sLow, HEAP_SIZE);
    if (sHeap < 0) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto end;
    }
    sResult = iosAlloc(sHeap, 32);
    if (!sResult) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto end;
    }
    sResponse = iosAlloc(sHeap, 32);
    if (!sResponse) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto end;
    }
    sAsyncResponse = iosAlloc(sHeap, 32);
    if (!sAsyncResponse) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto end;
    }
    sRegister = iosAlloc(sHeap, 32);
    if (!sRegister) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto end;
    }
    sVectors = iosAlloc(sHeap, 96);
    if (!sVectors) {
        result = IOS_ERROR_FAIL_ALLOC;
        goto end;
    }
    IPCSetBufferLo((u8*)sLow + HEAP_SIZE);
    strcpy(sPaths[0], "/dev/sdio/slot0");
    strcpy(sPaths[1], "/dev/sdio/slot1");
    strcpy(sPaths[2], "/dev/sdio/slotw");
end:
    return result;
}

s32 FaSdCardReadRegister(FaSdCard* card, u32 command, u32* data, u32 size) {
    s32 result;
    u32 arg = card->address;
    if (sHeap < 0) {
        result = ERROR_FATAL;
        goto end;
    }
    if (card->state == STATE_CLOSED) {
        result = ERROR_FATAL;
        goto end;
    }
    OSLockMutex(&sMutex);
    if (sIsBusy) {
        OSUnlockMutex(&sMutex);
        result = ERROR_FATAL;
        goto end;
    }
    sIsBusy = TRUE;
    OSUnlockMutex(&sMutex);
    if (card->state == STATE_SELECTED) {
        u32 response[4];
        result = Command(card->fd, FA_SD_SELECT, 3, 2, 0, 0, 0, 0, 0, response, NULL, NULL);
        card->state = STATE_READY;
        if (result == ERROR_NOT_SELECTED) {
            result = IOS_ERROR_OK;
        }
        sIsBusy = FALSE;
        if (result != IOS_ERROR_OK) {
            goto end;
        }
    }
    if (data == NULL || size == 0) {
        result = IOS_ERROR_INVALID;
        sIsBusy = FALSE;
        goto end;
    }
    switch (command) {
    case FA_SD_GET_CID:
    case FA_SD_GET_CSD: {
        break;
    }
    case FA_SD_GET_SCR: {
        result = GetConfiguration(card, data);
        sIsBusy = FALSE;
        goto end;
    }
    case FA_SD_GET_OCR: {
        result = GetConditions(card, data);
        sIsBusy = FALSE;
        goto end;
    }
    case FA_SD_GET_ADDRESS: {
        data[0] = card->address;
        result = IOS_ERROR_OK;
        sIsBusy = FALSE;
        goto end;
    }
    default: {
        return IOS_ERROR_INVALID;
    }
    }
    result = Command(card->fd, command, 3, 3, arg, 0, 0, 0, 0, data, NULL, NULL);
    sIsBusy = FALSE;
end:
    return result;
}

static s32 GetConfiguration(FaSdCard* card, u32* data) {
    s32 result = ERROR_FATAL;
    u32 response[4];
    if (data != NULL) {
        Command(card->fd, FA_SD_SET_BLOCK_SIZE, 3, 1, 4, 0, 0, 0, 0, response, NULL, NULL);
        result = Command(card->fd, FA_SD_APPLICATION, 3, 1, card->address, 0, 0, 0, 0, response, NULL, NULL);
        if (result != 0) {
            return result;
        }
        Command(card->fd, FA_SD_GET_SCR, 3, 1, 0, (u32)data, 1, 4, 0, response, NULL, NULL);
        result = Command(card->fd, FA_SD_SET_BLOCK_SIZE, 3, 1, FA_SECTOR_SIZE, 0, 0, 0, 0, response, NULL, NULL);
    }
    return result;
}

static s32 GetConditions(FaSdCard* card, u32* data) {
    s32 result = 0;
    if (data != NULL) {
        result = IOS_Ioctl(card->fd, IOCTL_GET_OCR, 0, 0, sResult, 4);
        if (result == IOS_ERROR_OK) {
            *data = *sResult;
        }
    }
    return result;
}

s32 SetWidth(FaSdCard* card, u32 width) {
    u32 response[4];
    u32 arg = width == 4 ? 2 : 0;
    u32 control;
    s32 result;
    result = Command(card->fd, FA_SD_APPLICATION, 3, 1, card->address, 0, 0, 0, 0, response, NULL, NULL);
    if (result != 0) {
        return result;
    }
    result = Command(card->fd, FA_SD_SET_WIDTH, 3, 1, arg, 0, 0, 0, 0, response, NULL, NULL);
    if (result != 0) {
        return result;
    }
    result = FaSdCardReadController(card, REGISTER_HOST_CONTROL, &control, 1);
    if (result != 0) {
        return result;
    }
    if (arg != 0) {
        control |= 2;
    } else {
        control &= ~0x02;
    }
    if (sHeap < 0) {
        return ERROR_FATAL;
    }
    sRegister[0] = REGISTER_HOST_CONTROL;
    sRegister[3] = 1;
    sRegister[4] = control;
    result = IOS_Ioctl(card->fd, IOCTL_WRITE_REGISTER, sRegister, 0x18, NULL, 0);
    if (result != IOS_ERROR_OK) {
        result = ERROR_FATAL;
    }
    return result;
}

s32 FaSdCardGetSize(FaSdCard* card, u32* sectors, u32* blocks, u32* sectorSize) {
    s32 result;
    u32 blockCount;
    u32 sectorCount;
    u32 blockSectors;
    u32 data[4];
    memset(data, 0, sizeof(data));
    result = FaSdCardReadRegister(card, FA_SD_GET_CSD, data, 0x10);
    if (result != 0) {
        return result;
    }
    if ((data[3] >> 0x16) & 3) {
        // SDHC
        blockSectors = 0x80;
        sectorCount = (((data[1] >> 8) & 0x3FFFFF) + 1) * 1024;
        blockCount = ((((data[1] >> 8) & 0x3FFFFF) + 1) * 8) & 0x01FFFFF8;
    } else {
        u32 readLength = (data[2] >> 8) & 0xF;
        u32 size = ((data[2] << 10) & 0xC00) | (data[1] >> 22);
        u32 multiplier = (data[1] >> 7) & 7;
        readLength = readLength >= 9 ? readLength : 9;
        readLength = readLength <= 11 ? readLength : 11;
        blockSectors = (((data[1] << 1) & 0x7E) | (data[0] >> 31)) + 1;
        sectorCount = (1 << (readLength - 9)) * ((size + 1) * (1 << (multiplier + 2)));
        blockCount = ((sectorCount << 9) / blockSectors) >> (readLength - 9);
    }
    card->blockSectors = blockSectors;
    card->blocks = blockCount;
    card->sectors = sectorCount;
    if (sectors != NULL) {
        *sectors = sectorCount;
    }
    if (blocks != NULL) {
        *blocks = sectorCount;
    }
    if (sectorSize != NULL) {
        *sectorSize = FA_SECTOR_SIZE;
    }
    return 0;
}

s32 FaSdCardSetCallback(FaSdCard* card, FaSdEventCallback callback, u32* event) {
    u32 value;
    if (sHeap < 0) {
        return ERROR_FATAL;
    }
    if (callback == NULL) {
        return ERROR_FATAL;
    }
    if (event != NULL) {
        value = *(u32*)event;
    } else {
        return IOS_ERROR_INVALID;
    }
    if (value != FA_SD_EVENT_REMOVE && value != FA_SD_EVENT_INSERT) {
        return IOS_ERROR_INVALID;
    }
    return Command(card->fd, FA_SD_SET_CALLBACK, 0, 0, value, 0, 0, 0, 0, sAsyncResponse, callback, event);
}

s32 FaSdCardClearCallback(FaSdCard* card) {
    u32 response[4] __attribute__((aligned(32)));
    if (sHeap < 0) {
        return ERROR_FATAL;
    }
    return Command(card->fd, FA_SD_CLEAR_CALLBACK, 0, 0, 0, 0, 0, 0, 0, response, NULL, NULL);
}
