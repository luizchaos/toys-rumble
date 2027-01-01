#include "revolution/fa_system.h"
#include <string.h>

// The driver of the USB disks

#define MAX_UNITS 8
#define UNIT_INSERTED 4
#define UNIT_REMOVABLE 0x1000

#define BUFFER_SIZE 0x200
#define MAX_TRANSFER_SIZE 0x10000

#define RESULT_SENSE (-15) // The sense data has the error

typedef struct UsbUnit {
    FaDisk* disk;
    u32 _4[4];
    u32 sectors;
    u32 sectorSize;
    u32 _1C[2];
    u32 flags;
    u32 _28[2];
} UsbUnit;

static UsbUnit sUnits[MAX_UNITS];
static u8* sBuffer;

s32 FaUsbBlockInit(FaDisk* disk);
s32 FaUsbBlockFinalize(FaDisk* disk);
s32 FaUsbBlockMount(FaDisk* disk);
s32 FaUsbBlockUnmount(FaDisk* disk);
s32 FaUsbBlockFormat(FaDisk* disk, const u8* param);
s32 FaUsbBlockRead(FaDisk* disk, u8* data, u32 block, u32 count, u32* done);
s32 FaUsbBlockWrite(FaDisk* disk, const u8* data, u32 block, u32 count, u32* done);
s32 FaUsbBlockGetInfo(FaDisk* disk, FaDiskInfo* info);
static s32 Send(FaUsbPacket* packet, u32 command);

static FaDriver sDriver = {
    FaUsbBlockInit, FaUsbBlockFinalize, FaUsbBlockMount, FaUsbBlockUnmount,
    FaUsbBlockFormat, FaUsbBlockRead, FaUsbBlockWrite, FaUsbBlockGetInfo,
};

static UsbUnit* FindUnit(FaDisk* disk) {
    UsbUnit* unit = NULL;
    int i;
    for (i = 0; i < MAX_UNITS; i++) {
        if (sUnits[i].disk == disk) {
            unit = &sUnits[i];
            break;
        }
    }
    return unit;
}

s32 FaUsbGetDriver(FaDiskDriver* driver, u32 param) {
    if (driver == NULL) {
        return -1;
    }
    driver->funcs = &sDriver;
    driver->param = param;
    return 0;
}

s32 FaUsbBlockInit(FaDisk* disk) {
    FaUsbPacket packet = {0};
    packet.disk = disk;
    return Send(&packet, FA_USB_COMMAND_INIT);
}

s32 FaUsbBlockGetInfo(FaDisk* disk, FaDiskInfo* info) {
    UsbUnit* unit;
    if (disk == NULL || info == NULL) {
        return -1;
    }
    unit = FindUnit(disk);
    if (unit == NULL) {
        return -1;
    }
    info->sectors = unit->sectors;
    info->cylinders = 0;
    info->heads = 0;
    info->trackSectors = 0;
    info->sectorSize = unit->sectorSize;
    info->flags = 0;
    if (unit->flags & UNIT_REMOVABLE) {
        info->flags |= 1;
    }
    info->formatParam = NULL;
    return 0;
}

s32 FaUsbBlockMount(FaDisk* disk) {
    UsbUnit* unit;
    if (disk == NULL) {
        return -1;
    }
    unit = FindUnit(disk);
    if (unit == NULL) {
        return -1;
    }
    return ((unit->flags >> 2) & 1) - 1;
}

s32 FaUsbBlockRead(FaDisk* disk, u8* data, u32 block, u32 count, u32* done) {
    u8 sense[3] = {0, 0, 0};
    u16 stepCount;
    UsbUnit* unit;
    u32 size;
    s32 result;
    u32 sectorSize;
    u8* buffer;
    u32 maxCount;
    BOOL isDirect;
    *done = 0;
    if (disk == NULL || data == NULL) {
        return -1;
    }
    if (count == 0) {
        return 0;
    }
    unit = FindUnit(disk);
    if (unit == NULL) {
        return -1;
    }
    if (!(unit->flags & UNIT_INSERTED)) {
        return -1;
    }
    sectorSize = unit->sectorSize;
    if (sectorSize == 0) {
        return -1;
    }
    if (!FaUsbCanTransfer(data)) {
        maxCount = BUFFER_SIZE / sectorSize;
        if (maxCount == 0) {
            return -1;
        }
        memset(sBuffer, 0, BUFFER_SIZE);
        buffer = sBuffer;
        isDirect = FALSE;
    } else {
        buffer = data;
        maxCount = MAX_TRANSFER_SIZE / sectorSize;
        isDirect = TRUE;
    }
    for (;;) {
        if (count > maxCount) {
            stepCount = (u16)maxCount;
        } else {
            stepCount = (u16)count;
        }
        result = FaUsbRead(unit, block, stepCount, buffer, sense);
        if (result == 0) {
            if (!isDirect) {
                size = stepCount * sectorSize;
                memcpy(data, buffer, size);
                data += size;
            } else {
                buffer += stepCount * sectorSize;
            }
            *done += stepCount;
            count -= stepCount;
            block += stepCount;
            if (count == 0) {
                break;
            }
        } else if (result == RESULT_SENSE) {
            if (FaUsbParseSense(sense) == FA_USB_SENSE_CHANGED && unit->disk != NULL) {
                FaDiskOnInsert(unit->disk);
            }
            result = -1;
            break;
        } else {
            result = -1;
            break;
        }
    }
    return result;
}

