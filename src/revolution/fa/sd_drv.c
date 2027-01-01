#include "revolution/fa_system.h"
#include "revolution/os/OSTime.h"

// The driver of the SD card. To format, it writes the partition table, the boot sector and, for FAT32, the sector with
// the free clusters. The volume writes the rest.

#define ERROR_DRIVER FA_DISK_DRIVER
#define ERROR_PARAM (-30)
#define ERROR_TYPE (-31)
#define ERROR_PROTECTED (-32)
#define ERROR_REMOVED (-33)
#define ERROR_TOO_LARGE (-34)
#define ERROR_NOT_MEMORY (-35)
#define ERROR_WRITE (-36)
#define ERROR_READ (-37)
#define ERROR_RESET (-38)
#define ERROR_STATUS (-39)
#define ERROR_INIT (-40)
#define ERROR_MOUNT (-41)
#define ERROR_CALLBACK (-42)
#define ERROR_REGISTER (-43)
#define ERROR_OTHER_DISK (-44)
#define ERROR_NOT_MOUNTED (-45)

#define DRIVER_INITIALIZED 1
#define DRIVER_MOUNTED 2
#define DRIVER_CARD_READY 4

#define MAX_TRIES 5
#define GEOMETRIES 14

typedef struct SdDriver {
    u32 flags;
    u32 sectorSize;
    FaSdCard* card;
    FaDisk* disk;
    s32 isInserted;
    s32 wasChanged; // From the last reset
    char letter;
} SdDriver;

typedef struct FatGeometry {
    u32 alignment;
    u32 heads;
    u32 trackSectors;
    u8 clusterSectors;
} FatGeometry;

typedef struct FatGeometryRange {
    u32 minSectors;
    u32 maxSectors;
    FatGeometry geometry;
} FatGeometryRange;

typedef struct FatFormat {
    u32 start;
    u32 partitionSectors;
    u8 clusterSectors;
    u32 tableSectors;
    u32 serial;
    u32 isFat16;
    u32 reservedSectors;
    u32 sectors; // Of the card
} FatFormat;

static volatile SdDriver sDriver;
static FaSdCard sCard;
static u8 sSector[FA_SECTOR_SIZE] __attribute__((aligned(32)));
static u32 sEvent __attribute__((aligned(32)));
static FaSdCallback sEjectCallback;
static FaSdCallback sInsertCallback;

static s32 OnInsert(s32 event, void* arg);
static s32 OnEject(s32 event, void* arg);
s32 FaSdRead(u32 count, u8* data, u32 block, u32 sectorSize, u32* done);
s32 FaSdWrite(u32 count, const u8* data, u32 block, u32 sectorSize, u32* done);
s32 FaSdFormat(void);
s32 FaSdGetSectors(u32* sectors, u16* sectorSize);
s32 FaSdMakeInfoSector(u8* data);

s32 FaSdDriverInit(FaDisk* disk);
s32 FaSdDriverFinalize(FaDisk* disk);
s32 FaSdDriverMount(FaDisk* disk);
s32 FaSdDriverUnmount(FaDisk* disk);
s32 FaSdDriverFormat(FaDisk* disk, const u8* param);
s32 FaSdDriverRead(FaDisk* disk, u8* data, u32 block, u32 count, u32* done);
s32 FaSdDriverWrite(FaDisk* disk, const u8* data, u32 block, u32 count, u32* done);
s32 FaSdDriverGetInfo(FaDisk* disk, FaDiskInfo* info);

static const FaDriver kDriver = {
    FaSdDriverInit, FaSdDriverFinalize, FaSdDriverMount, FaSdDriverUnmount,
    FaSdDriverFormat, FaSdDriverRead, FaSdDriverWrite, FaSdDriverGetInfo,
};

static const FatGeometryRange kGeometries[GEOMETRIES] = {
    {0x0, 0x1000, {0x10, 2, 16, 16}},
    {0x1000, 0x4000, {0x10, 2, 32, 16}},
    {0x4000, 0x8000, {0x20, 2, 32, 32}},
    {0x8000, 0x10000, {0x20, 4, 32, 32}},
    {0x10000, 0x20000, {0x20, 8, 32, 32}},
    {0x20000, 0x40000, {0x40, 8, 32, 32}},
    {0x40000, 0x80000, {0x40, 16, 32, 32}},
    {0x80000, 0xfc000, {0x80, 16, 63, 32}},
    {0xfc000, 0x1f8000, {0x80, 32, 63, 32}},
    {0x1f8000, 0x200000, {0x80, 64, 63, 32}},
    {0x200000, 0x3f0000, {0x80, 64, 63, 64}},
    {0x3f0000, 0x400000, {0x80, 128, 63, 64}},
    {0x400000, 0x7e0000, {0x2000, 128, 63, 64}},
    {0x7e0000, 0x4000000, {0x2000, 255, 63, 64}},
};

static inline s32 GetGeometry(u32 sectors, FatGeometry* geometry) {
    s32 i;
    for (i = 0; i < GEOMETRIES; i++) {
        if (kGeometries[i].minSectors < sectors && kGeometries[i].maxSectors >= sectors) {
            geometry->alignment = kGeometries[i].geometry.alignment;
            geometry->heads = kGeometries[i].geometry.heads;
            geometry->trackSectors = kGeometries[i].geometry.trackSectors;
            geometry->clusterSectors = kGeometries[i].geometry.clusterSectors;
            break;
        }
    }
    return i == GEOMETRIES ? ERROR_PARAM : 0;
}

static inline u32 CountClusters(u32 sectors, u32 clusterSectors) {
    return sectors / clusterSectors + 1;
}

static inline u32 CountFormatClusters(FatFormat* param, u32 start, s32 tableSectors) {
    return (param->sectors - start - (2 * tableSectors + 33)) / param->clusterSectors + 1;
}

static inline void UpdateLetter(void) {
    char letter;
    if (sDriver.letter == 0 && FaDiskGetLetters(sDriver.disk, &letter, 1) == 1) {
        sDriver.letter = letter;
    }
}

