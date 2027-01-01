#include "revolution/fa_system.h"
#include "revolution/nand.h"

// A file of the NAND as a disk. The library makes the file and its file system when it does not exist.

#define MAX_FILES 23

#define FILE_MOUNTED 2
#define FILE_FORMATTING 4

#define NAND_ERROR_PARAM (-20)
#define NAND_ERROR_SYSTEM (-21)
#define NAND_ERROR_NO_FILE (-22)

typedef struct NandFile {
    FaDisk* disk;
    s8 path[80];
    u32 size;
    NANDFileInfo file;
    u32 flags;
    u32 _F0;
    s32 error;
} NandFile;

static s8 sDirectory[NAND_MAX_PATH]; // The current one when the library started
static NandFile sFiles[MAX_FILES];
static FaSemaphoreParam sSemaphoreParam;
static OSSemaphore sSemaphoreData;
static OSSemaphore* sSemaphore;
static s32 sIsNandReady;
static s32 sIsInitialized;

s32 FaNandRead(u32 count, u8* data, u32 block, u32 sectorSize, u32* done, const FaDisk* disk);
s32 FaNandWrite(u32 count, const u8* data, u32 block, u32 sectorSize, u32* done, const FaDisk* disk);

static s32 OpenFile(FaDisk* disk, NandFile* device, s32 mustFormat);
static s32 MakeFileSystem(NandFile* device);
static s32 MakeFile(NandFile* device);
static s32 GetType(u8* sector, u32* dataSectors);
static s32 MakeInfoSector(u8* sector) __attribute__((never_inline));
static s32 MakeBootSector(NandFile* device, u8* sector, s32* type, u32 dataSectors);
static s32 Init(FaDisk* disk);
static s32 Finalize(FaDisk* disk);
static s32 Mount(FaDisk* disk);
static s32 Unmount(FaDisk* disk);
static s32 Format(FaDisk* disk, const u8* param);
static s32 Read(FaDisk* disk, u8* data, u32 block, u32 count, u32* done);
static s32 Write(FaDisk* disk, const u8* data, u32 block, u32 count, u32* done);
static s32 GetInfo(FaDisk* disk, FaDiskInfo* info);

static const FaDriver kDriver = {Init, Finalize, Mount, Unmount, Format, Read, Write, GetInfo};

static inline s32 FindFile(FaDisk* disk, NandFile** device) {
    u16 i;
    for (i = 0; i < MAX_FILES; i++) {
        if (sFiles[i].disk == disk) {
            *device = &sFiles[i];
            break;
        }
    }
    return i == MAX_FILES ? NAND_ERROR_NO_FILE : 0;
}

static inline NandFile* FindUnmounted(FaDisk* disk) {
    u16 i;
    for (i = 0; i < MAX_FILES; i++) {
        if (sFiles[i].disk == disk && !(sFiles[i].flags & FILE_MOUNTED)) {
            return &sFiles[i];
        }
    }
    for (i = 0; i < MAX_FILES; i++) {
        if (sFiles[i].disk == NULL && sFiles[i].path[0] != 0) {
            return &sFiles[i];
        }
    }
    return NULL;
}

static inline void Store16(u8* data, u32 offset, u16 value) {
    if ((u32)(data + offset) & 1) {
        data[offset] = value;
        data[offset + 1] = value >> 8;
    } else {
        *(u16*)(data + ((offset + 1) & ~1)) = FA_SWAP16(value);
    }
}

static inline void Store32(u8* data, u32 offset, u32 alignedOffset, u32 value) {
    if ((u32)(data + offset) & 3) {
        data[offset] = value;
        data[offset + 1] = value >> 8;
        data[offset + 2] = value >> 16;
        data[offset + 3] = value >> 24;
    } else {
        *(u32*)(data + alignedOffset) = FA_SWAP32(value);
    }
}

static inline s32 TrySetError(FaDisk* disk, s32 error) {
    u16 i;
    for (i = 0; i < MAX_FILES; i++) {
        if (sFiles[i].disk == disk) {
            sFiles[i].error = error;
            break;
        }
    }
    return i == MAX_FILES ? NAND_ERROR_NO_FILE : 0;
}

static inline void SetError(const FaDisk* disk, s32 error) {
    u16 i;
    for (i = 0; i < MAX_FILES; i++) {
        if (sFiles[i].disk == disk) {
            sFiles[i].error = error;
            break;
        }
    }
}

