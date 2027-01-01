#include "revolution/fa_internal.h"

// The drivers have blocks of 512 bytes, and a sector can have more than one

static FaDiskDriver sDrivers[FA_MAX_DISKS];

static s32 ToBlocks(FaDisk* disk, u32 sector, u32 count, u16 sectorSize, u32* block, u32* blockCount) {
    s32 error;
    u32 ratio;
    *block = sector;
    error = FA_DISK_OK;
    *blockCount = count;
    if (sectorSize > FA_SECTOR_SIZE) {
        ratio = sectorSize >> 9;
        if (ratio == 2) {
            *block <<= 1;
        } else if (ratio == 4) {
            *block <<= 2;
        } else if (ratio == 8) {
            *block <<= 3;
        }
        if (ratio == 2) {
            *blockCount <<= 1;
        } else if (ratio == 4) {
            *blockCount <<= 2;
        } else if (ratio == 8) {
            *blockCount <<= 3;
        }
    } else if (sectorSize < FA_SECTOR_SIZE) {
        error = FA_DISK_BAD_LAYOUT;
    }
    return error;
}

static s32 ToSectors(FaDisk* disk, u32 block, u32 blockCount, u16 sectorSize, u32* sector, u32* count) {
    s32 error;
    u32 ratio;
    *sector = block;
    error = FA_DISK_OK;
    *count = blockCount;
    if (sectorSize > FA_SECTOR_SIZE) {
        ratio = sectorSize >> 9;
        if (ratio == 2) {
            *sector >>= 1;
        } else if (ratio == 4) {
            *sector >>= 2;
        } else if (ratio == 8) {
            *sector >>= 3;
        }
        if (ratio == 2) {
            *count >>= 1;
        } else if (ratio == 4) {
            *count >>= 2;
        } else if (ratio == 8) {
            *count >>= 3;
        }
    } else if (sectorSize < FA_SECTOR_SIZE) {
        error = FA_DISK_BAD_LAYOUT;
    }
    return error;
}

s32 FaDiskInitSet(void) {
    FaFill(&gFaDiskSet, 0, sizeof(FaDiskSet));
    return FA_DISK_OK;
}

s32 FaDiskOpen(FaDiskSetup* setup, FaDisk** newDisk) {
    FaDisk* disk;
    FaDiskDriver* driver;
    u16 i;
    *newDisk = NULL;
    if (gFaDiskSet.diskCount >= FA_MAX_DISKS) {
        return FA_DISK_TOO_MANY_DISKS;
    }
    for (i = 0; i < FA_MAX_DISKS; i++) {
        if (!(gFaDiskSet.disks[i].flags & FA_DISK_USED)) {
            break;
        }
    }
    if (i >= FA_MAX_DISKS) {
        return FA_DISK_TOO_MANY_DISKS;
    }

    driver = &sDrivers[i];
    setup->getDriver(driver, setup->param);
    disk = &gFaDiskSet.disks[i];
    disk->driver.funcs = driver->funcs;
    disk->driver.param = driver->param;
    disk->flags |= FA_DISK_USED;
    gFaDiskSet.diskCount++;
    *newDisk = disk;
    return FA_DISK_OK;
}

s32 FaDiskClose(FaDisk* disk) {
    if (disk->initCount != 0) {
        return FA_DISK_IN_USE;
    }
    if (disk->mountCount != 0) {
        return FA_DISK_IN_MOUNT;
    }
    disk->flags &= ~FA_DISK_USED;
    gFaDiskSet.diskCount--;
    return FA_DISK_OK;
}

s32 FaDiskSetPartition(FaDisk* disk, FaPartition* partition) {
    disk->partition = partition;
    return FA_DISK_OK;
}

s32 FaDiskGetInfo(FaDisk* disk, FaDiskInfo* info) {
    *info = disk->info;
    return FA_DISK_OK;
}

s32 FaDiskGetSectorSize(FaDisk* disk, u16* size) {
    *size = disk->info.sectorSize;
    return FA_DISK_OK;
}

s32 FaDiskInit(FaDisk* disk) {
    s32 error;
    if (disk->initCount == 0) {
        error = disk->driver.funcs->init(disk);
        if (error != FA_DISK_OK) {
            FaPartitionSetDriverError(disk->partition, error);
            return FA_DISK_DRIVER;
        }
    }
    disk->initCount++;
    return FA_DISK_OK;
}