static s32 OnInsert(s32 event, void* arg) {
    if ((event & FA_SD_EVENT_INSERT) != FA_SD_EVENT_INSERT) {
        return 0;
    }
    if (sDriver.card) {
        sEvent = FA_SD_EVENT_REMOVE;
        if (FaSdCardSetCallback(sDriver.card, OnEject, &sEvent) != 0) {
            OSReport("ERR:Failed to regist intr handler. pfd_st_inter_callback()\n");
        }
    }
    if (sDriver.disk) {
        UpdateLetter();
        FaDiskOnInsert(sDriver.disk);
        if (sDriver.letter != 0 && sInsertCallback) {
            sInsertCallback(sDriver.letter);
        }
    }
    sDriver.isInserted = TRUE;
    sDriver.wasChanged = TRUE;
    return 0;
}

static s32 OnEject(s32 event, void* arg) {
    if ((event & FA_SD_EVENT_REMOVE) != FA_SD_EVENT_REMOVE) {
        return 0;
    }
    sDriver.isInserted = FALSE;
    if (sDriver.card) {
        sEvent = FA_SD_EVENT_INSERT;
        if (FaSdCardSetCallback(sDriver.card, OnInsert, &sEvent) != 0) {
            OSReport("ERR:Failed to regist intr handler. pfd_st_removal_callback()\n");
        }
    }
    if (sDriver.disk) {
        UpdateLetter();
        FaDiskOnEject(sDriver.disk);
        if (sDriver.letter != 0 && sEjectCallback) {
            sEjectCallback(sDriver.letter);
        }
    }
    return 0;
}

s32 FaSdDriverInit(FaDisk* disk) {
    FaSdCard* card;
    u32 status;
    s32 result;
    if (disk == NULL) {
        return ERROR_PARAM;
    }
    if (sDriver.flags & DRIVER_INITIALIZED) {
        OSReport("INFO SD Card driver is already initialize. pfd_sddrv_init()\n");
        if (disk != sDriver.disk) {
            return ERROR_OTHER_DISK;
        }
        return 0;
    }
    if (!(sDriver.flags & DRIVER_CARD_READY)) {
        sDriver.sectorSize = FA_SECTOR_SIZE;
        FaFill(&sCard, 0, sizeof(FaSdCard));
        if (FaSdCardInit() != 0) {
            OSReport("ERR:Failed to init SD Card Driver in pfd_sddrv_init()\n");
            return ERROR_INIT;
        }
        sDriver.flags |= DRIVER_CARD_READY;
    }
    FaFill(&sCard, 0, sizeof(FaSdCard));
    card = &sCard;
    result = FaSdCardMount(0, &card);
    if (result != 0) {
        OSReport("ERR SD card can not mount [ret = 0x%x]. pfd_sddrv_init()\n", result);
        return ERROR_MOUNT;
    }
    result = FaSdCardGetStatus(card, &status);
    if (result != 0) {
        OSReport("ERR Failed to get sd card status. [ret = 0x%x]\n", result);
        return ERROR_DRIVER;
    }
    if (status & FA_SD_STATUS_INSERTED) {
        sDriver.isInserted = TRUE;
    }
    sDriver.card = card;
    if (sDriver.isInserted) {
        sEvent = FA_SD_EVENT_REMOVE;
        result = FaSdCardSetCallback(card, OnEject, &sEvent);
        if (result != 0) {
            OSReport("ERR:Failed to regist intr handler1 [ret = 0x%x] pfd_sddrv_init()\n", result);
            FaSdCardUnmount(card);
            sDriver.card = NULL;
            return ERROR_CALLBACK;
        }
    } else {
        sEvent = FA_SD_EVENT_INSERT;
        result = FaSdCardSetCallback(card, OnInsert, &sEvent);
        if (result != 0) {
            OSReport("ERR:Failed to regist intr handler1 [ret = 0x%x] pfd_sddrv_init()\n", result);
            FaSdCardUnmount(card);
            sDriver.card = NULL;
            return ERROR_CALLBACK;
        }
    }
    sDriver.disk = disk;
    sDriver.flags |= DRIVER_INITIALIZED;
    return 0;
}

s32 FaSdDriverMount(FaDisk* disk) {
    u16 address;
    u32 conditions;
    u8 cardId[16];
    u32 tries;
    s32 result;
    if (disk == NULL) {
        return ERROR_PARAM;
    }
    if (!sDriver.isInserted) {
        return ERROR_REMOVED;
    }
    if (sDriver.flags & DRIVER_MOUNTED) {
        OSReport("INFO sdcard alrady mounted. pfd_sddrv_mount()\n");
        return 0;
    }
    for (tries = 0; tries < MAX_TRIES; tries++) {
        if (!sDriver.isInserted) {
            return ERROR_REMOVED;
        }
        result = FaSdCardReset(sDriver.card);
        if (result == 0) {
            sDriver.wasChanged = FALSE;
            break;
        }
        OSReport("ERROR Failed to SD Card Reset [ret = 0x%x]. pfd_sddrv_mount()\n", result);
    }
    if (tries == MAX_TRIES) {
        return ERROR_RESET;
    }
    if (sDriver.wasChanged) {
        return ERROR_REMOVED;
    }
    conditions = 0;
    if (FaSdCardReadRegister(sDriver.card, FA_SD_GET_OCR, &conditions, sizeof(conditions)) != 0) {
        OSReport("ERR Failed to read OCR reg. pfd_sddrv_mount()\n");
        return ERROR_REGISTER;
    }
    FaFill(cardId, 0, sizeof(cardId));
    if (FaSdCardReadRegister(sDriver.card, FA_SD_GET_CID, (u32*)cardId, sizeof(cardId)) != 0) {
        OSReport("ERR Failed to read CID reg. pfd_sddrv_mount()\n");
        return ERROR_REGISTER;
    }
    address = 0;
    if (FaSdCardReadRegister(sDriver.card, FA_SD_GET_ADDRESS, (u32*)&address, sizeof(address)) != 0) {
        OSReport("ERR Failed to read RCA reg. pfd_sddrv_mount()\n");
        return ERROR_REGISTER;
    }
    result = FaSdCardGetSize(sDriver.card, NULL, NULL, NULL);
    if (result != 0) {
        OSReport("ERR Failed to get SD CardSize. [ret = %d].\r\n"
                 "                              pfd_sddrv_mount()\n",
                 result);
        return ERROR_DRIVER;
    }
    sDriver.flags |= DRIVER_MOUNTED;
    return 0;
}

