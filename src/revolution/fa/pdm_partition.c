#include "revolution/fa_internal.h"

#define TABLE_OFFSET 446

#define LOAD_FIELD(sector, index, offset)                                                                              \
    ((sector)[TABLE_OFFSET + (offset) + (index) * 16] + ((sector)[TABLE_OFFSET + 1 + (offset) + (index) * 16] << 8) +  \
     ((sector)[TABLE_OFFSET + 2 + (offset) + (index) * 16] << 16) +                                                    \
     ((sector)[TABLE_OFFSET + 3 + (offset) + (index) * 16] << 24))
#define GET_START(sector, index) LOAD_FIELD(sector, index, 8)
#define GET_SIZE(sector, index) LOAD_FIELD(sector, index, 12)

// A partition can have a table too, with a partition and with the place of the next table
s32 FaPartitionFind(FaPartition* partition) {
    s32 error;
    u32 wantedIndex;
    u32 index;
    u32 start;
    u32 size;
    u32 tableStart;
    u16 i;
    u16 j;
    u32 isTable;
    u32 done;
    u32 starts[4];
    u32 sizes[4];
    u8 sector[FA_SECTOR_SIZE] __attribute__((aligned(32)));

    index = 0;
    partition->start = 0;
    wantedIndex = partition->index;
    partition->sectors = partition->disk->info.sectors;
    error = FaDiskRead(partition->disk, sector, 0, 1, FA_SECTOR_SIZE, &done);
    if (error != FA_DISK_OK) {
        return error;
    }
    FatCheckPartitionTable(sector, partition->disk->info.sectors, &isTable);
    if (isTable) {
        starts[0] = GET_START(sector, 0);
        starts[1] = GET_START(sector, 1);
        starts[2] = GET_START(sector, 2);
        starts[3] = GET_START(sector, 3);
        sizes[0] = GET_SIZE(sector, 0);
        sizes[1] = GET_SIZE(sector, 1);
        sizes[2] = GET_SIZE(sector, 2);
        sizes[3] = GET_SIZE(sector, 3);
        index = 0;
        for (i = 0; i < 4; i++) {
            start = starts[i];
            size = sizes[i];
            if (start == 0 || size == 0) {
                return FA_DISK_NO_PARTITION;
            }
            error = FaDiskRead(partition->disk, sector, start, 1, FA_SECTOR_SIZE, &done);
            if (error != FA_DISK_OK) {
                return error;
            }
            FatCheckPartitionTable(sector, partition->disk->info.sectors, &isTable);
            if (isTable) {
                tableStart = starts[i];
                start = tableStart;
                for (j = 0; j < 2; j++) {
                    if (j == 0) {
                        start += GET_START(sector, 0);
                        size = GET_SIZE(sector, 0);
                        error = FaDiskRead(partition->disk, sector, start, 1, FA_SECTOR_SIZE, &done);
                        if (error != FA_DISK_OK) {
                            return error;
                        }
                        if (wantedIndex == index) {
                            partition->start = start;
                            partition->sectors = size;
                            return FA_DISK_OK;
                        }
                        index++;
                    } else {
                        start = tableStart + GET_START(sector, 1);
                        size = GET_SIZE(sector, 1);
                        if (start == 0 || size == 0) {
                            break;
                        }
                        error = FaDiskRead(partition->disk, sector, start, 1, FA_SECTOR_SIZE, &done);
                        if (error != FA_DISK_OK) {
                            return error;
                        }
                        FatCheckPartitionTable(sector, partition->disk->info.sectors, &isTable);
                        if (!isTable) {
                            break;
                        }
                        j = 0;
                    }
                }
            } else {
                if (wantedIndex == index) {
                    partition->start = start;
                    partition->sectors = size;
                    break;
                }
                index++;
            }
        }
    } else {
        if (wantedIndex >= 2) {
            return FA_DISK_NO_PARTITION;
        }
        partition->start = index;
        partition->sectors = partition->disk->info.sectors;
    }
    return FA_DISK_OK;
}

u32 FaPartitionToDisk(FaPartition* partition, u32 sector, u16 sectorSize) {
    u32 start;
    u16 diskSectorSize;
    u16 diskRatio;
    u16 ratio;
    FaDiskGetSectorSize(partition->disk, &diskSectorSize);
    if (sectorSize == diskSectorSize) {
        return sector + partition->start;
    }

    diskRatio = diskSectorSize / 512;
    start = partition->start;
    if (diskRatio == 2) {
        start <<= 1;
    } else if (diskRatio == 4) {
        start <<= 2;
    } else if (diskRatio == 8) {
        start <<= 3;
    }
    ratio = sectorSize / 512;
    if (ratio == 2) {
        start >>= 1;
    } else if (ratio == 4) {
        start >>= 2;
    } else if (ratio == 8) {
        start >>= 3;
    }
    return sector + start;
}