static s32 OpenFile(FaDisk* disk, NandFile* device, s32 mustFormat) {
    s32 result;
    result = NANDChangeDir((char*)sDirectory);
    if (result != 0) {
        return result;
    }
    if (device->flags & FILE_FORMATTING) {
        result = 0;
    } else {
        result = NANDOpen((char*)device->path, &device->file, NAND_ACCESS_RW);
    }
    if (mustFormat != 0) {
        result = NAND_RESULT_NOEXISTS;
    }
    switch (result) {
    case NAND_RESULT_NOEXISTS:
        result = MakeFileSystem(device);
        if (result == 0) {
            device->disk = disk;
        }
        return result;
    case 0:
        device->disk = disk;
        return 0;
    default:
        return result;
    }
}

static s32 MakeFileSystem(NandFile* device) {
    u8 zeros[FA_SECTOR_SIZE] __attribute__((aligned(32)));
    u8 bootSector[FA_SECTOR_SIZE] __attribute__((aligned(32)));
    u8 infoSector[FA_SECTOR_SIZE] __attribute__((aligned(32)));
    s32 type;
    u32 dataSectors;
    s32 result;
    u32 remainingSize;
    result = MakeFile(device);
    if (result != 0) {
        return result;
    }
    FaFill(bootSector, 0, sizeof(bootSector));
    dataSectors = 0;
    MakeBootSector(device, bootSector, &type, 0);
    if (type != GetType(bootSector, &dataSectors)) {
        MakeBootSector(device, bootSector, &type, dataSectors);
    }
    result = NANDWrite(&device->file, bootSector, sizeof(bootSector));
    if (result < 0) {
        NANDClose(&device->file);
        NANDDelete((char*)device->path);
        return result;
    }
    remainingSize = device->size - sizeof(bootSector);
    if (type == FAT32) {
        MakeInfoSector(infoSector);
        result = NANDWrite(&device->file, infoSector, sizeof(infoSector));
        if (result < 0) {
            NANDClose(&device->file);
            NANDDelete((char*)device->path);
            return result;
        }
        remainingSize -= sizeof(infoSector);
    }
    FaFill(zeros, 0, sizeof(zeros));
    while (remainingSize >= sizeof(zeros)) {
        result = NANDWrite(&device->file, zeros, sizeof(zeros));
        if (result < 0) {
            NANDClose(&device->file);
            NANDDelete((char*)device->path);
            return result;
        }
        remainingSize -= sizeof(zeros);
    }
    if (remainingSize != 0) {
        result = NANDWrite(&device->file, zeros, remainingSize);
        if (result < 0) {
            NANDClose(&device->file);
            NANDDelete((char*)device->path);
            return result;
        }
    }
    return 0;
}

// Makes the file and the directories of its path
static s32 MakeFile(NandFile* device) {
    s8 name[16];
    u16 length = 0;
    s8* path;
    u16 count = 0;
    s8* dst;
    s32 result;
    if (device->flags & FILE_FORMATTING) {
        return 0;
    }
    path = device->path;
    FaFill(name, 0, sizeof(name));
    dst = name;
    for (;;) {
        switch (*path) {
        case '/':
            if (length == 0) {
                if (count == 0) {
                    result = NANDChangeDir("/");
                    if (result != 0) {
                        return result;
                    }
                }
                path++;
                break;
            }
            if (path[1] == 0) {
                if (length > 12) {
                    return NAND_ERROR_PARAM;
                }
                result = NANDCreate((char*)name, NAND_PERM_OWNER_READ | NAND_PERM_OWNER_WRITE, 0);
                if (result == 0 || result == NAND_RESULT_EXISTS) {
                    NANDOpen((char*)name, &device->file, NAND_ACCESS_RW);
                    result = NANDChangeDir((char*)sDirectory);
                }
                return result;
            }
            if (length > 11) {
                return NAND_ERROR_PARAM;
            }
            if (FaStrCompare(name, (const s8*)"..") != 0) {
                result = NANDCreateDir((char*)name, NAND_PERM_OWNER_READ | NAND_PERM_OWNER_WRITE, 0);
            } else {
                result = 0;
            }
            if (result == 0 || result == NAND_RESULT_EXISTS || result == NAND_RESULT_ACCESS) {
                result = NANDChangeDir((char*)name);
                if (result == 0) {
                    goto next;
                }
                return result;
            } else {
                return result;
            }
        next:
            path++;
            FaFill(name, 0, sizeof(name));
            dst = name;
            length = 0;
            break;
        case 0:
            if (length > 12) {
                return NAND_ERROR_PARAM;
            }
            result = NANDCreate((char*)name, NAND_PERM_OWNER_READ | NAND_PERM_OWNER_WRITE, 0);
            if (result == 0 || result == NAND_RESULT_EXISTS) {
                NANDOpen((char*)name, &device->file, NAND_ACCESS_RW);
                result = NANDChangeDir((char*)sDirectory);
            }
            return result;
        }
        count++;
        *dst++ = *path++;
        length++;
    }
}

