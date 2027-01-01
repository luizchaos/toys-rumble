#include "revolution/fa_internal.h"

#define CONFIG_KNOWN_CHARACTERS 0x20000

// Of the function that sets the information of FAT32
#define SETUP_KEEP_COUNT 1
#define SETUP_COUNT_AGAIN 2
#define SETUP_UPDATE 4
#define SETUP_NO_UPDATE 8

#define FA_INFO_KEEP_COUNT 1
#define FA_INFO_ALL 7

#define DRIVE_ATTACHED 0x01
#define DRIVE_MOUNTED 0x02
#define DRIVE_INSERTED 0x10

#define SET_ERROR(volume, error) (gFaVolumeSet.lastError = (error), (volume)->lastError = (error))

FaVolumeSet gFaVolumeSet;

static inline u32 IsContextRegistered(s32 context) {
    u32 i;
    for (i = 1; i < FA_MAX_CONTEXTS; i++) {
        gFaVolumeSet.contexts[i].isUsed &= 1;
        if (gFaVolumeSet.contexts[i].isUsed != 0 && gFaVolumeSet.contexts[i].id == context) {
            return TRUE;
        }
    }
    return FALSE;
}

static inline void ClearErrors(FaVolume* volume) {
    volume->lastError = 0;
    volume->driverError = 0;
}

static inline s32 InitCurrentDirs(FaVolume* volume) {
    s32 error;
    u32 i;
    s32 context;
    if ((volume->flags & FA_VOLUME_MOUNTED) == 0) {
        return FA_ERROR_NO_ACCESS;
    }
    FaSystemGetContext(&context);
    volume->currentDirs[0].isUsed |= 1;
    if (IsContextRegistered(context)) {
        volume->currentDirs[1].isUsed |= 1;
        volume->currentDirs[1].context = context;
    }
    for (i = 0; i < FA_MAX_CONTEXTS; i++) {
        error = FaEntryGetRoot(volume, &volume->currentDirs[i].entry);
        if (error != 0) {
            return error;
        }
    }
    return 0;
}

static inline s32 FinalizeCurrentDirs(FaVolume* volume) {
    u32 i;
    if ((volume->flags & FA_VOLUME_MOUNTED) == 0) {
        return FA_ERROR_NO_ACCESS;
    }
    for (i = 0; i < FA_MAX_CONTEXTS; i++) {
        volume->currentDirs[i].isUsed = 0;
    }
    return 0;
}

static inline s32 UnmountDriver(FaVolume* volume, u32 isForced) {
    s32 error;
    error = FaVolumeUnmountDriver(volume, isForced);
    if (error != 0) {
        return error;
    }
    FinalizeCurrentDirs(volume);
    volume->flags &= ~FA_VOLUME_MOUNTED;
    return 0;
}

static inline void UnmountAfterEject(FaVolume* volume) {
    FaFileFinalizeAll(volume);
    FaDirFinalizeAll(volume);
    UnmountDriver(volume, TRUE);
    FaVolumeClearWantsUnmount(volume);
    gFaVolumeSet.mountedVolumes--;
}

static inline s32 Mount(FaVolume* volume) {
    s32 error;
    if ((volume->flags & FA_VOLUME_MOUNTED) == 0) {
        error = FaVolumeDoMount(volume);
        if (error != 0) {
            return error;
        }
        volume->infoFlags &= ~FA_INFO_ALL;
        FaVolumeClearWantsUnmount(volume);
        gFaVolumeSet.mountedVolumes++;
    }
    FaVolumeClearWantsMount(volume);
    return 0;
}

static inline s32 CheckMedia(FaVolume* volume) {
    s32 error;
    if (FaVolumeIsInserted(volume)) {
        if (FaVolumeWantsUnmount(volume) && (volume->flags & FA_VOLUME_MOUNTED) == 0) {
            UnmountAfterEject(volume);
        }
        if (FaVolumeWantsMount(volume)) {
            error = Mount(volume);
            if (error != 0) {
                return error;
            }
        }
    } else {
        if (FaVolumeWantsUnmount(volume) && (volume->flags & FA_VOLUME_MOUNTED) == 0) {
            UnmountAfterEject(volume);
        }
        if (FaVolumeWantsMount(volume)) {
            FaVolumeClearWantsMount(volume);
        }
    }
    return 0;
}

static inline s32 InitVolume(FaVolume* volume, FADrvTbl* drive, s16 index) {
    s32 error;
    volume->freeClusters = FA_UNKNOWN;
    volume->lastFreeCluster = FA_UNKNOWN;
    FaFill(volume, 0, sizeof(FaVolume));
    volume->partition = drive->partition;
    volume->letter = index + 'A';
    volume->tailBits.size = 1;
    volume->tailBits.bits = volume->tailBits.ownBits;
    error = FaVolumeInitDriver(volume);
    if (error != 0) {
        return error;
    }
    FaCacheSet(volume, drive->cache->pages, drive->cache->buffers, drive->cache->fatPages, drive->cache->dataPages);
    FaCacheSetTableBufferSize(volume, drive->cache->fatBufferSize);
    FaCacheSetDataBufferSize(volume, drive->cache->dataBufferSize);
    return 0;
}