s32 FaUsbBlockWrite(FaDisk* disk, const u8* data, u32 block, u32 count, u32* done) {
    u8 sense[3] = {0, 0, 0};
    u16 stepCount;
    UsbUnit* unit;
    u32 sectorSize;
    u8* buffer;
    u32 maxCount;
    BOOL isDirect;
    s32 result;
    *done = 0;
    if (disk == NULL || data == NULL) {
        return -1;
    }
    if (count == 0) {
        return 0;
    }
    unit = FindUnit(disk);
    if (unit == NULL) {
        return -1;
    }
    if (!(unit->flags & UNIT_INSERTED)) {
        return -1;
    }
    sectorSize = unit->sectorSize;
    if (sectorSize == 0) {
        return -1;
    }
    if (!FaUsbCanTransfer(data)) {
        maxCount = BUFFER_SIZE / sectorSize;
        if (maxCount == 0) {
            return -1;
        }
        buffer = sBuffer;
        isDirect = FALSE;
    } else {
        buffer = (u8*)data;
        maxCount = MAX_TRANSFER_SIZE / sectorSize;
        isDirect = TRUE;
    }
    for (;;) {
        if (count > maxCount) {
            stepCount = (u16)maxCount;
        } else {
            stepCount = (u16)count;
        }
        if (!isDirect) {
            memcpy(buffer, data, stepCount * sectorSize);
        }
        result = FaUsbWrite(unit, block, stepCount, buffer, sense);
        if (result == 0) {
            if (!isDirect) {
                data += stepCount * sectorSize;
            }
            if (isDirect) {
                buffer += stepCount * sectorSize;
            }
            *done += stepCount;
            count -= stepCount;
            block += stepCount;
            if (count == 0) {
                break;
            }
        } else if (result == RESULT_SENSE) {
            if (FaUsbParseSense(sense) == FA_USB_SENSE_CHANGED && unit->disk != NULL) {
                FaDiskOnInsert(unit->disk);
            }
            result = -1;
            break;
        } else {
            result = -1;
            break;
        }
    }
    return result;
}

s32 FaUsbBlockFormat(FaDisk* disk, const u8* param) {
    if (disk == NULL) {
        return -1;
    }
    return 0;
}

s32 FaUsbBlockFinalize(FaDisk* disk) {
    FaUsbPacket packet = {0};
    packet.disk = disk;
    return Send(&packet, FA_USB_COMMAND_FINALIZE);
}

s32 FaUsbBlockUnmount(FaDisk* disk) {
    if (disk == NULL) {
        return -1;
    }
    return 0;
}

s32 FaUsbBlockIsInserted(FaDisk* disk) {
    UsbUnit* unit;
    unit = FindUnit(disk);
    if (unit == NULL) {
        return FALSE;
    }
    if (!(unit->flags & UNIT_INSERTED)) {
        return FALSE;
    }
    FaDiskOnInsert(disk);
    return TRUE;
}

static s32 Send(FaUsbPacket* packet, u32 command) {
    s32 result = 0;
    s32 semaphore;
    FaUsbMessage* message;
    int queue;
    queue = FaUsbGetQueue();
    message = (FaUsbMessage*)FaUsbAlloc(gFaUsbHeap, sizeof(FaUsbMessage), 4);
    if (message == NULL) {
        return -1;
    }
    semaphore = FaUsbCreateSemaphore(0, 0);
    if (semaphore <= 0) {
        FaUsbFree(gFaUsbHeap, message);
        return -1;
    }
    message->command = command;
    message->semaphore = semaphore;
    message->result = &result;
    message->packet = *packet;
    if (FaUsbSend(queue, message, 0) != 0) {
        FaUsbFree(gFaUsbHeap, message);
        FaUsbDeleteSemaphore(semaphore);
        return -1;
    }
    if (FaUsbWaitSemaphore(semaphore) != 0) {
        FaUsbDeleteSemaphore(semaphore);
        return -1;
    }
    if (FaUsbDeleteSemaphore(semaphore) != 0) {
        return -1;
    }
    return result;
}