s32 FaSdDriverFormat(FaDisk* disk, const u8* param) {
    s32 result;
    if (disk == NULL) {
        return ERROR_PARAM;
    }
    if (!sDriver.isInserted) {
        return ERROR_REMOVED;
    }
    if (param != NULL && FaStrCompare((const s8*)param, (const s8*)"FULL_FORMAT") == 0) {
        result = FaSdFormat();
        if (result != 0) {
            OSReport("ERR Failed to full format. pfd_sddrv_full_format()\n");
            return result;
        }
    }
    return 0;
}

s32 FaSdDriverRead(FaDisk* disk, u8* data, u32 block, u32 count, u32* done) {
    if (disk == NULL || data == NULL || done == NULL) {
        return ERROR_PARAM;
    }
    return FaSdRead(count, data, block, sDriver.sectorSize, done);
}

s32 FaSdDriverWrite(FaDisk* disk, const u8* data, u32 block, u32 count, u32* done) {
    if (disk == NULL || data == NULL || done == NULL) {
        return ERROR_PARAM;
    }
    return FaSdWrite(count, data, block, sDriver.sectorSize, done);
}

s32 FaSdDriverUnmount(FaDisk* disk) {
    if (disk == NULL) {
        return ERROR_PARAM;
    }
    if (sDriver.flags & DRIVER_MOUNTED) {
        sDriver.flags &= ~DRIVER_MOUNTED;
    }
    return 0;
}

s32 FaSdDriverFinalize(FaDisk* disk) {
    s32 result;
    if (disk == NULL) {
        return ERROR_PARAM;
    }
    if (sDriver.flags & DRIVER_MOUNTED) {
        sDriver.flags &= ~DRIVER_MOUNTED;
    }
    if (sDriver.flags & DRIVER_INITIALIZED) {
        result = FaSdCardClearCallback(sDriver.card);
        if (result != 0) {
            OSReport("WARNING Faild to UnregisterDeviceIntrHandler sd card [ret = %d]\n", result);
        }
        result = FaSdCardUnmount(sDriver.card);
        if (result != 0) {
            OSReport("WARNING Faild to unmount sd card [ret = %d]\n", result);
        }
        sDriver.card = NULL;
    }
    sDriver.flags &= ~DRIVER_INITIALIZED;
    sDriver.isInserted = FALSE;
    sDriver.disk = NULL;
    sDriver.letter = 0;
    return 0;
}

s32 FaSdDriverGetInfo(FaDisk* disk, FaDiskInfo* info) {
    u32 status;
    s32 result;
    if (disk == NULL || info == NULL) {
        return ERROR_PARAM;
    }
    if (!(sDriver.flags & DRIVER_MOUNTED)) {
        return ERROR_NOT_MOUNTED;
    }
    if (sDriver.wasChanged) {
        return ERROR_NOT_MOUNTED;
    }
    if (!sDriver.isInserted) {
        return ERROR_REMOVED;
    }
    result = FaSdCardGetStatus(sDriver.card, &status);
    if (result != 0) {
        OSReport("ERR Failed to get sd card status. [ret = 0x%x]\n", result);
        return ERROR_STATUS;
    }
    if (!(status & FA_SD_STATUS_INSERTED)) {
        OSReport("INFO Card not inserted! in pfd_sddrv_get_disk_info()\n");
        return ERROR_REMOVED;
    }
    if (status & FA_SD_STATUS_REMOVED) {
        OSReport("INFO Card removed! in pfd_sddrv_get_disk_info()\n");
        return ERROR_REMOVED;
    }
    if (!(status & FA_SD_STATUS_MEMORY) && !(status & FA_SD_STATUS_LARGE)) {
        OSReport("INFO SD card type is not memory. in pfd_sddrv_get_disk_info()\n");
        return ERROR_NOT_MEMORY;
    }
    info->flags = 4;
    if (status & FA_SD_STATUS_PROTECTED) {
        info->flags |= 1;
    }
    result = FaSdGetSectors(&info->sectors, &info->sectorSize);
    if (result != 0) {
        OSReport("ERR Failed to read master boot sector. pfd_sddrv_get_disk_info()\n");
        return result;
    }
    info->cylinders = 0;
    info->heads = 0;
    info->trackSectors = 0;
    info->formatParam = NULL;
    return 0;
}

s32 FaSdGetDriver(FaDiskDriver* driver, u32 param) {
    driver->param = param;
    driver->funcs = (FaDriver*)&kDriver;
    return 0;
}

s32 FaSdSetCallbacks(FaSdCallback inserted, FaSdCallback ejected) {
    sInsertCallback = inserted;
    sEjectCallback = ejected;
    return 0;
}

u32 FaSdIsInserted(void) {
    char letter;
    if (sDriver.flags & DRIVER_INITIALIZED) {
        if (sDriver.letter == 0 && FaDiskGetLetters(sDriver.disk, &letter, 1) == 1) {
            sDriver.letter = letter;
        }
        if (sDriver.isInserted) {
            FaDiskOnInsert(sDriver.disk);
            return TRUE;
        }
        return FALSE;
    }
    return FALSE;
}