s32 FaDiskMount(FaDisk* disk) {
    s32 error;
    if (disk->mountCount == 0) {
        error = disk->driver.funcs->mount(disk);
        if (error != FA_DISK_OK) {
            FaPartitionSetDriverError(disk->partition, error);
            return FA_DISK_DRIVER;
        }
        error = disk->driver.funcs->getInfo(disk, &disk->info);
        if (error != FA_DISK_OK) {
            FaPartitionSetDriverError(disk->partition, error);
            disk->driver.funcs->unmount(disk);
            return FA_DISK_DRIVER;
        }
        if (disk->info.flags & FA_MEDIA_PROTECTED) {
            disk->flags |= FA_DISK_PROTECTED;
        } else {
            disk->flags &= ~FA_DISK_PROTECTED;
        }
    }
    disk->mountCount++;
    return FA_DISK_OK;
}

s32 FaDiskFormat(FaDisk* disk, const u8* param) {
    s32 error;
    error = disk->driver.funcs->format(disk, param);
    if (error != FA_DISK_OK) {
        FaPartitionSetDriverError(disk->partition, error);
        return FA_DISK_DRIVER;
    }
    return FA_DISK_OK;
}

s32 FaDiskRead(FaDisk* disk, u8* data, u32 sector, u32 count, u16 sectorSize, u32* done) {
    s32 error;
    u32 block;
    u32 blockCount;
    u32 unused;
    error = ToBlocks(disk, sector, count, sectorSize, &block, &blockCount);
    if (error != FA_DISK_OK) {
        return error;
    }
    error = disk->driver.funcs->read(disk, data, block, blockCount, done);
    ToSectors(disk, block, *done, sectorSize, &unused, done);
    if (error != FA_DISK_OK) {
        FaPartitionSetDriverError(disk->partition, error);
        return FA_DISK_DRIVER;
    }
    return FA_DISK_OK;
}

s32 FaDiskWrite(FaDisk* disk, const u8* data, u32 sector, u32 count, u16 sectorSize, u32* done) {
    s32 error;
    u32 block;
    u32 blockCount;
    u32 unused;
    error = ToBlocks(disk, sector, count, sectorSize, &block, &blockCount);
    if (error != FA_DISK_OK) {
        return error;
    }
    error = disk->driver.funcs->write(disk, data, block, blockCount, done);
    ToSectors(disk, block, *done, sectorSize, &unused, done);
    if (error != FA_DISK_OK) {
        FaPartitionSetDriverError(disk->partition, error);
        return FA_DISK_DRIVER;
    }
    return FA_DISK_OK;
}

s32 FaDiskUnmount(FaDisk* disk, u32 isForced) {
    s32 error = FA_DISK_OK;
    if (disk->mountCount == 1) {
        error = disk->driver.funcs->unmount(disk);
        if (error != FA_DISK_OK) {
            FaPartitionSetDriverError(disk->partition, error);
            error = FA_DISK_DRIVER;
        }
    } else if (disk->mountCount == 0) {
        return FA_DISK_NOT_MOUNTED;
    }
    if (error == FA_DISK_OK || isForced == TRUE) {
        disk->mountCount--;
    }
    return error;
}

s32 FaDiskFinalize(FaDisk* disk) {
    s32 error;
    if (disk->initCount == 1) {
        error = disk->driver.funcs->finalize(disk);
        if (error != FA_DISK_OK) {
            FaPartitionSetDriverError(disk->partition, error);
            return FA_DISK_DRIVER;
        }
    } else if (disk->initCount == 0) {
        return FA_DISK_NOT_INITIALIZED;
    }
    disk->initCount--;
    return FA_DISK_OK;
}

void FaDiskOnEject(FaDisk* disk) {
    disk->flags &= ~FA_DISK_INSERTED;
    FaPartitionOnMediaChange(disk, FALSE);
}

void FaDiskOnInsert(FaDisk* disk) {
    disk->flags |= FA_DISK_INSERTED;
    FaPartitionOnMediaChange(disk, TRUE);
}