static s32 GetType(u8* sector, u32* dataSectors) {
    u8 sectorShift = 0;
    u8 clusterShift;
    u16 value = FA_SECTOR_SIZE;
    u16 rootSectors;
    s32 rootSize;
    u16 smallTableSectors;
    u32 tableSectors;
    u32 firstDataSector;
    u32 sectors;
    u32 count;
    u32 clusters;
    FatType type;
    while ((value >>= 1) != 0) {
        sectorShift++;
    }
    clusterShift = 0;
    value = 1;
    while ((value >>= 1) != 0) {
        clusterShift++;
    }
    if ((u32)(sector + 17) & 1) {
        rootSize = (u16)(sector[17] | (sector[18] << 8));
    } else {
        rootSize = FA_SWAP16(*(u16*)(sector + 18)) << 5;
    }
    rootSectors = (rootSize + FA_SECTOR_SIZE - 1) >> sectorShift;
    smallTableSectors = FA_LOAD16(sector, 22);
    tableSectors = smallTableSectors;
    if (smallTableSectors == 0) {
        tableSectors = FA_LOAD32(sector + 36);
    }
    firstDataSector = rootSectors + tableSectors * 2 + 1;
    sectors = FA_LOAD16(sector, 19);
    if (sectors == 0) {
        sectors = FA_LOAD32(sector + 32);
    }
    count = sectors - firstDataSector;
    clusters = count >> clusterShift;
    *dataSectors = count;
    if (clusters < 4085) {
        type = FAT12;
    } else if (clusters < 65525) {
        type = FAT16;
    } else {
        type = FAT32;
    }
    return type;
}

static s32 MakeInfoSector(u8* sector) {
    FaFill(sector, 0, FA_SECTOR_SIZE);
    Store32(sector, 0, 0, 0x41615252);
    Store32(sector, 484, 484, 0x61417272);
    Store32(sector, 488, 488, 0xFFFFFFFF);
    Store32(sector, 492, 492, 0xFFFFFFFF);
    Store32(sector, 508, 508, 0xAA550000);
    return 0;
}

static s32 MakeBootSector(NandFile* device, u8* sector, s32* type, u32 dataSectors) {
    u32 clusters;
    u32 tableSectors;
    s32 newType;
    if (dataSectors != 0) {
        clusters = dataSectors;
    } else {
        clusters = device->size >> 9;
    }
    if (clusters < 4085) {
        newType = FAT12;
        tableSectors = ((clusters * 3 / 2) + 511) >> 9;
    } else if (clusters < 65525) {
        newType = FAT16;
        tableSectors = (clusters * 2 + 511) >> 9;
    } else {
        newType = FAT32;
        tableSectors = (clusters * 4 + 511) >> 9;
    }
    FaFill(sector, 0, FA_SECTOR_SIZE);
    sector[0] = 0xEB;
    sector[2] = 0x90;
    sector[510] = 0x55;
    sector[511] = 0xAA;
    Store16(sector, 24, 63);
    Store16(sector, 26, 255);
    Store16(sector, 11, FA_SECTOR_SIZE);
    sector[13] = 1;
    Store16(sector, 14, 1);
    sector[16] = 2;
    Store16(sector, 17, 128);
    sector[21] = 0xF0;
    if (clusters < 65536) {
        Store16(sector, 19, clusters);
        Store32(sector, 32, 32, 0);
    } else {
        Store16(sector, 19, 0);
        Store32(sector, 32, 32, clusters);
    }
    if (newType == FAT32) {
        Store16(sector, 17, 0);
        Store32(sector, 36, 36, tableSectors);
        Store16(sector, 40, 0);
        Store16(sector, 42, 0);
        Store32(sector, 44, 44, 2);
        Store16(sector, 48, 1);
        sector[65] = 0;
        sector[66] = 0x29;
        Store32(sector, 67, 76, 0x1234);
    } else {
        Store16(sector, 17, 128);
        Store16(sector, 22, tableSectors);
        sector[37] = 0;
        sector[38] = 0x29;
        Store32(sector, 39, 48, 0x1234);
    }
    *type = newType;
    return 0;
}