s32 FaSdRead(u32 count, u8* data, u32 block, u32 sectorSize, u32* done) {
    u32 current;
    u32 i;
    s32 result;
    if (!(sDriver.flags & DRIVER_MOUNTED)) {
        *done = 0;
        return ERROR_NOT_MOUNTED;
    }
    if (sDriver.wasChanged) {
        return ERROR_NOT_MOUNTED;
    }
    if (count == 0) {
        *done = 0;
        return ERROR_PARAM;
    }
    current = block;
    *done = -1;
    if (!((u32)data & 31)) {
        if (!sDriver.isInserted) {
            *done = 0;
            return ERROR_REMOVED;
        }
        if (count == 1) {
            result = FaSdCardReadOne(sDriver.card, current, data, count);
            if (result != 0) {
                OSReport("INFO Failed to read SD card1 [ret = 0x%x] pfd_sddrv_physical_read()\n", result);
                *done = 0;
                return ERROR_READ;
            }
        } else {
            result = FaSdCardRead(sDriver.card, current, data, count);
            if (result != 0) {
                OSReport("INFO Failed to read SD card2 [ret = 0x%x] pfd_sddrv_physical_read()\n", result);
                *done = 0;
                return ERROR_READ;
            }
        }
    } else {
        for (i = 0; i < count; i++) {
            if (!sDriver.isInserted) {
                if (i != 0) {
                    *done = i;
                    return 0;
                }
                *done = 0;
                return ERROR_REMOVED;
            }
            result = FaSdCardReadOne(sDriver.card, current, sSector, 1);
            if (result != 0) {
                OSReport("INFO Failed to read SD card3 [ret = 0x%x] pfd_sddrv_physical_read()\n", result);
                if (i != 0) {
                    *done = i;
                    return 0;
                }
                *done = 0;
                return ERROR_READ;
            }
            FaCopy(data, sSector, sectorSize);
            data += sectorSize;
            current++;
        }
    }
    *done = count;
    return 0;
}

s32 FaSdWrite(u32 count, const u8* data, u32 block, u32 sectorSize, u32* done) {
    u32 current;
    u32 i;
    s32 result;
    if (!(sDriver.flags & DRIVER_MOUNTED)) {
        *done = 0;
        return ERROR_NOT_MOUNTED;
    }
    if (sDriver.wasChanged) {
        return ERROR_NOT_MOUNTED;
    }
    if (count == 0) {
        *done = 0;
        return ERROR_PARAM;
    }
    current = block;
    *done = -1;
    if (!((u32)data & 31)) {
        if (!sDriver.isInserted) {
            *done = 0;
            return ERROR_REMOVED;
        }
        if (count == 1) {
            result = FaSdCardWriteOne(sDriver.card, current, (u8*)data, count);
            if (result != 0) {
                OSReport("INFO Failed to write SD card1 [ret = 0x%x] pfd_sddrv_physical_write()\n", result);
                *done = 0;
                return ERROR_WRITE;
            }
        } else {
            result = FaSdCardWrite(sDriver.card, current, (u8*)data, count);
            if (result != 0) {
                OSReport("INFO Failed to write SD card2 [ret = 0x%x] pfd_sddrv_physical_write()\n", result);
                *done = 0;
                return ERROR_WRITE;
            }
        }
    } else {
        for (i = 0; i < count; i++) {
            if (!sDriver.isInserted) {
                if (i != 0) {
                    *done = i;
                    return 0;
                }
                *done = 0;
                return ERROR_REMOVED;
            }
            FaCopy(sSector, data, sectorSize);
            result = FaSdCardWriteOne(sDriver.card, current, sSector, 1);
            if (result != 0) {
                OSReport("INFO Failed to write SD card3 [ret = 0x%x] pfd_sddrv_physical_write()\n", result);
                if (i != 0) {
                    *done = i;
                    return 0;
                }
                *done = 0;
                return ERROR_WRITE;
            }
            data += sectorSize;
            current++;
        }
    }
    *done = count;
    return 0;
}

s32 FaSdGetSectors(u32* sectors, u16* sectorSize) {
    u32 data[4];
    u32 size;
    u32 multiplier;
    u16 factor;
    u16 readLength;
    u16 blockCount;
    if (!sDriver.isInserted) {
        return ERROR_REMOVED;
    }
    FaFill(data, 0, sizeof(data));
    if (FaSdCardReadRegister(sDriver.card, FA_SD_GET_CSD, data, sizeof(data)) != 0) {
        OSReport("ERR Failed to get CSD Info. pfd_sddrv_get_total_sectors()\n");
        return ERROR_REGISTER;
    }
    if (!(data[3] & 0x00400000)) {
        multiplier = (data[1] >> 7) & 7;
        size = ((data[2] << 10) & 0xC00) | (data[1] >> 22);
        readLength = (data[2] >> 8) & 15;
        blockCount = 1 << (multiplier + 2);
        size = (size + 1) * blockCount;
        readLength = readLength < 9 ? 9 : readLength;
        readLength = readLength > 11 ? 11 : readLength;
        factor = readLength - 9;
        factor = 1 << factor;
        *sectors = size * factor;
    } else {
        // SDHC
        *sectors = (((data[1] >> 8) & 0x3FFFFF) + 1) << 10;
    }
    *sectorSize = FA_SECTOR_SIZE;
    return 0;
}

