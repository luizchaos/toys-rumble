#include "revolution/fa_internal.h"

static inline s32 ConvertError(FaVolume* volume, s32 error) {
    if (error != FA_DISK_OK) {
        if (error == FA_DISK_DRIVER) {
            gFaVolumeSet.driverError = FaPartitionGetDriverError(volume->partition);
            volume->driverError = gFaVolumeSet.driverError;
            return FA_ERROR_DRIVER;
        }
        return -1;
    }
    return 0;
}

#define LABEL_LENGTH 11

// Where the label is in the first sector
#define LABEL_OFFSET 43
#define LABEL_OFFSET_FAT32 71

void FaVolumeSetLabel(FaVolume* volume, const u8* label) {
    FaCopy(volume->label, label, LABEL_LENGTH);
    volume->label[LABEL_LENGTH] = 0;
}

void FaVolumeGetLabel(u8* label, FaVolume* volume) {
    FaCopy(label, volume->label, LABEL_LENGTH);
    label[LABEL_LENGTH] = 0;
}

s32 FaVolumeWriteLabel(FaVolume* volume, const s8* label) {
    s32 error;
    PF_CACHE_PAGE* page;
    u32 isCached;
    u32 done;
    error = FaCacheGetDataPage(volume, FA_UNKNOWN, &page, &isCached);
    if (error != 0) {
        return error;
    }

    error = ConvertError(volume,
                         FaPartitionRead(volume->partition, page->data, 0, 1, volume->layout.sectorSize, &done));
    if (error != 0) {
        FaCacheFreeDataPage(volume, page);
        return error;
    }
    if (done != 1) {
        FaCacheFreeDataPage(volume, page);
        return FA_ERROR_IO;
    }

    if (volume->layout.type == FAT32) {
        FaCopy(page->data + LABEL_OFFSET_FAT32, label, LABEL_LENGTH);
    } else {
        FaCopy(page->data + LABEL_OFFSET, label, LABEL_LENGTH);
    }
    error = ConvertError(volume,
                         FaPartitionWrite(volume->partition, page->data, 0, 1, volume->layout.sectorSize, &done));
    FaCacheFreeDataPage(volume, page);
    if (error != 0) {
        return error;
    }
    if (done != 1) {
        return FA_ERROR_IO;
    }
    FaCopy(volume->label, label, LABEL_LENGTH);
    volume->label[LABEL_LENGTH] = 0;
    return 0;
}

void FaVolumeOnEject(FaPartition* partition) {
    FaVolume* volume;
    u32 i;
    volume = gFaVolumeSet.volumes;
    for (i = 0; i < FA_MAX_DISKS; volume++, i++) {
        if (volume->partition == partition) {
            if (volume->flags & FA_VOLUME_MOUNTED) {
                volume->flags |= FA_VOLUME_WANTS_UNMOUNT;
            }
            volume->flags &= ~(u32)(FA_VOLUME_INSERTED | FA_VOLUME_MOUNTED);
        }
    }
}

void FaVolumeOnInsert(FaPartition* partition) {
    FaVolume* volume;
    u32 i;
    volume = gFaVolumeSet.volumes;
    for (i = 0; i < FA_MAX_DISKS; volume++, i++) {
        if (volume->partition == partition) {
            volume->flags |= FA_VOLUME_INSERTED | FA_VOLUME_WANTS_MOUNT;
        }
    }
}

u32 FaVolumeIsInserted(FaVolume* volume) {
    return (volume->flags >> 2) & 1;
}

u32 FaVolumeWantsMount(FaVolume* volume) {
    return (volume->flags >> 4) & 1;
}

void FaVolumeClearWantsMount(FaVolume* volume) {
    volume->flags &= ~(u32)FA_VOLUME_WANTS_MOUNT;
}

u32 FaVolumeWantsUnmount(FaVolume* volume) {
    return (volume->flags >> 5) & 1;
}

void FaVolumeClearWantsUnmount(FaVolume* volume) {
    volume->flags &= ~(u32)FA_VOLUME_WANTS_UNMOUNT;
}

s32 FaVolumeInitDriver(FaVolume* volume) {
    s32 error;
    FaMediaCallbacks callbacks;
    callbacks.insert = FaVolumeOnInsert;
    callbacks.eject = FaVolumeOnEject;
    error = FaPartitionSetCallbacks(volume->partition, &callbacks);
    if (error != FA_DISK_OK) {
        return -1;
    }

    error = FaPartitionInit(volume->partition);
    if (error != FA_DISK_OK) {
        FaPartitionClearCallbacks(volume->partition);
        if (error == FA_DISK_DRIVER) {
            gFaVolumeSet.driverError = FaPartitionGetDriverError(volume->partition);
            volume->driverError = gFaVolumeSet.driverError;
            return FA_ERROR_DRIVER;
        }
        return -1;
    }
    return 0;
}

s32 FaVolumeFinalizeDriver(FaVolume* volume) {
    s32 error;
    error = FaPartitionClearCallbacks(volume->partition);
    if (error != FA_DISK_OK) {
        return -1;
    }
    error = FaPartitionFinalize(volume->partition);
    if (error != FA_DISK_OK) {
        if (error == FA_DISK_DRIVER) {
            gFaVolumeSet.driverError = FaPartitionGetDriverError(volume->partition);
            volume->driverError = gFaVolumeSet.driverError;
            return FA_ERROR_DRIVER;
        }
        return -1;
    }
    return 0;
}