static s32 Init(FaDisk* disk) {
    if (disk == NULL) {
        return NAND_ERROR_PARAM;
    }
    if (!sIsNandReady) {
        if (NANDInit() != 0) {
            return NAND_ERROR_SYSTEM;
        }
        if (NANDGetCurrentDir((char*)sDirectory) != 0) {
            return NAND_ERROR_SYSTEM;
        }
        sIsNandReady++;
    }
    FaDiskOnInsert(disk);
    return 0;
}

static s32 Mount(FaDisk* disk) {
    NandFile* device;
    s32 result;
    FaWaitSemaphore(sSemaphore);
    if (disk == NULL) {
        FaSignalSemaphore(sSemaphore);
        return NAND_ERROR_PARAM;
    }
    if (FindFile(disk, &device) == 0 && (device->flags & FILE_MOUNTED)) {
        FaSignalSemaphore(sSemaphore);
        return NAND_ERROR_SYSTEM;
    }
    device = FindUnmounted(disk);
    if (device == NULL) {
        FaSignalSemaphore(sSemaphore);
        return NAND_ERROR_NO_FILE;
    }
    if (device->disk != NULL) {
        result = 0;
    } else {
        result = OpenFile(disk, device, FALSE);
    }
    if (result == 0) {
        device->flags |= FILE_MOUNTED;
    }
    FaSignalSemaphore(sSemaphore);
    return result;
}

static s32 Format(FaDisk* disk, const u8* param) {
    NandFile* device = NULL;
    s32 result;
    FaWaitSemaphore(sSemaphore);
    if (disk == NULL) {
        FaSignalSemaphore(sSemaphore);
        return NAND_ERROR_PARAM;
    }
    if (FindFile(disk, &device) != 0) {
        FaSignalSemaphore(sSemaphore);
        return NAND_ERROR_PARAM;
    }
    device->flags |= FILE_FORMATTING;
    result = OpenFile(disk, device, TRUE);
    device->flags &= ~FILE_FORMATTING;
    FaSignalSemaphore(sSemaphore);
    return result;
}

static s32 Read(FaDisk* disk, u8* data, u32 block, u32 count, u32* done) {
    s32 result;
    FaWaitSemaphore(sSemaphore);
    *done = 0;
    if (disk == NULL) {
        FaSignalSemaphore(sSemaphore);
        return NAND_ERROR_PARAM;
    }
    if (data == NULL) {
        FaSignalSemaphore(sSemaphore);
        return NAND_ERROR_PARAM;
    }
    result = FaNandRead(count, data, block, FA_SECTOR_SIZE, done, disk);
    if (result != 0) {
        FaSignalSemaphore(sSemaphore);
        return result;
    }
    FaSignalSemaphore(sSemaphore);
    return 0;
}

static s32 Write(FaDisk* disk, const u8* data, u32 block, u32 count, u32* done) {
    s32 result;
    FaWaitSemaphore(sSemaphore);
    *done = 0;
    if (disk == NULL) {
        FaSignalSemaphore(sSemaphore);
        return NAND_ERROR_PARAM;
    }
    if (data == NULL) {
        FaSignalSemaphore(sSemaphore);
        return NAND_ERROR_PARAM;
    }
    result = FaNandWrite(count, data, block, FA_SECTOR_SIZE, done, disk);
    if (result != 0) {
        FaSignalSemaphore(sSemaphore);
        return result;
    }
    FaSignalSemaphore(sSemaphore);
    return 0;
}