// Looks for a start of the partition that puts the data on a multiple of the alignment of the card
s32 FaSdPrepareFormat(FatFormat* param) {
    FatGeometry geometry;
    OSCalendarTime calendar;
    s32 result;
    u32 clusterSectors;
    u32 boundary;
    u32 alignment;
    u32 sectors;
    u32 tableSectors;
    s32 count;
    u32 bits;
    u32 tableBits;
    u32 systemSectors;
    u32 limit;
    u32 units;
    s32 start;
    BOOL isGrowing = FALSE;
    if (param == NULL) {
        return ERROR_PARAM;
    }
    FaFill(&geometry, 0, sizeof(geometry));
    result = GetGeometry(param->sectors, &geometry);
    if (result != 0) {
        OSReport("ERR Failed to get values with total sectors. pfd_sddrv_get_value_with_total_sectors()\n");
        return result;
    }
    clusterSectors = geometry.clusterSectors;
    sectors = param->sectors;
    param->clusterSectors = clusterSectors;
    count = sectors / clusterSectors;
    if (count < 4101U) {
        bits = 12;
    } else if (count < 65525U) {
        bits = 16;
    } else {
        return ERROR_TYPE;
    }
    if (sectors % clusterSectors) {
        count++;
    }
    tableBits = count * bits;
    tableSectors = tableBits / 4096;
    if (tableBits % 4096) {
        tableSectors++;
    }
    alignment = geometry.alignment;
newTable:
    systemSectors = 2 * tableSectors + 33;
    limit = alignment;
    units = 1;
newStart:
    start = limit - systemSectors;
    if (start <= 0) {
        limit += alignment;
        units++;
        goto newStart;
    }
    boundary = units * alignment;
again:
    if (!isGrowing && alignment != start) {
        start += alignment;
    }
    isGrowing = FALSE;
    count = CountClusters(sectors - start - systemSectors, clusterSectors);
    if (count >= 4069U && count < 4101U) {
        // Too near the limit between FAT12 and FAT16
        boundary += alignment;
        start = boundary - systemSectors;
        goto again;
    }
    tableBits = (count - 1) * bits + 2;
    count = tableBits / 4096;
    if (tableBits % 4096) {
        count++;
    }
    if (count > tableSectors) {
        start += alignment;
        isGrowing = TRUE;
        goto again;
    }
    if (count != tableSectors) {
        tableSectors = count;
        goto newTable;
    }
    param->tableSectors = tableSectors;
    param->start = start;
    param->partitionSectors = param->sectors - start;
    count = CountFormatClusters(param, start, tableSectors);
    if (count <= 4084U) {
        param->isFat16 = FALSE;
    } else {
        param->isFat16 = TRUE;
    }
    OSTicksToCalendarTime(OSGetTime(), &calendar);
    param->serial =
        (((calendar.mday & 31) | (calendar.mon & 15) << 5 | ((calendar.year - 1900) & 127) << 9) << 16) +
        ((calendar.sec & 31) | (calendar.min & 63) << 5 | (calendar.hour & 31) << 11);
    return 0;
}

#define STORE16(data, offset, value)                                                                                   \
    do {                                                                                                               \
        if ((u32)((data) + (offset)) & 1) {                                                                            \
            (data)[offset] = (value);                                                                                  \
            (data)[(offset) + 1] = (value) >> 8;                                                                       \
        } else {                                                                                                       \
            ((u16*)(data))[(offset) / 2 + (offset) % 2] = FA_SWAP16(value);                                            \
        }                                                                                                              \
    } while (0)

#define STORE32(data, offset, value)                                                                                   \
    do {                                                                                                               \
        if ((u32)((data) + (offset)) & 3) {                                                                            \
            (data)[offset] = (value);                                                                                  \
            (data)[(offset) + 1] = (value) >> 8;                                                                       \
            (data)[(offset) + 2] = (value) >> 16;                                                                      \
            (data)[(offset) + 3] = (value) >> 24;                                                                      \
        } else {                                                                                                       \
            ((u32*)(data))[(offset) / 4 + (offset) % 4] = FA_SWAP32(value);                                            \
        }                                                                                                              \
    } while (0)

#define STORE16_AT(data, offset, value)                                                                                \
    do {                                                                                                               \
        if ((u32)((data) + (offset)) & 1) {                                                                            \
            (data)[offset] = (value);                                                                                  \
            (data)[(offset) + 1] = (value) >> 8;                                                                       \
        } else {                                                                                                       \
            *(u16*)((data) + (offset)) = ((u16)((((value) & 0xFF) << 8) | (((value) >> 8) & 0xFF)));                   \
        }                                                                                                              \
    } while (0)

static inline void CopyText(u8* dst, const u8* src, u32 size) {
    u32 i;
    if (dst == NULL || src == NULL) {
        return;
    }
    for (i = 0; i < size; i++) {
        dst[i] = src[i];
    }
}

s32 FaSdMakeBootSector(FatFormat* param, u8* data) {
    FatGeometry geometry;
    s32 result;
    u16 smallSectors;
    u32 sectors;
    if (param == NULL) {
        return ERROR_PARAM;
    }
    FaFill(&geometry, 0, sizeof(geometry));
    result = GetGeometry(param->sectors, &geometry);
    if (result != 0) {
        OSReport("ERR Failed to get values with total sectors. pfd_sddrv_get_value_with_total_sectors()\n");
        return result;
    }
    sectors = param->partitionSectors;
    if (sectors != 0 && sectors < 65536U) {
        smallSectors = sectors;
        sectors = 0;
    } else if (sectors >= 65536U) {
        smallSectors = 0;
    } else {
        return ERROR_PARAM;
    }
    FaFill(data, 0, FA_SECTOR_SIZE);
    CopyText(data + 3, (const u8*)"        ", 8);
    CopyText(data + 43, (const u8*)"NO NAME    ", 11);
    if (param->isFat16 == FALSE) {
        CopyText(data + 54, (const u8*)"FAT12   ", 8);
    } else {
        CopyText(data + 54, (const u8*)"FAT16   ", 8);
    }
    data[0] = 0xEB;
    data[1] = 0;
    data[2] = 0x90;
    STORE16(data, 11, 512);
    data[13] = param->clusterSectors;
    STORE16(data, 14, 1);
    data[16] = 2;
    STORE16(data, 17, 512);
    STORE16(data, 19, smallSectors);
    data[21] = 0xF8;
    STORE16(data, 22, param->tableSectors);
    STORE16(data, 24, geometry.trackSectors);
    STORE16(data, 26, geometry.heads);
    STORE32(data, 28, param->start);
    STORE32(data, 32, sectors);
    data[36] = 0x80;
    data[38] = 0x29;
    STORE32(data, 39, param->serial);
    data[510] = 0x55;
    data[511] = 0xAA;
    return 0;
}