s32 FaPartitionOpen(FaDisk* disk, u32 index, FaPartition** partition) {
    s32 error;
    u16 i;
    *partition = NULL;
    if (gFaDiskSet.partitionCount >= FA_MAX_DISKS) {
        return FA_DISK_TOO_MANY_PARTITIONS;
    }
    for (i = 0; i < FA_MAX_DISKS; i++) {
        if (!(gFaDiskSet.partitions[i].flags & FA_PARTITION_USED)) {
            break;
        }
    }
    if (i == FA_MAX_DISKS) {
        return FA_DISK_TOO_MANY_PARTITIONS;
    }
    error = FaDiskSetPartition(disk, &gFaDiskSet.partitions[i]);
    if (error != FA_DISK_OK) {
        return error;
    }
    gFaDiskSet.partitionCount++;
    gFaDiskSet.partitions[i].flags |= FA_PARTITION_USED;
    gFaDiskSet.partitions[i].disk = disk;
    gFaDiskSet.partitions[i].index = index;
    *partition = &gFaDiskSet.partitions[i];
    return FA_DISK_OK;
}

s32 FaPartitionClose(FaPartition* partition) {
    partition->flags &= ~FA_PARTITION_USED;
    gFaDiskSet.partitionCount--;
    return FA_DISK_OK;
}

u32 FaPartitionIsInitialized(FaPartition* partition) {
    return (partition->flags & FA_PARTITION_INITIALIZED) >> 2;
}

void FaPartitionSetDriverError(FaPartition* partition, s32 error) {
    partition->driverError = error;
}

s32 FaPartitionGetDriverError(FaPartition* partition) {
    return partition->driverError;
}

s32 FaPartitionGetInfo(FaPartition* partition, FaDiskInfo* info) {
    s32 error;
    error = FaDiskGetInfo(partition->disk, info);
    if (error != FA_DISK_OK) {
        return error;
    }
    return FA_DISK_OK;
}

s32 FaPartitionInit(FaPartition* partition) {
    s32 error;
    if (!(partition->flags & FA_PARTITION_INITIALIZED)) {
        error = FaDiskSetPartition(partition->disk, partition);
        if (error != FA_DISK_OK) {
            return error;
        }
        error = FaDiskInit(partition->disk);
        if (error != FA_DISK_OK) {
            return error;
        }
    } else {
        return FA_DISK_ALREADY_INITIALIZED;
    }
    partition->flags |= FA_PARTITION_INITIALIZED;
    return FA_DISK_OK;
}

s32 FaPartitionMount(FaPartition* partition) {
    s32 error;
    if (!(partition->flags & FA_PARTITION_MOUNTED)) {
        error = FaDiskSetPartition(partition->disk, partition);
        if (error != FA_DISK_OK) {
            return error;
        }
        error = FaDiskMount(partition->disk);
        if (error != FA_DISK_OK) {
            return error;
        }
        error = FaPartitionFind(partition);
        if (error != FA_DISK_OK) {
            FaDiskUnmount(partition->disk, FALSE);
            return error;
        }
    } else {
        return FA_DISK_ALREADY_MOUNTED;
    }
    partition->flags = (partition->flags & ~FA_PARTITION_MEDIA_CHANGED) | FA_PARTITION_MOUNTED;
    return FA_DISK_OK;
}

s32 FaPartitionFormat(FaPartition* partition, const u8* param) {
    s32 error;
    error = FaDiskSetPartition(partition->disk, partition);
    if (error != FA_DISK_OK) {
        return error;
    }
    error = FaDiskFormat(partition->disk, param);
    if (error != FA_DISK_OK) {
        return error;
    }
    return FA_DISK_OK;
}