// Closes the file and opens it again, at the same position
static s32 Unmount(FaDisk* disk) {
    NandFile* device = NULL;
    s32 result;
    s32 error;
    u32 position;
    FaWaitSemaphore(sSemaphore);
    if (disk == NULL) {
        FaSignalSemaphore(sSemaphore);
        return NAND_ERROR_PARAM;
    }
    result = TrySetError(disk, 0);
    if (result == 0) {
        if (FindFile(disk, &device) != 0) {
            FaSignalSemaphore(sSemaphore);
            return NAND_ERROR_PARAM;
        }
        device->flags &= ~FILE_MOUNTED;
        error = NANDTell(&device->file, &position);
        if (error != 0) {
            result = error;
        } else {
            error = NANDClose(&device->file);
            if (error < 0) {
                result = error;
            } else {
                error = NANDOpen((char*)device->path, &device->file, NAND_ACCESS_RW);
                if (error < 0) {
                    result = error;
                } else {
                    error = NANDSeek(&device->file, position, 0);
                    result = error < 0 ? error : 0;
                }
            }
        }
        if (result < 0) {
            TrySetError(disk, result);
            FaSignalSemaphore(sSemaphore);
            return result;
        }
    }
    FaSignalSemaphore(sSemaphore);
    return result;
}

static s32 Finalize(FaDisk* disk) {
    NandFile* device;
    s32 result = 0;
    u16 i;
    FaWaitSemaphore(sSemaphore);
    if (disk == NULL) {
        FaSignalSemaphore(sSemaphore);
        return NAND_ERROR_PARAM;
    }
    for (i = 0; i < MAX_FILES; i++) {
        device = &sFiles[i];
        if (device->disk == disk) {
            result = NANDClose(&device->file);
            FaFill(device, 0, sizeof(NandFile));
            break;
        }
    }
    FaSignalSemaphore(sSemaphore);
    if (result != 0) {
        return NAND_ERROR_PARAM;
    }
    return i == MAX_FILES ? NAND_ERROR_NO_FILE : 0;
}

static s32 GetInfo(FaDisk* disk, FaDiskInfo* info) {
    NandFile* device = NULL;
    FaWaitSemaphore(sSemaphore);
    if (disk == NULL || info == NULL) {
        FaSignalSemaphore(sSemaphore);
        return NAND_ERROR_PARAM;
    }
    if (FindFile(disk, &device) != 0) {
        FaSignalSemaphore(sSemaphore);
        return NAND_ERROR_PARAM;
    }
    info->sectors = device->size >> 9;
    info->cylinders = info->sectors / 255 / 63 / FA_SECTOR_SIZE;
    info->heads = 255;
    info->trackSectors = 63;
    info->sectorSize = FA_SECTOR_SIZE;
    info->flags = 0;
    info->formatParam = NULL;
    FaSignalSemaphore(sSemaphore);
    return 0;
}

s32 FaNandGetDriver(FaDiskDriver* driver, u32 param) {
    driver->param = param;
    driver->funcs = (FaDriver*)&kDriver;
    return 0;
}

s32 FaNandRegisterFile(const s8* path, u32 size) {
    u16 i;
    if (FaStrLen(path) >= 76) {
        return NAND_ERROR_PARAM;
    }
    if (!sIsInitialized) {
        FaFill(sFiles, 0, sizeof(sFiles));
        sIsInitialized++;
        sSemaphoreParam.count = 1;
        sSemaphoreParam.maxCount = 1;
        sSemaphoreParam.semaphore = &sSemaphoreData;
        sSemaphore = FaCreateSemaphore(&sSemaphoreParam);
        if (sSemaphore == NULL) {
            return NAND_ERROR_SYSTEM;
        }
    }
    for (i = 0; i < MAX_FILES; i++) {
        if (FaStrCompare(sFiles[i].path, path) == 0) {
            return 0;
        }
        if (sFiles[i].disk == NULL) {
            FaStrCopy(sFiles[i].path, path);
            sFiles[i].size = size;
            break;
        }
    }
    return i == MAX_FILES ? NAND_ERROR_NO_FILE : 0;
}