static inline u8 GetPartitionType(u32 sectors) {
    if (sectors != 0 && sectors < 32680U) {
        return 1;
    } else if (sectors >= 32680U && sectors < 65536U) {
        return 4;
    }
    return 6;
}

s32 FaSdMakePartitionTable(FatFormat* param, u8* data) {
    FatGeometry geometry;
    s32 result;
    u8 type;
    u8 firstHead;
    u16 firstSector;
    u16 firstCylinder;
    u8 lastHead;
    u16 lastSector;
    u16 lastCylinder;
    u32 trackSectors;
    u32 first;
    u32 cylinderSectors;
    u32 last;
    s32 sectors;
    if (param == NULL) {
        return ERROR_PARAM;
    }
    FaFill(&geometry, 0, sizeof(geometry));
    result = GetGeometry(param->sectors, &geometry);
    if (result != 0) {
        OSReport("ERR Failed to get values with total sectors. pfd_sddrv_get_value_with_total_sectors()\n");
        return result;
    }
    trackSectors = geometry.trackSectors;
    cylinderSectors = geometry.heads * trackSectors;
    first = param->start;
    last = param->sectors - 1;
    sectors = param->partitionSectors;
    firstCylinder = first / cylinderSectors;
    firstHead = (first % cylinderSectors) / trackSectors;
    firstSector = first % trackSectors + 1;
    lastCylinder = last / cylinderSectors;
    lastHead = (last % cylinderSectors) / trackSectors;
    lastSector = last % trackSectors + 1;
    if (sectors == 0) {
        return ERROR_PARAM;
    }
    type = GetPartitionType(sectors);
    FaFill(data, 0, FA_SECTOR_SIZE);
    data[446] = 0;
    data[447] = firstHead;
    STORE16_AT(data, 448, ((firstCylinder & 0xFF) << 8) + ((firstSector & 0x3F) | (firstCylinder & 0x300) >> 2));
    data[450] = type;
    data[451] = lastHead;
    STORE16_AT(data, 452, ((lastCylinder & 0xFF) << 8) + ((lastSector & 0x3F) | (lastCylinder & 0x300) >> 2));
    if ((u32)(data + 454) & 3) {
        data[454] = param->start;
        data[455] = param->start >> 8;
        data[456] = param->start >> 16;
        data[457] = param->start >> 24;
    } else {
        *(u32*)(data + 460) = FA_SWAP32(param->start);
    }
    if ((u32)(data + 458) & 3) {
        data[458] = param->partitionSectors;
        data[459] = param->partitionSectors >> 8;
        data[460] = param->partitionSectors >> 16;
        data[461] = param->partitionSectors >> 24;
    } else {
        *(u32*)(data + 464) = FA_SWAP32(param->partitionSectors);
    }
    data[510] = 0x55;
    data[511] = 0xAA;
    return 0;
}

s32 FaSdFormatFat16(u32 sectors) {
    FatFormat param;
    s32 result;
    u32 start;
    FaFill(&param, 0, sizeof(param));
    param.sectors = sectors;
    result = FaSdPrepareFormat(&param);
    if (result != 0) {
        OSReport("ERR Failed to calculate MBR and BPB values. pfd_sddrv_calc_mbr_bpb()\n");
        return result;
    }
    result = FaSdMakeBootSector(&param, sSector);
    if (result != 0) {
        OSReport("ERR Failed to store BPB values to buf. pfd_sddrv_store_bpb_buf()\n");
        return result;
    }
    start = param.start;
    if (!sDriver.isInserted) {
        return ERROR_REMOVED;
    }
    if (sDriver.wasChanged) {
        return ERROR_REMOVED;
    }
    if (FaSdCardWriteOne(sDriver.card, start, sSector, 1) != 0) {
        OSReport("ERR Failed to write BPB fields. ISD_WriteBlock()\n");
        return ERROR_WRITE;
    }
    result = FaSdMakePartitionTable(&param, sSector);
    if (result != 0) {
        OSReport("ERR Failed to store MBR values to buf. pfd_sddrv_store_mbr_buf()\n");
        return result;
    }
    if (!sDriver.isInserted) {
        return ERROR_REMOVED;
    }
    if (sDriver.wasChanged) {
        return ERROR_REMOVED;
    }
    if (FaSdCardWriteOne(sDriver.card, 0, sSector, 1) != 0) {
        OSReport("ERR Failed to write MBR fields. ISD_WriteBlock()\n");
        return ERROR_WRITE;
    }
    return 0;
}

// The partition starts at 4 MB, and the data at another multiple of it
s32 FaSdPrepareFormatFat32(FatFormat* param) {
    FatGeometry geometry;
    OSCalendarTime calendar;
    s32 result;
    u32 clusterSectors;
    u32 bothTables;
    u32 freeSectors;
    u32 tableSectors;
    u32 usedSectors;
    u32 clusters;
    u32 bits;
    u32 neededSectors;
    u32 boundary;
    u32 sectors;
    s32 reservedSectors = 0;
    if (param == NULL) {
        return ERROR_PARAM;
    }
    FaFill(&geometry, 0, sizeof(geometry));
    result = GetGeometry(param->sectors, &geometry);
    if (result != 0) {
        OSReport("ERR Failed to get values with total sectors. pfd_sddrv_get_value_with_total_sectors()\n");
        return result;
    }
    clusterSectors = geometry.clusterSectors;
    sectors = param->sectors;
    param->clusterSectors = clusterSectors;
    bits = (sectors / clusterSectors) * 32;
    tableSectors = bits / 4096;
    if (bits % 4096) {
        tableSectors++;
    }
    bothTables = 2 * tableSectors;
    freeSectors = sectors - 8192;
    for (; tableSectors != 0; tableSectors--) {
        boundary = 8192;
        for (;;) {
            reservedSectors = boundary - bothTables;
            if (reservedSectors > 0) {
                break;
            }
            boundary += 8192;
        }
        if ((u32)reservedSectors < 9) {
            reservedSectors += 8192;
        }
        usedSectors = reservedSectors + bothTables;
        for (;;) {
            clusters = (freeSectors - usedSectors) / clusterSectors + 2;
            bits = clusters * 32;
            neededSectors = bits / 4096;
            if (bits % 4096) {
                neededSectors++;
            }
            if (neededSectors <= tableSectors) {
                break;
            }
            reservedSectors += 8192;
            usedSectors += 8192;
        }
        if (neededSectors == tableSectors) {
            break;
        }
        bothTables -= 2;
    }
    if (tableSectors == 0) {
        return ERROR_TYPE;
    }
    param->tableSectors = tableSectors;
    param->reservedSectors = reservedSectors;
    param->start = 8192;
    param->partitionSectors = param->sectors - 8192;
    OSTicksToCalendarTime(OSGetTime(), &calendar);
    param->serial =
        (((calendar.mday & 31) | (calendar.mon & 15) << 5 | ((calendar.year - 1900) & 127) << 9) << 16) +
        ((calendar.sec & 31) | (calendar.min & 63) << 5 | (calendar.hour & 31) << 11);
    return 0;
}