s32 FaPartitionRead(FaPartition* partition, u8* data, u32 sector, u32 count, u16 sectorSize, u32* done) {
    s32 error;
    u32 diskSector;
    if ((partition->flags & FA_PARTITION_MOUNTED) != FA_PARTITION_MOUNTED ||
        (partition->flags & FA_PARTITION_MEDIA_CHANGED) == FA_PARTITION_MEDIA_CHANGED) {
        return FA_DISK_NO_ACCESS;
    }
    error = FaDiskSetPartition(partition->disk, partition);
    if (error != FA_DISK_OK) {
        return error;
    }
    if (partition->sectors <= sector) {
        return FA_DISK_OUT_OF_RANGE;
    }
    if (partition->sectors < sector + count) {
        count -= sector + count - partition->sectors;
    }
    diskSector = FaPartitionToDisk(partition, sector, sectorSize);
    error = FaDiskRead(partition->disk, data, diskSector, count, sectorSize, done);
    if (error != FA_DISK_OK) {
        return error;
    }
    return FA_DISK_OK;
}

s32 FaPartitionWrite(FaPartition* partition, const u8* data, u32 sector, u32 count, u16 sectorSize, u32* done) {
    s32 error;
    u32 diskSector;
    if ((partition->flags & FA_PARTITION_MOUNTED) != FA_PARTITION_MOUNTED ||
        (partition->flags & FA_PARTITION_MEDIA_CHANGED) == FA_PARTITION_MEDIA_CHANGED) {
        return FA_DISK_NO_ACCESS;
    }
    error = FaDiskSetPartition(partition->disk, partition);
    if (error != FA_DISK_OK) {
        return error;
    }
    if (partition->sectors <= sector) {
        return FA_DISK_OUT_OF_RANGE;
    }
    if (partition->sectors < sector + count) {
        count -= sector + count - partition->sectors;
    }
    diskSector = FaPartitionToDisk(partition, sector, sectorSize);
    error = FaDiskWrite(partition->disk, data, diskSector, count, sectorSize, done);
    if (error != FA_DISK_OK) {
        return error;
    }
    return FA_DISK_OK;
}

s32 FaPartitionUnmount(FaPartition* partition, u32 isForced) {
    s32 error;
    s32 result = FA_DISK_OK;
    if (partition->flags & FA_PARTITION_MOUNTED) {
        error = FaDiskSetPartition(partition->disk, partition);
        if (error != FA_DISK_OK) {
            return error;
        }
        error = FaDiskUnmount(partition->disk, isForced);
        if (error != FA_DISK_OK) {
            result = error;
        }
    } else {
        result = FA_DISK_NOT_MOUNTED;
    }
    if (result == FA_DISK_OK || isForced == TRUE) {
        partition->flags &= ~FA_PARTITION_MEDIA_CHANGED;
        partition->flags &= ~FA_PARTITION_MOUNTED;
    }
    return result;
}

s32 FaPartitionFinalize(FaPartition* partition) {
    s32 error;
    if (partition->flags & FA_PARTITION_INITIALIZED) {
        error = FaDiskSetPartition(partition->disk, partition);
        if (error != FA_DISK_OK) {
            return error;
        }
        error = FaDiskFinalize(partition->disk);
        if (error != FA_DISK_OK) {
            return error;
        }
    } else {
        return FA_DISK_NOT_INITIALIZED;
    }
    partition->flags &= ~FA_PARTITION_INITIALIZED;
    return FA_DISK_OK;
}

s32 FaPartitionSetCallbacks(FaPartition* partition, FaMediaCallbacks* callbacks) {
    partition->callbacks.insert = callbacks->insert;
    partition->callbacks.eject = callbacks->eject;
    return FA_DISK_OK;
}

s32 FaPartitionClearCallbacks(FaPartition* partition) {
    partition->callbacks.insert = NULL;
    partition->callbacks.eject = NULL;
    return FA_DISK_OK;
}

// An ejected disk without a callback for it calls the one of the insertion
void FaPartitionOnMediaChange(FaDisk* disk, u32 isInserted) {
    u16 i;
    FaPartition* partition;
    for (i = 0; i < FA_MAX_DISKS; i++) {
        partition = &gFaDiskSet.partitions[i];
        if ((gFaDiskSet.partitions[i].flags & FA_PARTITION_USED) && gFaDiskSet.partitions[i].disk == disk) {
            partition->flags |= FA_PARTITION_MEDIA_CHANGED;
            if (isInserted == FALSE && gFaDiskSet.partitions[i].callbacks.eject != NULL) {
                gFaDiskSet.partitions[i].callbacks.eject(partition);
            } else if (gFaDiskSet.partitions[i].callbacks.insert != NULL) {
                gFaDiskSet.partitions[i].callbacks.insert(partition);
            }
        }
    }
}