s32 FaNandRead(u32 count, u8* data, u32 block, u32 sectorSize, u32* done, const FaDisk* disk) {
    s32 result = 0;
    u16 i;
    u32 fileSize;
    u32 offset;
    u32 remainingSize;
    NandFile* device = NULL;
    u32 position;
    u8 sector[FA_SECTOR_SIZE] __attribute__((aligned(32)));
    for (i = 0; i < MAX_FILES; i++) {
        if (sFiles[i].disk == disk) {
            device = &sFiles[i];
            break;
        }
    }
    result = i == MAX_FILES ? NAND_ERROR_NO_FILE : 0;
    if (result != 0) {
        return NAND_ERROR_PARAM;
    }
    remainingSize = count * sectorSize;
    offset = block * sectorSize;
    fileSize = device->size;
    if (NANDTell(&device->file, &position) != 0 || position != offset) {
        result = NANDSeek(&device->file, offset, 0);
    } else {
        result = 0;
    }
    if (result >= 0) {
        if (offset + remainingSize > fileSize) {
            // Only what the file has, and an error
            remainingSize = fileSize - offset;
            offset = 0;
            while (remainingSize >= sizeof(sector)) {
                result = NANDRead(&device->file, sector, sizeof(sector));
                if (result < 0) {
                    return NAND_ERROR_NO_FILE;
                }
                FaCopy(data + offset, sector, result);
                offset += result;
                remainingSize -= result;
            }
            if (remainingSize != 0) {
                result = NANDRead(&device->file, sector, remainingSize);
                if (result < 0) {
                    return NAND_ERROR_NO_FILE;
                }
                FaCopy(data + offset, sector, result);
            }
            return NAND_ERROR_NO_FILE;
        }
        offset = 0;
        while (remainingSize >= sizeof(sector)) {
            result = NANDRead(&device->file, sector, sizeof(sector));
            if (result < 0) {
                SetError(disk, result);
                return result;
            }
            FaCopy(data + offset, sector, result);
            offset += result;
            remainingSize -= result;
        }
        if (remainingSize != 0) {
            result = NANDRead(&device->file, sector, remainingSize);
            if (result < 0) {
                SetError(disk, result);
                return result;
            }
            FaCopy(data + offset, sector, result);
        }
        *done = count;
        return 0;
    } else {
        SetError(disk, result);
        return result;
    }
}

s32 FaNandWrite(u32 count, const u8* data, u32 block, u32 sectorSize, u32* done, const FaDisk* disk) {
    s32 result = 0;
    u16 i;
    u32 fileSize;
    u32 offset;
    u32 remainingSize;
    NandFile* device = NULL;
    u32 position;
    u8 sector[FA_SECTOR_SIZE] __attribute__((aligned(32)));
    for (i = 0; i < MAX_FILES; i++) {
        if (sFiles[i].disk == disk) {
            device = &sFiles[i];
            break;
        }
    }
    result = i == MAX_FILES ? NAND_ERROR_NO_FILE : 0;
    if (result != 0) {
        return NAND_ERROR_PARAM;
    }
    remainingSize = count * sectorSize;
    offset = block * sectorSize;
    fileSize = device->size;
    if (NANDTell(&device->file, &position) != 0 || position != offset) {
        result = NANDSeek(&device->file, offset, 0);
    } else {
        result = 0;
    }
    if (result >= 0) {
        if (offset + remainingSize > fileSize) {
            // Only what the file has, and an error
            remainingSize = fileSize - offset;
            offset = 0;
            while (remainingSize >= sizeof(sector)) {
                FaCopy(sector, data + offset, sizeof(sector));
                result = NANDWrite(&device->file, sector, sizeof(sector));
                if (result < 0) {
                    return NAND_ERROR_NO_FILE;
                }
                remainingSize -= result;
                offset += result;
            }
            if (remainingSize != 0) {
                FaCopy(sector, data + offset, remainingSize);
                NANDWrite(&device->file, sector, remainingSize);
            }
            return NAND_ERROR_NO_FILE;
        }
        offset = 0;
        while (remainingSize >= sizeof(sector)) {
            FaCopy(sector, data + offset, sizeof(sector));
            result = NANDWrite(&device->file, sector, sizeof(sector));
            if (result < 0) {
                SetError(disk, result);
                return result;
            }
            remainingSize -= result;
            offset += result;
        }
        if (remainingSize != 0) {
            FaCopy(sector, data + offset, remainingSize);
            result = NANDWrite(&device->file, sector, remainingSize);
            if (result < 0) {
                SetError(disk, result);
                return result;
            }
        }
        *done = count;
        return 0;
    } else {
        SetError(disk, result);
        return result;
    }
}