s32 FaSdMakePartitionTableFat32(FatFormat* param, u8* data) {
    FatGeometry geometry;
    s32 result;
    u8 type;
    u8 firstHead;
    u16 firstSector;
    u16 firstCylinder;
    u8 lastHead;
    u16 lastSector;
    u16 lastCylinder;
    if (param == NULL || data == NULL) {
        return ERROR_PARAM;
    }
    FaFill(&geometry, 0, sizeof(geometry));
    result = GetGeometry(param->sectors, &geometry);
    if (result != 0) {
        OSReport("ERR Failed to get values with total sectors. pfd_sddrv_get_value_with_total_sectors()\n");
        return result;
    }
    if (param->start > 0xFB0400) {
        firstHead = 254;
        firstSector = 63;
        firstCylinder = 1023;
    } else {
        firstCylinder = param->start / (geometry.heads * geometry.trackSectors);
        firstHead = (param->start % (geometry.heads * geometry.trackSectors)) / geometry.trackSectors;
        firstSector = param->start % geometry.trackSectors + 1;
    }
    if (param->sectors > 0xFB0400) {
        lastHead = 254;
        lastSector = 63;
        lastCylinder = 1023;
        type = 12;
    } else {
        lastCylinder = (param->sectors - 1) / (geometry.heads * geometry.trackSectors);
        lastHead = ((param->sectors - 1) % (geometry.heads * geometry.trackSectors)) / geometry.trackSectors;
        lastSector = (param->sectors - 1) % geometry.trackSectors + 1;
        type = 11;
    }
    FaFill(data, 0, FA_SECTOR_SIZE);
    data[446] = 0;
    data[447] = firstHead;
    STORE16_AT(data, 448, ((firstCylinder & 0xFF) << 8) + ((firstSector & 0x3F) | (firstCylinder & 0x300) >> 2));
    data[450] = type;
    data[451] = lastHead;
    STORE16_AT(data, 452, ((lastCylinder & 0xFF) << 8) + ((lastSector & 0x3F) | (lastCylinder & 0x300) >> 2));
    if ((u32)(data + 454) & 3) {
        data[454] = param->start;
        data[455] = param->start >> 8;
        data[456] = param->start >> 16;
        data[457] = param->start >> 24;
    } else {
        *(u32*)(data + 460) = FA_SWAP32(param->start);
    }
    if ((u32)(data + 458) & 3) {
        data[458] = param->partitionSectors;
        data[459] = param->partitionSectors >> 8;
        data[460] = param->partitionSectors >> 16;
        data[461] = param->partitionSectors >> 24;
    } else {
        *(u32*)(data + 464) = FA_SWAP32(param->partitionSectors);
    }
    data[510] = 0x55;
    data[511] = 0xAA;
    return 0;
}

s32 FaSdMakeInfoSector(u8* data) {
    FaFill(data, 0, FA_SECTOR_SIZE);
    STORE32(data, 0, 0x41615252);
    STORE32(data, 484, 0x61417272);
    STORE32(data, 488, 0xFFFFFFFF);
    STORE32(data, 492, 0xFFFFFFFF);
    STORE32(data, 508, 0xAA550000);
    return 0;
}

s32 FaSdMakeBootSectorFat32(FatFormat* param, u8* data) {
    FatGeometry geometry;
    s32 result;
    if (param == NULL || data == NULL) {
        return ERROR_PARAM;
    }
    FaFill(&geometry, 0, sizeof(geometry));
    result = GetGeometry(param->sectors, &geometry);
    if (result != 0) {
        OSReport("ERR Failed to get values with total sectors. pfd_sddrv_get_value_with_total_sectors()\n");
        return result;
    }
    FaFill(data, 0, FA_SECTOR_SIZE);
    CopyText(data + 3, (const u8*)"        ", 8);
    CopyText(data + 71, (const u8*)"NO NAME    ", 11);
    CopyText(data + 82, (const u8*)"FAT32   ", 8);
    data[0] = 0xEB;
    data[1] = 0;
    data[2] = 0x90;
    STORE16(data, 11, 512);
    data[13] = param->clusterSectors;
    STORE16(data, 14, param->reservedSectors);
    data[16] = 2;
    STORE16(data, 17, 0);
    STORE16(data, 19, 0);
    data[21] = 0xF8;
    STORE16(data, 22, 0);
    STORE16(data, 24, geometry.trackSectors);
    STORE16(data, 26, geometry.heads);
    STORE32(data, 28, param->start);
    STORE32(data, 32, param->partitionSectors);
    STORE32(data, 36, param->tableSectors);
    STORE16(data, 40, 0);
    STORE16(data, 42, 0);
    STORE32(data, 44, 2);
    STORE16(data, 48, 1);
    STORE16(data, 50, 6);
    data[64] = 0x80;
    data[66] = 0x29;
    STORE32(data, 67, param->serial);
    data[510] = 0x55;
    data[511] = 0xAA;
    return 0;
}