static inline s32 FinalizeVolume(FaVolume* volume) {
    s32 error = FaVolumeFinalizeDriver(volume);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaVolumeDoMount(FaVolume* volume) {
    s32 result;
    s32 error;
    ClearErrors(volume);
    result = FaVolumeMountDriver(volume);
    if (result != 0) {
        return result;
    }
    if (!volume->layout.sectorSize || (volume->layout.sectorSize & (FA_SECTOR_SIZE - 1)) != 0) {
        return FA_ERROR_TYPE;
    }
    if ((volume->layout.sectorSize >> 9) > volume->cache.tablePages ||
        2 * (volume->layout.sectorSize >> 9) > volume->cache.dataPages) {
        return FA_ERROR_NO_PAGE;
    }
    result = FaCacheInit(volume);
    if (result != 0) {
        return result;
    }
    volume->flags |= FA_VOLUME_MOUNTED;
    error = InitCurrentDirs(volume);
    if (!error && (volume->flags & FA_VOLUME_FORMAT_PARAM) != 0) {
        error = FaVolumeFormatDriver(volume, volume->formatParam);
        if (!error && (volume->flags & FA_VOLUME_FLAG_80) == 0) {
            error = FaTableClear(volume);
            if (!error) {
                error = FaVolumeMakeRoot(volume);
            }
        }
    }
    if (error != 0) {
        volume->flags &= ~FA_VOLUME_MOUNTED;
    }
    return error;
}

s32 FaVolumeDoUnmount(FaVolume* volume, u32 isForced) {
    s32 error;
    s32 stepError;
    error = 0;
    if ((volume->flags & FA_VOLUME_MOUNTED) == 0) {
        return FA_ERROR_NO_ACCESS;
    }
    FaFileFinalizeAll(volume);
    FaDirFinalizeAll(volume);
    stepError = FaCacheFlush(volume);
    if (stepError != 0) {
        error = stepError;
    }
    if (stepError == 0 || (isForced & 1) != 0) {
        FaCacheFree(volume);
        stepError = UnmountDriver(volume, isForced);
        if (stepError != 0 && error == 0) {
            error = stepError;
        }
    }
    if (error == 0 || (isForced & 1) != 0) {
        FaVolumeClearWantsMount(volume);
        FaVolumeClearWantsUnmount(volume);
        gFaVolumeSet.mountedVolumes--;
    }
    return error;
}

s32 FaVolumeDoFormat(FaVolume* volume, const u8* param) {
    s32 error;
    u32 freeClusters;
    if (!volume) {
        return FA_ERROR_PARAM;
    }
    if ((volume->flags & FA_VOLUME_PROTECTED) != 0) {
        return FA_ERROR_PROTECTED;
    }
    error = FaVolumeFormatDriver(volume, param);
    if (error != 0) {
        return error;
    }
    if ((volume->flags & FA_VOLUME_MOUNTED) != 0) {
        FaCacheFree(volume);
        error = FaVolumeDoUnmount(volume, FALSE);
        if (error != 0) {
            return error;
        }
    }
    error = Mount(volume);
    if (error != 0) {
        return error;
    }
    if ((volume->flags & FA_VOLUME_PROTECTED) != 0) {
        return FA_ERROR_PROTECTED;
    }
    if ((volume->flags & FA_VOLUME_FLAG_80) != 0) {
        if (volume->layout.type == FAT32 && (volume->infoFlags & FA_INFO_UPDATE) != 0) {
            volume->infoFlags |= FA_INFO_VALID;
            FaTableWriteInfo(volume);
        } else {
            volume->infoFlags &= ~FA_INFO_VALID;
            if (volume->layout.type != FAT32) {
                volume->infoFlags &= ~(FA_INFO_KEEP_COUNT | FA_INFO_UPDATE);
            }
            error = FaTableCountFree(volume, &freeClusters);
            if (error != 0) {
                return error;
            }
        }
        return 0;
    } else {
        error = FaTableClear(volume);
        if (error != 0) {
            return error;
        }
        error = FaVolumeMakeRoot(volume);
        if (error != 0) {
            return error;
        }
        if (volume->layout.type != FAT32) {
            volume->infoFlags &= ~(FA_INFO_KEEP_COUNT | FA_INFO_UPDATE);
        }
        if (volume->layout.type == FAT32 && (volume->infoFlags & FA_INFO_UPDATE) != 0) {
            error = FaTableWriteInfo(volume);
            if (error != 0) {
                return error;
            }
        }
    }
    return 0;
}

// The name of the volume is an entry of the root

s32 FaVolumeDoSetName(FaVolume* volume, const s8* name) {
    FaChain chain;
    FaHint hint;
    FaEntry root;
    FaEntry entry;
    FaString pattern;
    u32 skippedEntries;
    u32 position;
    u32 nextSectors[2];
    s32 error;
    error = FaEntryGetRoot(volume, &root);
    if (error != 0) {
        return error;
    }
    FaChainInit(&chain, &hint, volume, &root.startCluster);
    FaStringInit(&pattern, (const s8*)"*", FA_ENCODING_NARROW);
    FaStringSetMark(&pattern, NULL);
    error = FaEntryFindPosition(&chain, &entry, 0, &pattern, FA_ATTRIBUTE_VOLUME, 0, &skippedEntries, &position);
    if (error != 0 && error != FA_ERROR_NOT_FOUND) {
        return error;
    } else {
        if (position != FA_MAX_ENTRIES) {
            if (entry.startCluster == FA_CLUSTER_ROOT) {
                entry.startCluster = 0;
            }
        } else {
            FaStringInit(&pattern, (const s8*)"", FA_ENCODING_NARROW);
            FaStringSetMark(&pattern, NULL);
            error = FaEntryAllocate(&entry, 1, &chain, nextSectors, &pattern);
            if (error != 0) {
                return error;
            }
            entry.longName[0] = 0;
            entry.startCluster = 0;
            entry.fileSize = 0;
            entry.volume = volume;
            entry.lowerCaseFlags = 0;
            entry.attributes = FA_ATTRIBUTE_VOLUME;
            entry.pathLength = 3;
            entry.createDate = 0;
            entry.createTime = 0;
            entry.accessDate = 0;
            entry.createTimeMs = 0;
        }
        FaCopy(entry.shortName, name, 12);
        FaGetEntryTime(&entry.writeDate, &entry.writeTime);
        return FaEntryUpdate(&entry, FALSE);
    }
    return error;
}

s32 FaVolumeDoGetName(FaVolume* volume, PF_VOL_INF* info) {
    FaChain chain;
    FaHint hint;
    FaEntry root;
    FaEntry entry;
    FaString pattern;
    u32 skippedEntries;
    u32 position;
    s32 error;
    error = FaEntryGetRoot(volume, &root);
    if (error != 0) {
        return error;
    }
    FaChainInit(&chain, &hint, volume, &root.startCluster);
    FaStringInit(&pattern, (const s8*)"*", FA_ENCODING_NARROW);
    FaStringSetMark(&pattern, (const s8*)"*");
    error = FaEntryFindPosition(&chain, &entry, 0, &pattern, FA_ATTRIBUTE_VOLUME, 0, &skippedEntries, &position);
    if (error != 0 && error != FA_ERROR_NOT_FOUND) {
        return error;
    } else {
        if (position != FA_MAX_ENTRIES) {
            info->writeDate = entry.writeDate;
            info->writeTime = entry.writeTime;
            info->attributes = entry.attributes;
            FaStrCopy(info->name, entry.shortName);
        } else {
            info->writeDate = 0;
            info->writeTime = 0;
            info->attributes = FA_ATTRIBUTE_VOLUME;
            FaVolumeGetLabel((u8*)info->name, volume);
        }
        return 0;
    }
    return error;
}

s32 FaVolumeDoRemoveName(FaVolume* volume) {
    FaChain chain;
    FaHint hint;
    FaEntry root;
    FaEntry entry;
    FaString pattern;
    u32 skippedEntries;
    u32 position;
    u32 doneSize;
    u8 mark[1] = {FA_ENTRY_DELETED};
    s32 error;
    error = FaEntryGetRoot(volume, &root);
    if (error != 0) {
        return error;
    }
    FaChainInit(&chain, &hint, volume, &root.startCluster);
    FaStringInit(&pattern, (const s8*)"*", FA_ENCODING_NARROW);
    FaStringSetMark(&pattern, (const s8*)"*");
    error = FaEntryFindPosition(&chain, &entry, 0, &pattern, FA_ATTRIBUTE_VOLUME, 0, &skippedEntries, &position);
    if (error != 0 && error != FA_ERROR_NOT_FOUND) {
        return error;
    } else {
        if (position != FA_MAX_ENTRIES) {
            error = FaSectorWriteData(volume, mark, entry.sector, entry.offset, 1, &doneSize, FALSE);
            if (error != 0) {
                return error;
            }
            if (doneSize != 1) {
                return FA_ERROR_IO;
            }
        }
        return 0;
    }
    return error;
}

s32 FaVolumeSetInit(u32 config, void* param) {
    s32 index;
    u32 i;
    if ((config & FA_CONFIG_ANY_CHARACTER) != 0) {
        gFaVolumeSet.config |= FA_CONFIG_ANY_CHARACTER;
    } else {
        gFaVolumeSet.config &= ~FA_CONFIG_ANY_CHARACTER;
    }
    for (i = 0; i < FA_MAX_CONTEXTS; i++) {
        gFaVolumeSet.currentVolumes[i].volume = &gFaVolumeSet.volumes[0];
    }
    gFaVolumeSet.currentVolumes[0].isUsed |= 1;
    gFaVolumeSet.attachedDrives = 0;
    gFaVolumeSet.mountedVolumes = 0;
    if ((config & FA_CONFIG_ANY_CHARACTER) != 0) {
        gFaVolumeSet.config |= FA_CONFIG_ANY_CHARACTER;
    } else {
        gFaVolumeSet.config &= ~FA_CONFIG_ANY_CHARACTER;
    }
    gFaVolumeSet.param = param;
    gFaVolumeSet.lastError = 0;
    gFaVolumeSet.driverError = 0;
    gFaVolumeSet.setting = FA_ENCODING_NARROW;
    gFaVolumeSet.charCode.toUnicode = &FaCp932ToUnicode;
    gFaVolumeSet.charCode.fromUnicode = &FaCp932FromUnicode;
    gFaVolumeSet.charCode.getWidth = &FaCp932GetWidth;
    gFaVolumeSet.charCode.isWide = &FaCp932IsWide;
    gFaVolumeSet.charCode.getUnicodeWidth = &FaCp932GetUnicodeWidth;
    gFaVolumeSet.charCode.isUnicodeWide = &FaCp932IsUnicodeWide;
    for (index = 0; index < FA_MAX_DISKS; index++) {
        FaFill(&gFaVolumeSet.volumes[index], 0, sizeof(FaVolume));
    }
    FaFileLockInit();
    return 0;
}

s32 FaVolumeCheckRead(FaVolume* volume) {
    s32 error;
    error = CheckMedia(volume);
    if (error != 0) {
        return error;
    }
    if ((volume->flags & FA_VOLUME_MOUNTED) != 0) {
        return 0;
    } else {
        return FA_ERROR_NO_ACCESS;
    }
}

s32 FaVolumeCheckWrite(FaVolume* volume) {
    s32 error;
    error = CheckMedia(volume);
    if (error != 0) {
        return error;
    }
    if ((volume->flags & FA_VOLUME_MOUNTED) == 0) {
        return FA_ERROR_NO_ACCESS;
    } else if ((volume->flags & FA_VOLUME_PROTECTED) != 0) {
        return FA_ERROR_PROTECTED;
    } else {
        return 0;
    }
}

s32 FaVolumeIsCurrentDir(FaVolume* volume, u32 cluster) {
    s32 result = 0;
    s32 context;
    u32 i;
    if ((volume->flags & FA_VOLUME_MOUNTED) == 0) {
        return FA_ERROR_NO_ACCESS;
    }
    FaSystemGetContext(&context);
    for (i = 1; i < FA_MAX_CONTEXTS; i++) {
        if ((volume->currentDirs[i].isUsed & 1) != 0 && volume->currentDirs[i].context == context) {
            break;
        }
    }
    if (i == FA_MAX_CONTEXTS) {
        i = 0;
    }
    if (cluster == volume->currentDirs[i].entry.startCluster) {
        result = -1;
    }
    return result;
}

// Only the threads that are registered have their own current directory and volume. The first one is of the others.

s32 FaVolumeSetCurrentDir(FaVolume* volume, FaEntry* entry) {
    s32 context;
    u32 i;
    if ((volume->flags & FA_VOLUME_MOUNTED) == 0) {
        return FA_ERROR_NO_ACCESS;
    }
    FaSystemGetContext(&context);
    for (i = 1; i < FA_MAX_CONTEXTS; i++) {
        if ((volume->currentDirs[i].isUsed & 1) != 0 && volume->currentDirs[i].context == context) {
            volume->currentDirs[i].entry = *entry;
            break;
        }
    }
    if (i == FA_MAX_CONTEXTS) {
        if (IsContextRegistered(context)) {
            for (i = 1; i < FA_MAX_CONTEXTS; i++) {
                if ((volume->currentDirs[i].isUsed & 1) == 0) {
                    volume->currentDirs[i].isUsed |= 1;
                    volume->currentDirs[i].context = context;
                    volume->currentDirs[i].entry = *entry;
                    break;
                }
            }
        }
    }
    volume->currentDirs[0].entry = *entry;
    return 0;
}

s32 FaVolumeGetCurrentDir(FaVolume* volume, FaEntry* entry) {
    s32 context;
    u32 i;
    if ((volume->flags & FA_VOLUME_MOUNTED) == 0) {
        return FA_ERROR_NO_ACCESS;
    }
    FaSystemGetContext(&context);
    for (i = 1; i < FA_MAX_CONTEXTS; i++) {
        if ((volume->currentDirs[i].isUsed & 1) != 0 && volume->currentDirs[i].context == context) {
            *entry = volume->currentDirs[i].entry;
            break;
        }
    }
    if (i == FA_MAX_CONTEXTS) {
        if (IsContextRegistered(context)) {
            for (i = 1; i < FA_MAX_CONTEXTS; i++) {
                if ((volume->currentDirs[i].isUsed & 1) == 0) {
                    volume->currentDirs[i].isUsed |= 1;
                    volume->currentDirs[i].context = context;
                    *entry = volume->currentDirs[i].entry;
                    break;
                }
            }
        } else {
            *entry = volume->currentDirs[0].entry;
        }
    }
    return 0;
}

void FaVolumeSetCurrent(FaVolume* volume) {
    s32 context;
    u32 i;
    FaSystemGetContext(&context);
    for (i = 1; i < FA_MAX_CONTEXTS; i++) {
        if ((gFaVolumeSet.currentVolumes[i].isUsed & 1) != 0 && gFaVolumeSet.currentVolumes[i].context == context) {
            gFaVolumeSet.currentVolumes[i].volume = volume;
            break;
        }
    }
    if (i == FA_MAX_CONTEXTS) {
        if (IsContextRegistered(context)) {
            for (i = 1; i < FA_MAX_CONTEXTS; i++) {
                if ((gFaVolumeSet.currentVolumes[i].isUsed & 1) == 0) {
                    gFaVolumeSet.currentVolumes[i].isUsed |= 1;
                    gFaVolumeSet.currentVolumes[i].context = context;
                    gFaVolumeSet.currentVolumes[i].volume = volume;
                    break;
                }
            }
        }
    }
    gFaVolumeSet.currentVolumes[0].volume = volume;
}

FaVolume* FaVolumeGetCurrent(void) {
    FaVolume* volume = NULL;
    s32 context;
    u32 i;
    FaSystemGetContext(&context);
    for (i = 1; i < FA_MAX_CONTEXTS; i++) {
        if ((gFaVolumeSet.currentVolumes[i].isUsed & 1) != 0 && gFaVolumeSet.currentVolumes[i].context == context) {
            volume = gFaVolumeSet.currentVolumes[i].volume;
            break;
        }
    }
    if (i == FA_MAX_CONTEXTS) {
        if (IsContextRegistered(context)) {
            for (i = 1; i < FA_MAX_CONTEXTS; i++) {
                if ((gFaVolumeSet.currentVolumes[i].isUsed & 1) == 0) {
                    gFaVolumeSet.currentVolumes[i].isUsed |= 1;
                    gFaVolumeSet.currentVolumes[i].context = context;
                    volume = gFaVolumeSet.currentVolumes[i].volume;
                    break;
                }
            }
        } else {
            volume = gFaVolumeSet.currentVolumes[0].volume;
        }
    }
    return volume;
}

FaVolume* FaVolumeFromLetter(s8 letter) {
    s16 index;
    index = FaToUpper(letter) - 'A';
    if (index < 0 || FA_MAX_DISKS <= index) {
        return NULL;
    } else {
        return &gFaVolumeSet.volumes[index];
    }
}

int PFVOL_derrnum(s8 drive) {
    return FaVolumeFromLetter(drive)->driverError;
}

int PFVOL_errnum(void) {
    return gFaVolumeSet.lastError;
}

s32 FaVolumeSetName(s8 drive, FaString* name) {
    FaVolume* volume;
    u32 size;
    s32 error;
    s8 upperName[12];
    volume = FaVolumeFromLetter(drive);
    size = FaStringGetSize(name);
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    FaStringToUpper(name, 11, upperName);
    if (size < 11) {
        upperName[size] = 0;
    }
    error = FaVolumeDoSetName(volume, upperName);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    error = FaCacheFlushTable(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
    } else {
        error = FaCacheFlushOwner(volume, NULL);
        if (error != 0) {
            SET_ERROR(volume, error);
        }
    }
    if (!error) {
        error = FaVolumeWriteLabel(volume, upperName);
        if (error != 0) {
            SET_ERROR(volume, error);
            return error;
        }
    }
    return error;
}

int PFVOL_getvol(s8 drive, PF_VOL_INF* info) {
    FaVolume* volume;
    s32 error;
    volume = FaVolumeFromLetter(drive);
    if (FaCompare(volume->label, (const s8*)"NO NAME    ", 11) == 0) {
        SET_ERROR(volume, FA_ERROR_NOT_FOUND);
        return FA_ERROR_NOT_FOUND;
    }
    error = FaVolumeCheckRead(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    error = FaVolumeDoGetName(volume, info);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    return 0;
}

int PFVOL_rmvvol(char drive) {
    FaVolume* volume = FaVolumeFromLetter(drive);
    s32 error;
    if (FaCompare(volume->label, (const s8*)"NO NAME    ", 11) == 0) {
        SET_ERROR(volume, FA_ERROR_NOT_FOUND);
        return FA_ERROR_NOT_FOUND;
    }
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    error = FaVolumeWriteLabel(volume, (const s8*)"NO NAME    ");
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    error = FaVolumeDoRemoveName(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    error = FaCacheFlushOwner(volume, NULL);
    if (error != 0) {
        SET_ERROR(volume, error);
    }
    return error;
}

int PFVOL_getdev(s8 drive, PF_DEV_INF* info) {
    FaVolume* volume;
    s32 error;
    volume = FaVolumeFromLetter(drive);
    error = FaVolumeCheckRead(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    info->sectorSize = volume->layout.sectorSize;
    info->clusterSectors = volume->layout.clusterSectors;
    info->clusters = volume->layout.clusters;
    error = FaTableCountFree(volume, &info->freeClusters);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    return 0;
}

int PFVOL_buffering(s8 drive, u8 mode) {
    FaVolume* volume;
    s32 error;
    volume = FaVolumeFromLetter(drive);
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    if ((mode & FA_CACHE_WRITE_TABLE_THROUGH) && !(volume->cache.mode & FA_CACHE_WRITE_THROUGH)) {
        error = FaCacheFlushTable(volume);
        if (error != 0) {
            SET_ERROR(volume, error);
            return error;
        }
    }
    if (mode & FA_CACHE_WRITE_THROUGH) {
        error = FaCacheStartWriteThrough(volume);
        if (error != 0) {
            SET_ERROR(volume, error);
            return error;
        }
    } else {
        error = FaCacheStopWriteThrough(volume);
        if (error != 0) {
            SET_ERROR(volume, error);
            return error;
        }
    }
    if (mode & FA_CACHE_OWNERS) {
        volume->cache.mode |= FA_CACHE_OWNERS;
    } else {
        volume->cache.mode &= ~FA_CACHE_OWNERS;
    }
    if (mode & FA_CACHE_WRITE_TABLE_THROUGH) {
        volume->cache.mode |= FA_CACHE_WRITE_TABLE_THROUGH;
    } else {
        volume->cache.mode &= ~FA_CACHE_WRITE_TABLE_THROUGH;
    }
    return 0;
}

s32 FaVolumeAttach(FADrvTbl* drive, const char* nandPath, u32 nandSize) {
    s32 index;
    FaVolume* volume;
    s32 error;
    if (!drive->cache->fatBufferSize) {
        drive->cache->fatBufferSize = 1;
    }
    if (!drive->cache->dataBufferSize) {
        drive->cache->dataBufferSize = 1;
    }
    drive->status = 0;
    drive->drive = 0;
    if (nandPath && FaNandRegisterFile((const s8*)nandPath, nandSize)) {
        gFaVolumeSet.lastError = FA_ERROR_IO;
        return FA_ERROR_IO;
    }
    for (index = 0; index < FA_MAX_DISKS; index++) {
        volume = &gFaVolumeSet.volumes[index];
        if ((volume->flags & FA_VOLUME_ATTACHED) == 0) {
            break;
        }
    }
    if (index < 0 || FA_MAX_DISKS <= index || gFaVolumeSet.attachedDrives < 0 ||
        FA_MAX_DISKS <= gFaVolumeSet.attachedDrives) {
        gFaVolumeSet.lastError = FA_ERROR_NO_DRIVE;
        return FA_ERROR_NO_DRIVE;
    } else {
        error = InitVolume(volume, drive, index);
        if (error != 0) {
            gFaVolumeSet.lastError = error;
            return error;
        }
        volume->flags |= FA_VOLUME_ATTACHED;
        drive->status |= DRIVE_ATTACHED;
        volume->letter = index + 'A';
        drive->drive = index + 'A';
        gFaVolumeSet.attachedDrives++;
        if (FaVolumeIsInserted(volume)) {
            drive->status |= DRIVE_INSERTED;
            error = Mount(volume);
            if (error != 0) {
                SET_ERROR(volume, error);
                return 0;
            }
            drive->status |= DRIVE_MOUNTED;
        }
        return 0;
    }
}

int PFVOL_detach(s8 drive) {
    FaVolume* volume = FaVolumeFromLetter(drive);
    s32 error;
    if ((volume->flags & FA_VOLUME_MOUNTED) != 0) {
        SET_ERROR(volume, FA_ERROR_PARAM);
        return FA_ERROR_PARAM;
    }
    if ((volume->flags & FA_VOLUME_ATTACHED) == 0) {
        SET_ERROR(volume, FA_ERROR_PARAM);
        return FA_ERROR_PARAM;
    }
    error = FinalizeVolume(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    volume->flags &= ~FA_VOLUME_ATTACHED;
    gFaVolumeSet.attachedDrives--;
    return 0;
}

int PFVOL_format(s8 drive, u8* param) {
    FaVolume* volume;
    s32 error;
    u32 wantsMount;
    wantsMount = FALSE;
    volume = FaVolumeFromLetter(drive);
    if ((volume->flags & FA_VOLUME_ATTACHED) == 0) {
        SET_ERROR(volume, FA_ERROR_PARAM);
        return FA_ERROR_PARAM;
    }
    if (!FaVolumeIsInserted(volume)) {
        SET_ERROR(volume, FA_ERROR_NO_ACCESS);
        return FA_ERROR_NO_ACCESS;
    }
    if (FaVolumeWantsMount(volume)) {
        FaVolumeClearWantsMount(volume);
        wantsMount = TRUE;
    }
    error = CheckMedia(volume);
    if (error != 0) {
        if (wantsMount) {
            volume->flags |= FA_VOLUME_WANTS_MOUNT;
        }
        SET_ERROR(volume, error);
        return error;
    }
    if (volume->openFiles != 0) {
        FaFileFinalizeAll(volume);
        FaCacheFree(volume);
    }
    if (volume->openDirs != 0) {
        FaDirFinalizeAll(volume);
    }
    error = FaVolumeDoFormat(volume, param);
    if (error != 0) {
        if (wantsMount) {
            volume->flags |= FA_VOLUME_WANTS_MOUNT;
        }
        SET_ERROR(volume, error);
        return error;
    }
    volume->infoFlags |= FA_INFO_VALID;
    if (volume->layout.type == FAT32) {
        volume->freeClusters = volume->layout.clusters - 1;
    } else {
        volume->freeClusters = volume->layout.clusters;
    }
    return 0;
}

int PFVOL_mount(char drive) {
    FaVolume* volume;
    s32 error;
    volume = FaVolumeFromLetter(drive);
    error = CheckMedia(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    if (!FaVolumeIsInserted(volume)) {
        SET_ERROR(volume, FA_ERROR_NO_ACCESS);
        return FA_ERROR_NO_ACCESS;
    }
    if ((volume->flags & FA_VOLUME_MOUNTED) != 0) {
        return 0;
    }
    error = Mount(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    return 0;
}

// Gives 1 for an error when it is forced
int PFVOL_unmount(char drive, u32 isForced) {
    FaVolume* volume;
    s32 error;
    s32 result;
    result = 0;
    volume = FaVolumeFromLetter(drive);
    if ((volume->flags & FA_VOLUME_ATTACHED) == 0) {
        gFaVolumeSet.lastError = FA_ERROR_PARAM;
        return FA_ERROR_PARAM;
    }
    FaVolumeClearWantsMount(volume);
    error = CheckMedia(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    if ((volume->flags & FA_VOLUME_MOUNTED) == 0) {
        return 0;
    }
    if (volume->openFiles != 0 || volume->openDirs != 0) {
        result = 1;
        SET_ERROR(volume, FA_ERROR_IS_OPEN);
        if ((isForced & 1) == 0) {
            return FA_ERROR_IS_OPEN;
        }
    }
    error = FaVolumeDoUnmount(volume, isForced);
    if (error != 0 && result == 0) {
        SET_ERROR(volume, error);
        result = 1;
        if ((isForced & 1) == 0) {
            result = error;
        }
    }
    return result;
}

int PFVOL_setupfsi(char drive, u16 flags) {
    FaVolume* volume = FaVolumeFromLetter(drive);
    s32 error;
    u32 freeClusters;
    error = FaVolumeCheckRead(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    if (volume->layout.type != FAT32) {
        SET_ERROR(volume, FA_ERROR_NOT_FAT32);
        return FA_ERROR_NOT_FAT32;
    }
    if ((flags & SETUP_KEEP_COUNT) == SETUP_KEEP_COUNT) {
        volume->infoFlags |= FA_INFO_KEEP_COUNT | FA_INFO_VALID;
    } else if ((flags & SETUP_COUNT_AGAIN) == SETUP_COUNT_AGAIN) {
        volume->infoFlags &= ~FA_INFO_KEEP_COUNT;
    }
    if ((flags & SETUP_UPDATE) == SETUP_UPDATE) {
        volume->infoFlags |= FA_INFO_UPDATE;
        if ((volume->infoFlags & FA_INFO_VALID) == 0) {
            FaTableCountFree(volume, &freeClusters);
        }
    } else if ((flags & SETUP_NO_UPDATE) == SETUP_NO_UPDATE) {
        volume->infoFlags &= ~FA_INFO_UPDATE;
    }
    return 0;
}

int PFVOL_setclstlink(char drive, u32 mode, PF_CLUSTER_LINK* link) {
    FaVolume* volume = FaVolumeFromLetter(drive);
    s32 error;
    if (volume->openFiles != 0) {
        SET_ERROR(volume, FA_ERROR_IS_OPEN);
        return FA_ERROR_IS_OPEN;
    }
    error = FaVolumeCheckRead(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    if (mode == 1) {
        if (link->clusters == NULL) {
            SET_ERROR(volume, FA_ERROR_PARAM);
            return FA_ERROR_PARAM;
        }
        volume->clusterTable.flags |= 1;
        volume->clusterTable.clusters = link->clusters;
        FaFill(link->clusters, 0, link->count * sizeof(FaClusterTable));
        volume->clusterTable.interval = link->interval;
        volume->clusterTable.maxCount = link->count;
    } else {
        volume->clusterTable.flags &= ~1;
        volume->clusterTable.clusters = NULL;
        volume->clusterTable.interval = 0;
        volume->clusterTable.maxCount = 0;
    }
    return error;
}

int PFVOL_sync(char drive, u32 mode) {
    FaVolume* volume = FaVolumeFromLetter(drive);
    s32 error;
    u16 i;
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    error = FaCacheFlushTable(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    for (i = 0; i < FA_MAX_OPEN_FILES; i++) {
        if ((volume->fileHandles[i].flags & FA_FILE_USED) != 0) {
            error = FaEntryUpdate(&volume->fileHandles[i].file->entry, TRUE);
            if (error != 0) {
                SET_ERROR(volume, error);
                return error;
            }
        }
    }
    error = FaCacheFlushData(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    if (mode == 1) {
        FaCacheFree(volume);
    }
    return error;
}

int PFVOL_settailbuf(char drive, u32 size, PF_TAIL_BUF* buf) {
    FaVolume* volume = FaVolumeFromLetter(drive);
    s32 error = FaVolumeCheckRead(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    volume->tailBits.size = size;
    volume->tailBits.bits = (u32*)buf;
    return error;
}

// For the drive -1 it is the configuration of the library
int PFVOL_setvolcfg(char drive, PF_VOL_CFG* cfg) {
    FaVolume* volume;
    if (drive == -1) {
        if ((cfg->flags & FA_CONFIG_ANY_CHARACTER) != 0) {
            gFaVolumeSet.config |= FA_CONFIG_ANY_CHARACTER;
        } else if ((cfg->flags & CONFIG_KNOWN_CHARACTERS) != 0) {
            gFaVolumeSet.config &= ~FA_CONFIG_ANY_CHARACTER;
        }
    } else {
        volume = FaVolumeFromLetter(drive);
        if (cfg->tableBufferSize == 0) {
            cfg->tableBufferSize = 1;
        }
        if (cfg->dataBufferSize == 0) {
            cfg->dataBufferSize = 1;
        }
        CheckMedia(volume);
        if (volume->openFiles != 0 || volume->openDirs != 0) {
            SET_ERROR(volume, FA_ERROR_IS_OPEN);
            return FA_ERROR_IS_OPEN;
        }
        if ((cfg->flags & 1) != 0 || (cfg->flags & 2) != 0) {
            FaCacheFlush(volume);
            FaCacheFree(volume);
            if ((cfg->flags & 1) != 0 && cfg->tableBufferSize != volume->cache.tableBufferSize) {
                FaCacheSetTableBufferSize(volume, cfg->tableBufferSize);
                cfg->flags &= ~1;
            }
            if ((cfg->flags & 2) != 0 && cfg->dataBufferSize != volume->cache.dataBufferSize) {
                FaCacheSetDataBufferSize(volume, cfg->dataBufferSize);
                cfg->flags &= ~2;
            }
            FaCacheInit(volume);
        }
        if ((cfg->fileFlags & 1) != 0) {
            volume->fileConfig |= 1;
        } else if ((cfg->fileFlags & 2) != 0) {
            volume->fileConfig &= ~1;
        }
    }
    return 0;
}

int PFVOL_getvolcfg(s8 drive, PF_VOL_CFG* cfg) {
    FaVolume* volume;
    if (drive == -1) {
        cfg->flags = gFaVolumeSet.config;
        if ((gFaVolumeSet.config & FA_CONFIG_ANY_CHARACTER) == 0) {
            cfg->flags |= CONFIG_KNOWN_CHARACTERS;
        }
        cfg->fileFlags = 0;
        cfg->tableBufferSize = 0;
        cfg->dataBufferSize = 0;
    } else {
        volume = FaVolumeFromLetter(drive);
        CheckMedia(volume);
        cfg->flags = 0;
        cfg->fileFlags = volume->fileConfig;
        if ((volume->fileConfig & 1) != 1) {
            cfg->fileFlags |= 2;
        }
        cfg->tableBufferSize = volume->cache.tableBufferSize;
        cfg->dataBufferSize = volume->cache.dataBufferSize;
    }
    return 0;
}

int PFVOL_setcode(PF_CHARCODE* code) {
    if (gFaVolumeSet.mountedVolumes > 0) {
        gFaVolumeSet.lastError = FA_ERROR_MOUNTED;
        return FA_ERROR_MOUNTED;
    }
    gFaVolumeSet.charCode.toUnicode = code->toUnicode;
    gFaVolumeSet.charCode.fromUnicode = code->fromUnicode;
    gFaVolumeSet.charCode.getWidth = code->getWidth;
    gFaVolumeSet.charCode.isWide = code->isWide;
    gFaVolumeSet.charCode.getUnicodeWidth = code->getUnicodeWidth;
    gFaVolumeSet.charCode.isUnicodeWide = code->isUnicodeWide;
    return 0;
}

int PFVOL_regctx(void) {
    s32 context;
    s32 error = FaSystemGetContext(&context);
    u32 i;
    s32 unused;
    if (error != 0) {
        gFaVolumeSet.lastError = FA_ERROR_INTERNAL;
        return FA_ERROR_INTERNAL;
    }
    unused = 0;
    for (i = 1; i < FA_MAX_CONTEXTS; i++) {
        if ((gFaVolumeSet.contexts[i].isUsed & 1) != 0 && gFaVolumeSet.contexts[i].id == context) {
            break;
        }
        if ((gFaVolumeSet.contexts[i].isUsed & 1) == 0 && unused == 0) {
            unused = i;
        }
    }
    if (i == FA_MAX_CONTEXTS) {
        if (unused != 0) {
            gFaVolumeSet.contexts[unused].isUsed = 1;
            gFaVolumeSet.contexts[unused].id = context;
        } else {
            gFaVolumeSet.lastError = FA_ERROR_INTERNAL;
            error = FA_ERROR_INTERNAL;
        }
    }
    return error;
}

int PFVOL_unregctx(void) {
    s32 context;
    s32 error = FaSystemGetContext(&context);
    u32 i;
    u32 j;
    u32 volume;
    if (error != 0) {
        gFaVolumeSet.lastError = FA_ERROR_INTERNAL;
        return FA_ERROR_INTERNAL;
    }
    for (i = 1; i < FA_MAX_CONTEXTS; i++) {
        if ((gFaVolumeSet.contexts[i].isUsed & 1) != 0 && gFaVolumeSet.contexts[i].id == context) {
            gFaVolumeSet.contexts[i].isUsed &= ~1;
            for (j = 1; j < FA_MAX_CONTEXTS; j++) {
                if ((gFaVolumeSet.currentVolumes[j].isUsed & 1) != 0 &&
                    gFaVolumeSet.currentVolumes[j].context == context) {
                    gFaVolumeSet.currentVolumes[j].isUsed &= ~1;
                    break;
                }
            }
            for (volume = 0; volume < FA_MAX_DISKS; volume++) {
                for (j = 1; j < FA_MAX_CONTEXTS; j++) {
                    if ((gFaVolumeSet.volumes[volume].currentDirs[j].isUsed & 1) != 0 &&
                        gFaVolumeSet.volumes[volume].currentDirs[j].context == context) {
                        gFaVolumeSet.volumes[volume].currentDirs[j].isUsed &= ~1;
                        break;
                    }
                }
            }
            break;
        }
    }
    if (i == FA_MAX_CONTEXTS) {
        gFaVolumeSet.lastError = FA_ERROR_INTERNAL;
        error = FA_ERROR_INTERNAL;
    }
    return error;
}

int PFVOL_setencode(u32 mode) {
    gFaVolumeSet.setting = (gFaVolumeSet.setting & ~FA_ENCODING_MASK) | mode;
    return 0;
}