s32 FaVolumeMountDriver(FaVolume* volume) {
    s32 error;
    FaDiskInfo info;
    u32 isCached;
    PF_CACHE_PAGE* page;
    u32 done;
    error = FaPartitionMount(volume->partition);
    if (error != FA_DISK_OK) {
        if (error == FA_DISK_DRIVER) {
            gFaVolumeSet.driverError = FaPartitionGetDriverError(volume->partition);
            volume->driverError = gFaVolumeSet.driverError;
            return FA_ERROR_DRIVER;
        }
        return -1;
    }

    error = FaPartitionGetInfo(volume->partition, &info);
    if (error != FA_DISK_OK) {
        FaPartitionUnmount(volume->partition, FALSE);
        return -1;
    }
    if (info.flags & FA_MEDIA_PROTECTED) {
        volume->flags |= FA_VOLUME_PROTECTED;
    } else {
        volume->flags &= ~(u32)FA_VOLUME_PROTECTED;
    }
    if (info.flags & FA_MEDIA_FORMAT_PARAM) {
        volume->formatParam = info.formatParam;
        volume->flags |= FA_VOLUME_FORMAT_PARAM;
    }
    if (info.flags & FA_MEDIA_FLAG_8) {
        volume->flags |= FA_VOLUME_FLAG_80;
    }

    FaCacheGetDataPage(volume, FA_UNKNOWN, &page, &isCached);
    error = FaPartitionRead(volume->partition, page->buffer, 0, 1, FA_SECTOR_SIZE, &done);
    if (error != FA_DISK_OK) {
        if (error == FA_DISK_DRIVER) {
            gFaVolumeSet.driverError = FaPartitionGetDriverError(volume->partition);
            volume->driverError = gFaVolumeSet.driverError;
            error = FA_ERROR_DRIVER;
        } else {
            error = -1;
        }
        FaCacheFreeDataPage(volume, page);
        FaPartitionUnmount(volume->partition, FALSE);
        return error;
    }
    error = FatLayoutRead(&volume->layout, page->buffer);
    if (error != FA_DISK_OK) {
        FaCacheFreeDataPage(volume, page);
        FaPartitionUnmount(volume->partition, FALSE);
        return FA_ERROR_FORMAT;
    }

    volume->freeClusters = FA_UNKNOWN;
    volume->lastFreeCluster = FA_UNKNOWN;
    if (volume->layout.type == FAT32) {
        error = FaPartitionRead(volume->partition, page->buffer, volume->layout.infoSector, 1, FA_SECTOR_SIZE,
                                &done);
        if (error != FA_DISK_OK) {
            if (error == FA_DISK_DRIVER) {
                gFaVolumeSet.driverError = FaPartitionGetDriverError(volume->partition);
                volume->driverError = gFaVolumeSet.driverError;
                error = FA_ERROR_DRIVER;
            } else {
                error = -1;
            }
            FaCacheFreeDataPage(volume, page);
            FaPartitionUnmount(volume->partition, FALSE);
            return error;
        }
        error = FatLayoutReadInfo(&volume->layout, page->buffer, &volume->freeClusters, &volume->lastFreeCluster);
        if (error != FA_DISK_OK) {
            FaCacheFreeDataPage(volume, page);
            FaPartitionUnmount(volume->partition, FALSE);
            return -1;
        }
    }
    FaCacheFreeDataPage(volume, page);
    return 0;
}

s32 FaVolumeUnmountDriver(FaVolume* volume, u32 isForced) {
    s32 error;
    error = FaPartitionUnmount(volume->partition, isForced == TRUE);
    if (error != FA_DISK_OK) {
        if (error == FA_DISK_DRIVER) {
            gFaVolumeSet.driverError = FaPartitionGetDriverError(volume->partition);
            volume->driverError = gFaVolumeSet.driverError;
            return FA_ERROR_DRIVER;
        }
        return -1;
    }
    return 0;
}

s32 FaVolumeFormatDriver(FaVolume* volume, const u8* param) {
    s32 error;
    error = FaPartitionFormat(volume->partition, param);
    if (error != FA_DISK_OK) {
        if (error == FA_DISK_DRIVER) {
            gFaVolumeSet.driverError = FaPartitionGetDriverError(volume->partition);
            volume->driverError = gFaVolumeSet.driverError;
            return FA_ERROR_DRIVER;
        }
        return -1;
    }
    return 0;
}

s32 FaVolumeRead(FaVolume* volume, u8* data, u32 sector, u32 count, u32* done) {
    s32 error;
    error = FaPartitionRead(volume->partition, data, sector, count, volume->layout.sectorSize, done);
    if (error != FA_DISK_OK) {
        if (error == FA_DISK_DRIVER) {
            gFaVolumeSet.driverError = FaPartitionGetDriverError(volume->partition);
            volume->driverError = gFaVolumeSet.driverError;
            return FA_ERROR_DRIVER;
        }
        return -1;
    }
    return 0;
}

s32 FaVolumeWrite(FaVolume* volume, const u8* data, u32 sector, u32 count, u32* done) {
    s32 error;
    error = FaPartitionWrite(volume->partition, data, sector, count, volume->layout.sectorSize, done);
    if (error != FA_DISK_OK) {
        if (error == FA_DISK_DRIVER) {
            gFaVolumeSet.driverError = FaPartitionGetDriverError(volume->partition);
            volume->driverError = gFaVolumeSet.driverError;
            return FA_ERROR_DRIVER;
        }
        return -1;
    }
    return 0;
}