static inline s32 MakeReservedSector(u8* data) {
    FaFill(data, 0, FA_SECTOR_SIZE);
    STORE16(data, 510, 0xAA55);
    return 0;
}

// Each sector has a copy, 6 sectors after
s32 FaSdFormatFat32(u32 sectors) {
    FatFormat param;
    s32 result;
    u32 start;
    FaFill(&param, 0, sizeof(param));
    param.sectors = sectors;
    result = FaSdPrepareFormatFat32(&param);
    if (result != 0) {
        OSReport("ERR Failed to calculate MBR and BPB values. pfd_sddrv_calc_fat32_mbr_bpb()\n");
        return result;
    }
    result = FaSdMakeBootSectorFat32(&param, sSector);
    if (result != 0) {
        OSReport("ERR Failed to store BPB values to buf. pfd_sddrv_store_fat32_bpb_buf()\n");
        return result;
    }
    if (!sDriver.isInserted) {
        return ERROR_REMOVED;
    }
    if (sDriver.wasChanged) {
        return ERROR_REMOVED;
    }
    start = param.start;
    if (FaSdCardWriteOne(sDriver.card, start, sSector, 1) != 0) {
        OSReport("ERR Failed to write BPB fields. ISD_WriteBlock()\n");
        return ERROR_WRITE;
    }
    if (FaSdCardWriteOne(sDriver.card, param.start + 6, sSector, 1) != 0) {
        OSReport("ERR Failed to write BPB fields. ISD_WriteBlock()\n");
        return ERROR_WRITE;
    }
    result = FaSdMakeInfoSector(sSector);
    if (result != 0) {
        OSReport("ERR Failed to store FSInfo values to buf. pfd_sddrv_store_fat32_fsi_buf()\n");
        return result;
    }
    if (!sDriver.isInserted) {
        return ERROR_REMOVED;
    }
    if (sDriver.wasChanged) {
        return ERROR_REMOVED;
    }
    if (FaSdCardWriteOne(sDriver.card, param.start + 1, sSector, 1) != 0) {
        OSReport("ERR Failed to write BPB fields. ISD_WriteBlock()\n");
        return ERROR_WRITE;
    }
    if (FaSdCardWriteOne(sDriver.card, param.start + 7, sSector, 1) != 0) {
        OSReport("ERR Failed to write BPB fields. ISD_WriteBlock()\n");
        return ERROR_WRITE;
    }
    result = MakeReservedSector(sSector);
    if (result != 0) {
        OSReport("ERR Failed to store reserved for boot sector values to buf. ");
        OSReport("pfd_sddrv_store_fat32_reserved_buf()\n");
        return result;
    }
    if (!sDriver.isInserted) {
        return ERROR_REMOVED;
    }
    if (sDriver.wasChanged) {
        return ERROR_REMOVED;
    }
    if (FaSdCardWriteOne(sDriver.card, param.start + 2, sSector, 1) != 0) {
        OSReport("ERR Failed to write BPB fields. ISD_WriteBlock()\n");
        return ERROR_WRITE;
    }
    if (FaSdCardWriteOne(sDriver.card, param.start + 8, sSector, 1) != 0) {
        OSReport("ERR Failed to write BPB fields. ISD_WriteBlock()\n");
        return ERROR_WRITE;
    }
    result = FaSdMakePartitionTableFat32(&param, sSector);
    if (result != 0) {
        OSReport("ERR Failed to store MBR values to buf. pfd_sddrv_store_mbr_buf()\n");
        return result;
    }
    if (!sDriver.isInserted) {
        return ERROR_REMOVED;
    }
    if (sDriver.wasChanged) {
        return ERROR_REMOVED;
    }
    if (FaSdCardWriteOne(sDriver.card, 0, sSector, 1) != 0) {
        OSReport("ERR Failed to write MBR fields. ISD_WriteBlock()\n");
        return ERROR_WRITE;
    }
    return 0;
}

s32 FaSdFormat(void) {
    FaDiskInfo info;
    u32 status;
    s32 result;
    u32 tries;
    for (tries = 0; tries < MAX_TRIES; tries++) {
        if (!sDriver.isInserted) {
            return ERROR_REMOVED;
        }
        result = FaSdCardReset(sDriver.card);
        if (result == 0) {
            sDriver.wasChanged = FALSE;
            break;
        }
        OSReport("ERROR Failed to SD Card Reset [ret = 0x%x]. pfd_sddrv_full_format()\n", result);
    }
    if (tries == MAX_TRIES) {
        return ERROR_RESET;
    }
    if (sDriver.wasChanged) {
        return ERROR_REMOVED;
    }
    result = FaSdCardGetStatus(sDriver.card, &status);
    if (result != 0) {
        OSReport("ERR Failed to get sd card status. [ret = 0x%x]\n", result);
        return ERROR_STATUS;
    }
    if (status & FA_SD_STATUS_PROTECTED) {
        return ERROR_PROTECTED;
    }
    if (sDriver.wasChanged) {
        return ERROR_REMOVED;
    }
    result = FaSdGetSectors(&info.sectors, &info.sectorSize);
    if (result != 0) {
        OSReport("ERR Failed to get total sectors. pfd_sddrv_get_total_sectors()\n");
        return result;
    }
    if ((status & FA_SD_STATUS_MEMORY) && !(status & FA_SD_STATUS_LARGE)) {
        if (info.sectors > 0x400000) {
            return ERROR_TOO_LARGE;
        }
        result = FaSdFormatFat16(info.sectors);
    } else if ((status & FA_SD_STATUS_MEMORY) && (status & FA_SD_STATUS_LARGE)) {
        if (info.sectors > 0x4000000) {
            return ERROR_TOO_LARGE;
        }
        result = FaSdFormatFat32(info.sectors);
    } else {
        return ERROR_TYPE;
    }
    if (result != 0) {
        OSReport("ERR Failed to build up and write MBR and BPB fields.\n");
        return result;
    }
    return 0;
}
