#include "revolution/fa_internal.h"

#define MAX_PATH_LENGTH 259

#define SET_ERROR(volume, error) ((volume)->lastError = gFaVolumeSet.lastError = (error))
#define SET_FILE_ERROR(handle, error)                                                                                  \
    ((handle)->lastError = (handle)->file->chain.volume->lastError = gFaVolumeSet.lastError = (error))

static FaVolume* GetVolume(PF_FILE* file) {
    if (file == NULL) {
        return NULL;
    }
    return file->file->entry.volume;
}

static void UpdateCursor(PF_FILE* file) {
    FaVolume* volume = GetVolume(file);
    file->cursor.sectorIndex = file->cursor.position >> volume->layout.sectorShift;
    file->cursor.sectorOffset = file->cursor.position & (volume->layout.sectorSize - 1);
}

static void SetPosition(PF_FILE* file, u32 position) {
    file->cursor.position = position;
    UpdateCursor(file);
}

static u32 AdvanceAfterWrite(PF_FILE* file, u32 size, u32 sector) {
    u32 result = TRUE;
    FaVolume* volume = GetVolume(file);
    u32 lastSector = sector + ((file->cursor.sectorOffset + size) >> volume->layout.sectorShift);
    if (((volume->layout.sectorSize - 1) & (file->cursor.sectorOffset + size)) != 0) {
        file->cursor.sector = sector + ((file->cursor.sectorOffset + size) >> volume->layout.sectorShift);
    } else {
        file->cursor.sector = FA_UNKNOWN;
    }
    file->cursor.position += size;
    if (file->cursor.position > file->file->entry.fileSize) {
        file->file->entry.fileSize = file->cursor.position;
    }
    UpdateCursor(file);
    FaFileSaveLastAccess(file, lastSector);
    return result;
}

static void InitCursor(PF_FILE* file) {
    file->cursor.sector = FA_UNKNOWN;
    SetPosition(file, 0);
}

static u32 IsAtEnd(PF_FILE* file) {
    if (file->cursor.position >= file->file->entry.fileSize) {
        return TRUE;
    }
    return FALSE;
}

static void InitFile(FaFile* file, FaEntry* entry) {
    file->flags = FA_FILE_USED | FA_FILE_OPEN;
    file->handles = 0;
    file->entry = *entry;
    file->lock.mode = 0;
    file->lock.count = 0;
    file->lock.waitCount = 0;
    file->lock.owner = NULL;
    file->lock.semaphore = NULL;
    FaChainInit(&file->chain, NULL, entry->volume, &file->entry.startCluster);
}

static void FinalizeFile(FaFile* file) {
    file->flags = 0;
    FaChainFinalize(&file->chain);
}

static void InitHandle(PF_FILE* file, s32 mode) {
    file->flags = FA_FILE_USED;
    file->mode = mode;
    file->lastError = 0;
    file->lockCount = 0;
    FaHintInit(&file->hint);
    InitCursor(file);
}

static void FinalizeHandle(PF_FILE* file) {
    file->flags &= ~FA_FILE_USED;
}

static PF_FILE* GetFreeHandle(FaVolume* volume) {
    s32 i;
    for (i = 0; i < FA_MAX_OPEN_FILES; i++) {
        if ((volume->fileHandles[i].flags & FA_FILE_USED) == 0) {
            return &volume->fileHandles[i];
        }
    }
    return NULL;
}

static s32 FreeHandle(PF_FILE* file) {
    file->flags &= ~FA_FILE_USED;
    return 0;
}

static void MakeEmpty(FaChain* chain, FaEntry* entry) {
    if (entry->startCluster >= 2 && entry->startCluster != FA_UNKNOWN && entry->fileSize != 0) {
        FaChainFree(chain, entry->startCluster, FA_UNKNOWN, entry->fileSize);
    }
    entry->startCluster = 0;
    entry->fileSize = 0;
    FaGetEntryTime(&entry->writeDate, &entry->writeTime);
    entry->accessDate = entry->writeDate;
}

static s32 DoAdjust(PF_FILE* file) {
    s32 error;
    if ((file->mode & FA_OPEN_UPDATE) == 0 && (file->mode & FA_OPEN_READ) != 0) {
        return FA_ERROR_PARAM;
    }
    if ((file->file->lock.mode & FA_LOCK_MASK) != 0 &&
        ((file->file->lock.mode & FA_LOCK_SHARED) != 0 ||
         ((file->file->lock.mode & FA_LOCK_EXCLUSIVE) != 0 && file->lockCount == 0))) {
        return FA_ERROR_LOCKED;
    }
    error = FaFileFreeUnused(file);
    if (error != 0) {
        return error;
    }
    return 0;
}

// Gives FALSE at the end of the file
static u32 AdvanceAfterRead(PF_FILE* file, u32 size, u32 sector) {
    u32 result;
    FaVolume* volume;
    u32 lastSector;
    result = TRUE;
    volume = GetVolume(file);
    lastSector = sector + ((file->cursor.sectorOffset + size) >> volume->layout.sectorShift);
    if (file->cursor.position + size < file->file->entry.fileSize) {
        if (((volume->layout.sectorSize - 1) & (file->cursor.sectorOffset + size)) != 0) {
            file->cursor.sector = lastSector;
        } else {
            file->cursor.sector = FA_UNKNOWN;
        }
        file->cursor.position += size;
    } else if (file->file->entry.fileSize == 0) {
        file->cursor.sector = FA_UNKNOWN;
        file->cursor.position = 0;
        if (size != 0) {
            result = FALSE;
        }
    } else {
        file->cursor.sector = FA_UNKNOWN;
        file->cursor.position = file->file->entry.fileSize;
        result = FALSE;
    }
    UpdateCursor(file);
    FaFileSaveLastAccess(file, lastSector);
    return result;
}

// A read or a write has three steps: the rest of the current sector, the whole sectors and the start of the last one

static s32 ReadFirst(PF_FILE* file, u8* data, u32 size, u32* doneSize) {
    FaVolume* volume;
    s32 error;
    u32 maxSize;
    u32 sectorDoneSize;
    *doneSize = 0;
    if (file->cursor.sectorOffset == 0) {
        return 0;
    }
    volume = GetVolume(file);
    maxSize = volume->layout.sectorSize - file->cursor.sectorOffset;
    if (size > maxSize) {
        size = maxSize;
    }
    if (file->cursor.position + size > file->file->entry.fileSize) {
        size = file->file->entry.fileSize - file->cursor.position;
        if (size < maxSize) {
            return 0;
        }
    }
    if (file->cursor.sector == FA_UNKNOWN) {
        error = FaChainGetSector(&file->file->chain, file->cursor.sectorIndex, FALSE, &file->cursor.sector);
        if (error != 0) {
            return error;
        }
        if (file->cursor.sector == FA_UNKNOWN) {
            FaCursorMoveToEnd(file);
            return FA_ERROR_NO_SECTOR;
        }
        if (file->cursor.position + size > file->file->entry.fileSize) {
            FaCursorMoveToEnd(file);
            return FA_ERROR_END;
        }
    }
    error = FaSectorReadData(volume, data, file->cursor.sector, file->cursor.sectorOffset, size, &sectorDoneSize, TRUE);
    if (error != 0 && sectorDoneSize == 0) {
        return error;
    }
    *doneSize = sectorDoneSize;
    AdvanceAfterRead(file, sectorDoneSize, file->cursor.sector);
    if (sectorDoneSize != size) {
        return error;
    }
    return 0;
}

static s32 ReadWhole(PF_FILE* file, u8* data, u32 size, u32* doneSize) {
    FaVolume* volume;
    s32 error;
    u32 sectors;
    u32 maxSize;
    u32 sectorDoneSize;
    *doneSize = 0;
    volume = GetVolume(file);
    sectors = 0;
    error = FaChainGetSectors(&file->file->chain, file->cursor.sectorIndex, size, &file->cursor.sector, &sectors);
    if (error != 0) {
        return error;
    }
    if (file->cursor.sector == FA_UNKNOWN) {
        FaCursorMoveToEnd(file);
        return FA_ERROR_NO_SECTOR;
    }
    maxSize = sectors << volume->layout.sectorShift;
    if (size > maxSize) {
        size = maxSize;
    }
    if (file->cursor.position + size > file->file->entry.fileSize) {
        size = file->file->entry.fileSize - file->cursor.position;
        size -= size & (volume->layout.sectorSize - 1);
        if (size < volume->layout.sectorSize) {
            return 0;
        }
    }
    error = FaSectorReadData(volume, data, file->cursor.sector, file->cursor.sectorOffset, size, &sectorDoneSize, TRUE);
    if (error != 0 && sectorDoneSize == 0) {
        return error;
    }
    *doneSize = sectorDoneSize;
    AdvanceAfterRead(file, sectorDoneSize, file->cursor.sector);
    if (sectorDoneSize != size - (size & (volume->layout.sectorSize - 1))) {
        return error;
    }
    return 0;
}

static s32 ReadLast(PF_FILE* file, u8* data, u32 size, u32* doneSize) {
    FaVolume* volume;
    s32 error;
    u32 sectorDoneSize;
    *doneSize = 0;
    volume = GetVolume(file);
    if (size == 0) {
        return 0;
    }
    if (file->cursor.position + size > file->file->entry.fileSize) {
        size = file->file->entry.fileSize - file->cursor.position;
        if (size == 0) {
            return 0;
        }
    }
    if (file->cursor.sector == FA_UNKNOWN) {
        error = FaChainGetSector(&file->file->chain, file->cursor.sectorIndex, FALSE, &file->cursor.sector);
        if (error != 0) {
            return error;
        }
        if (file->cursor.sector == FA_UNKNOWN) {
            FaCursorMoveToEnd(file);
            return FA_ERROR_NO_SECTOR;
        }
        if (file->cursor.position + size > file->file->entry.fileSize) {
            FaCursorMoveToEnd(file);
            return FA_ERROR_END;
        }
    }
    error = FaSectorReadData(volume, data, file->cursor.sector, file->cursor.sectorOffset, size, &sectorDoneSize, TRUE);
    if (error != 0 && sectorDoneSize == 0) {
        return error;
    }
    *doneSize = sectorDoneSize;
    AdvanceAfterRead(file, sectorDoneSize, file->cursor.sector);
    if (sectorDoneSize != size) {
        return error;
    }
    return 0;
}

static s32 Read(PF_FILE* file, u8* data, u32 size, u32* doneSize) {
    s32 error;
    FaVolume* volume;
    u32 stepSize;
    file->file->chain.hint = &file->hint;
    *doneSize = 0;
    volume = GetVolume(file);
    error = ReadFirst(file, data, size, &stepSize);
    *doneSize += stepSize;
    if (error != 0) {
        return error;
    }
    if (stepSize >= size) {
        return 0;
    }
    size -= stepSize;
    volume = GetVolume(file);
    for (; size >= volume->layout.sectorSize; size -= stepSize) {
        error = ReadWhole(file, &data[*doneSize], size, &stepSize);
        *doneSize += stepSize;
        if (error != 0) {
            return error;
        }
        if (stepSize == 0) {
            break;
        }
    }
    error = ReadLast(file, &data[*doneSize], size, &stepSize);
    *doneSize += stepSize;
    if (error != 0) {
        return error;
    }
    return 0;
}

static s32 WriteFirst(PF_FILE* file, u8* data, u32 size, u32* doneSize) {
    FaVolume* volume;
    s32 error;
    u32 maxSize;
    u32 sectorDoneSize;
    *doneSize = 0;
    if (file->cursor.sectorOffset == 0) {
        return 0;
    }
    volume = GetVolume(file);
    maxSize = volume->layout.sectorSize - file->cursor.sectorOffset;
    if (size > maxSize) {
        size = maxSize;
    }
    if (file->cursor.sector == FA_UNKNOWN) {
        error = FaChainGetSector(&file->file->chain, file->cursor.sectorIndex, FALSE, &file->cursor.sector);
        if (error != 0) {
            return error;
        }
        if (file->cursor.sector == FA_UNKNOWN) {
            FaCursorMoveToEnd(file);
            return FA_ERROR_NO_SECTOR;
        }
    }
    error =
        FaSectorWriteData(volume, data, file->cursor.sector, file->cursor.sectorOffset, size, &sectorDoneSize, TRUE);
    if (error != 0 && sectorDoneSize == 0) {
        return error;
    }
    *doneSize = sectorDoneSize;
    AdvanceAfterWrite(file, sectorDoneSize, file->cursor.sector);
    if (sectorDoneSize != size) {
        return error;
    }
    return 0;
}

static s32 WriteWhole(PF_FILE* file, u8* data, u32 size, u32* doneSize) {
    s32 error;
    FaVolume* volume;
    u32 sectors;
    u32 maxSize;
    u32 sectorDoneSize;
    *doneSize = 0;
    sectors = 0;
    error = FaChainGetSectors(&file->file->chain, file->cursor.sectorIndex, size, &file->cursor.sector, &sectors);
    if (error != 0) {
        return error;
    }
    if (file->cursor.sector == FA_UNKNOWN) {
        FaCursorMoveToEnd(file);
        return FA_ERROR_NO_SECTOR;
    }
    volume = GetVolume(file);
    maxSize = sectors << volume->layout.sectorShift;
    if (size > maxSize) {
        size = maxSize;
    }
    error =
        FaSectorWriteData(volume, data, file->cursor.sector, file->cursor.sectorOffset, size, &sectorDoneSize, TRUE);
    if (error != 0 && sectorDoneSize == 0) {
        return error;
    }
    *doneSize = sectorDoneSize;
    AdvanceAfterWrite(file, sectorDoneSize, file->cursor.sector);
    if (sectorDoneSize != size - (size & (volume->layout.sectorSize - 1))) {
        return error;
    }
    return 0;
}

static s32 WriteLast(PF_FILE* file, u8* data, u32 size, u32* doneSize) {
    s32 error;
    FaVolume* volume;
    u32 sectorDoneSize;
    *doneSize = 0;
    if (size == 0) {
        return 0;
    }
    volume = GetVolume(file);
    if (size > volume->layout.sectorSize - file->cursor.sectorOffset || size > volume->layout.sectorSize) {
        return FA_ERROR_INTERNAL;
    }
    if (file->cursor.sector == FA_UNKNOWN) {
        error = FaChainGetSector(&file->file->chain, file->cursor.sectorIndex, FALSE, &file->cursor.sector);
        if (error != 0) {
            return error;
        }
        if (file->cursor.sector == FA_UNKNOWN) {
            FaCursorMoveToEnd(file);
            return FA_ERROR_NO_SECTOR;
        }
    }
    error =
        FaSectorWriteData(volume, data, file->cursor.sector, file->cursor.sectorOffset, size, &sectorDoneSize, TRUE);
    if (error != 0 && sectorDoneSize == 0) {
        return error;
    }
    *doneSize = sectorDoneSize;
    AdvanceAfterWrite(file, sectorDoneSize, file->cursor.sector);
    if (sectorDoneSize != size) {
        return error;
    }
    return 0;
}

static s32 Write(PF_FILE* file, u8* data, u32 size, u32* doneSize) {
    s32 error;
    FaVolume* volume;
    u32 stepSize;
    u32 clusters;
    u32 newSize; // That needs other clusters
    u32 addedSize;
    u32 maxSize;
    file->file->chain.hint = &file->hint;
    *doneSize = 0;
    maxSize = 0xFFFFFFFF - file->cursor.position;
    if (maxSize < size) {
        size = maxSize;
        SET_FILE_ERROR(file, FA_ERROR_TOO_LARGE);
    }
    error = WriteFirst(file, data, size, &stepSize);
    *doneSize += stepSize;
    if (error != 0) {
        return error;
    }
    if (stepSize >= size) {
        return 0;
    }
    size -= stepSize;
    FaChainCountClusters(&file->file->chain, file->cursor.position + size, &clusters);
    volume = GetVolume(file);
    if (file->cursor.position + size > (clusters << (volume->layout.sectorShift + volume->layout.clusterShift))) {
        newSize = file->cursor.position + size -
            (clusters << (volume->layout.sectorShift + volume->layout.clusterShift));
    } else {
        newSize = 0;
    }
    addedSize = 0;
    while (newSize != 0 || size >= volume->layout.sectorSize) {
        if (newSize != 0) {
            error = FaFileAppendClusters(file, newSize, &addedSize);
            if (error != 0 && size == newSize) {
                return error;
            }
            if (addedSize == 0) {
                newSize = 0;
            }
            newSize -= addedSize;
        }
        while (size >= newSize + addedSize && size >= volume->layout.sectorSize) {
            error = WriteWhole(file, &data[*doneSize], size, &stepSize);
            *doneSize += stepSize;
            if (error != 0) {
                return error;
            }
            if (stepSize == 0) {
                return 0;
            }
            size -= stepSize;
            if (size == 0) {
                break;
            }
        }
    }
    error = WriteLast(file, &data[*doneSize], size, &stepSize);
    *doneSize += stepSize;
    if (error != 0) {
        return error;
    }
    return 0;
}

void FaCursorMoveToEnd(PF_FILE* file) {
    file->cursor.position = file->file->entry.fileSize;
    UpdateCursor(file);
}

void FaCursorMoveToClusterEnd(PF_FILE* file, u32 position) {
    u32 clusters;
    FaVolume* volume;
    u32 shift;
    volume = GetVolume(file);
    FaChainCountClusters(&file->file->chain, position, &clusters);
    shift = volume->layout.sectorShift + volume->layout.clusterShift;
    if (clusters > (0xFFFFFFFF >> shift)) {
        file->cursor.position = 0xFFFFFFFF;
        UpdateCursor(file);
        return;
    }
    file->cursor.position = clusters << shift;
    UpdateCursor(file);
}

static FaFile* GetFile(FaVolume* volume, FaEntry* entry) {
    u32 index = 0;
    FaFile* unused = NULL;
    u32 i;
    for (i = 0; i < FA_MAX_OPEN_FILES; ++i) {
        if (!(volume->files[i].flags & FA_FILE_USED) ||
            ((volume->files[i].flags & FA_FILE_USED) && !volume->files[i].flags & FA_FILE_OPEN)) {
            if (unused == NULL) {
                unused = &volume->files[i];
                index = i;
            }
        } else {
            if (entry->volume == volume->files[i].entry.volume && entry->sector == volume->files[i].entry.sector &&
                entry->offset == volume->files[i].entry.offset) {
                return &volume->files[i];
            }
        }
    }
    if (unused == NULL) {
        return NULL;
    }
    InitFile(unused, entry);
    if ((volume->clusterTable.flags & 1) != 0) {
        unused->chain.table.clusters = &volume->clusterTable.clusters[index * volume->clusterTable.maxCount];
        FaFill(unused->chain.table.clusters, 0, volume->clusterTable.maxCount * sizeof(u32));
        unused->chain.table.maxCount = volume->clusterTable.maxCount;
        unused->chain.table.interval = volume->clusterTable.interval;
        unused->chain.table.offset = 0;
        unused->chain.table.position = 0;
        unused->chain.table.savedIndex = 0;
        if (entry->fileSize != 0 && unused->chain.table.maxCount != 0) {
            *unused->chain.table.clusters = entry->startCluster;
            unused->chain.table.position += 1;
        }
    }
    return unused;
}

// At first the entry is the one of the directory
static s32 CreateEmpty(FaVolume* volume, FaEntry* entry, FaString* name) {
    FaEntry parent;
    s32 length;
    u8 data[FA_ENTRY_SIZE];
    u8 longEntries = 0;
    u32 i = 0;
    u8 checksum;
    u32 sector = 0;
    s32 nextIndex = 0;
    u32 nextSectors[2];
    s32 error = 0;
    FaChain chain;
    FaHint hint;
    u32 doneSize;
    u32 position;
    parent = *entry;
    length = FaStringGetLength(name, FA_POSITION_START);
    if (length + parent.pathLength > MAX_PATH_LENGTH) {
        return FA_ERROR_NAME;
    }
    if (length > 255) {
        return FA_ERROR_NAME;
    }
    FaChainInit(&chain, &hint, parent.volume, &parent.startCluster);
    if (volume->openFiles >= FA_MAX_OPEN_FILES) {
        return FA_ERROR_TOO_MANY_OPEN;
    }
    error = FaPathMakeShortName(entry->shortName, name);
    if (error != 0 && entry->shortName[0] == 0) {
        return FA_ERROR_NAME;
    }
    if (error != 0) {
        error = FaEntrySetTail(&parent, entry->shortName);
        if (error != 0) {
            return error;
        }
        if (FaStringGetEncoding(name) == FA_ENCODING_NARROW) {
            FaPathToUnicode(entry->longName, FaStringGetPosition(name, FA_POSITION_START));
        } else {
            FaWideCopy(entry->longName, (u16*)FaStringGetPosition(name, FA_POSITION_START));
        }
    } else {
        entry->longName[0] = 0;
    }
    if (volume->layout.type == FAT32) {
        entry->startCluster = FA_CLUSTER_ROOT;
    } else {
        entry->startCluster = 0;
    }
    entry->fileSize = 0;
    entry->volume = volume;
    entry->lowerCaseFlags = 0;
    entry->attributes = FA_ATTRIBUTE_ARCHIVE;
    entry->createTimeMs = FaGetEntryTime(&entry->createDate, &entry->createTime);
    entry->accessDate = entry->createDate;
    entry->writeTime = entry->createTime;
    entry->writeDate = entry->createDate;
    if (entry->longName[0] != 0 && (entry->lowerCaseFlags & FA_CASE) == 0) {
        longEntries = (length / FA_LONG_ENTRY_CHARS) + ((length % FA_LONG_ENTRY_CHARS) != 0 ? 1 : 0);
        error = FaEntryAllocatePosition(entry, longEntries + 1, &chain, nextSectors, name, &position);
        if (error != 0) {
            if (error == FA_ERROR_EXISTS) {
                return error;
            }
            return error;
        }
        if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE) {
            FaPathSetIndex(entry->shortName, position);
        }
        entry->longNameEntries = longEntries;
        sector = entry->sector;
        checksum = FaEntryGetChecksum(entry);
        for (i = longEntries; i >= 1; i--) {
            FaEntryWriteLongName(data, entry, i, checksum, i == longEntries);
            error = FaSectorWriteData(volume, data, sector, entry->offset, FA_ENTRY_SIZE, &doneSize, FALSE);
            if (error != 0) {
                return error;
            }
            if (doneSize != FA_ENTRY_SIZE) {
                return FA_ERROR_IO;
            }
            entry->offset += FA_ENTRY_SIZE;
            if (entry->offset >= volume->layout.sectorSize) {
                entry->offset = 0;
                sector = nextSectors[nextIndex];
                nextIndex += 1;
            }
        }
        entry->sector = sector;
    } else {
        error = FaEntryAllocate(entry, 1, &chain, nextSectors, name);
        if (error != 0) {
            if (error == FA_ERROR_EXISTS) {
                return error;
            }
            return error;
        }
    }
    if (entry->startCluster == FA_CLUSTER_ROOT) {
        entry->startCluster = 0;
    }
    return FaEntryUpdate(entry, TRUE);
}

static s32 DoRemove(FaVolume* volume, FaString* path) {
    FaString directory;
    FaString name;
    FaHint hint;
    FaIterator iterator;
    FaEntry entry;
    s32 error;
    u32 startCluster;
    error = FaPathSplit(path, &directory, &name);
    if (error != 0) {
        return error;
    }
    error = FaPathGetEntry(&iterator, &entry, volume, path, FALSE);
    if (error != 0) {
        return error;
    }
    hint = *iterator.chain.hint;
    if ((entry.attributes & (FA_ATTRIBUTE_DIRECTORY | FA_ATTRIBUTE_VOLUME | FA_ATTRIBUTE_READ_ONLY)) != 0) {
        return FA_ERROR_PROTECTED;
    }
    if (FaFileIsOpen(&entry) != 0) {
        return FA_ERROR_IS_OPEN;
    }
    iterator.chain.hint = &hint;
    startCluster = entry.startCluster;
    error = FaEntryRemove(&entry, &iterator);
    if (error != 0) {
        return error;
    }
    return FaChainFree(&iterator.chain, startCluster, FA_UNKNOWN, entry.fileSize);
}

static s32 DoOpen(FaVolume* volume, FaString* path, s32 mode, PF_FILE** file) {
    FaEntry entry;
    FaIterator iterator;
    FaFile* openFile;
    PF_FILE* handle;
    s32 error;
    u16 time;
    FaString name;
    FaString directory;
    FaChain chain;
    FaHint hint;
    s8 narrowName[512];
    s32 length;
    *file = NULL;
    error = FaPathSplit(path, &directory, &name);
    if (error != 0) {
        return FA_ERROR_NAME;
    }
    error = FaPathGetEntry(&iterator, &entry, volume, path, TRUE);
    if (error != 0) {
        return error;
    }
    if ((entry.attributes & FA_ATTRIBUTE_DIRECTORY) == 0) {
        return FA_ERROR_NAME;
    }
    if (FaStringGetEncoding(&name) == FA_ENCODING_UNICODE) {
        length = FaStringGetLength(&name, FA_POSITION_START);
        if (length > 255) {
            return FA_ERROR_NAME;
        }
        FaPathToNarrow(narrowName, (u16*)FaStringGetPosition(&name, FA_POSITION_START));
    }
    FaStringSetMark(&name, narrowName);
    if ((mode & FA_OPEN_READ) != 0) {
        FaChainInit(&chain, &hint, entry.volume, &entry.startCluster);
        error = FaEntryFind(&chain, &entry, 0, &name, FA_ATTRIBUTE_ANY, 0);
        if (error != 0) {
            return FA_ERROR_NOT_FOUND;
        }
        if ((mode & FA_OPEN_UPDATE) != 0 && (entry.attributes & FA_ATTRIBUTE_READ_ONLY) != 0) {
            return FA_ERROR_PARAM;
        }
        if ((entry.attributes & FA_ATTRIBUTE_DIRECTORY) != 0) {
            return FA_ERROR_IS_DIRECTORY;
        }
        FaGetEntryTime(&entry.accessDate, &time);
    } else {
        error = CreateEmpty(volume, &entry, &name);
        if (error == FA_ERROR_EXISTS) {
            if ((mode & FA_OPEN_NEW) != 0) {
                return FA_ERROR_EXISTS;
            }
            if ((mode & FA_OPEN_WRITE) != 0 && FaFileIsOpen(&entry) != 0) {
                return FA_ERROR_EXISTS;
            }
            if ((entry.attributes & FA_ATTRIBUTE_READ_ONLY) != 0 &&
                ((mode & FA_OPEN_WRITE) != 0 || (mode & FA_OPEN_APPEND) != 0 || (mode & FA_OPEN_UPDATE) != 0)) {
                return FA_ERROR_PARAM;
            }
            if ((entry.attributes & FA_ATTRIBUTE_DIRECTORY) != 0) {
                return FA_ERROR_IS_DIRECTORY;
            }
            if ((mode & FA_OPEN_WRITE) != 0) {
                MakeEmpty(&iterator.chain, &entry);
            } else {
                FaGetEntryTime(&entry.accessDate, &time);
            }
        } else {
            if (error != 0) {
                return error;
            }
        }
    }

    volume = entry.volume;
    openFile = GetFile(volume, &entry);
    if (openFile == NULL) {
        return FA_ERROR_TOO_MANY_OPEN;
    }
    handle = GetFreeHandle(volume);
    if (handle == NULL) {
        return FA_ERROR_NO_HANDLE;
    }
    handle->file = openFile;
    InitHandle(handle, mode);
    if ((mode & FA_OPEN_WRITE) != 0) {
        handle->file->flags = handle->file->flags | FA_FILE_CHANGED;
    }
    if ((handle->mode & FA_OPEN_APPEND) != 0) {
        FaCursorMoveToEnd(handle);
    }
    openFile->handles++;
    *file = handle;
    return 0;
}

static s32 DoRead(FaVolume* volume, u8* data, u32 size, u32 count, PF_FILE* file, u32* done) {
    u32 doneSize = 0;
    u32 totalSize = 0;
    s32 error;
    *done = 0;
    if ((file->mode & FA_OPEN_UPDATE) == 0 &&
        ((file->mode & FA_OPEN_WRITE) != 0 || (file->mode & FA_OPEN_APPEND) != 0)) {
        return FA_ERROR_PARAM;
    }
    if ((file->file->lock.mode & FA_LOCK_MASK) != 0 && file->lockCount == 0) {
        return FA_ERROR_LOCKED;
    }
    if (IsAtEnd(file)) {
        return FA_ERROR_NO_SECTOR;
    }
    totalSize = size * count;
    error = Read(file, data, totalSize, &doneSize);
    *done = doneSize / size;
    if (error != 0) {
        return error;
    }
    return 0;
}

static s32 DoWrite(FaVolume* volume, u8* data, u32 size, u32 count, PF_FILE* file, u32* done) {
    u32 gapSize;
    PF_CACHE_PAGE* page;
    u32 isCached;
    u32 doneSize = 0;
    s32 error;
    *done = 0;
    if ((file->mode & FA_OPEN_UPDATE) == 0 && (file->mode & FA_OPEN_READ) != 0) {
        return FA_ERROR_PARAM;
    }
    if ((file->file->lock.mode & FA_LOCK_MASK) != 0 &&
        ((file->file->lock.mode & FA_LOCK_SHARED) != 0 ||
         ((file->file->lock.mode & FA_LOCK_EXCLUSIVE) != 0 && file->lockCount == 0))) {
        return FA_ERROR_LOCKED;
    }
    if ((file->mode & FA_OPEN_APPEND) != 0) {
        FaCursorMoveToEnd(file);
    }
    if (file->cursor.position > file->file->entry.fileSize) {
        // Writes zeros from the end of the file to the position
        gapSize = file->cursor.position - file->file->entry.fileSize;
        file->cursor.position = file->file->entry.fileSize;
        file->cursor.sectorIndex = file->cursor.position >> volume->layout.sectorShift;
        file->cursor.sectorOffset = file->cursor.position & (volume->layout.sectorSize - 1);
        error = FaCacheGetDataPage(volume, FA_UNKNOWN, &page, &isCached);
        if (error != 0) {
            return error;
        }
        FaFill(page->data, 0, volume->layout.sectorSize);
        while (gapSize != 0) {
            if (gapSize > volume->layout.sectorSize) {
                error = Write(file, page->data, volume->layout.sectorSize, &doneSize);
                if (error != 0) {
                    return error;
                }
            } else {
                error = Write(file, page->data, gapSize, &doneSize);
                if (error != 0) {
                    return error;
                }
                break;
            }
            gapSize -= volume->layout.sectorSize;
        }
        FaCacheFreeDataPage(volume, page);
    }
    error = Write(file, data, size * count, &doneSize);
    *done = doneSize / size;
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaFileDoAppend(PF_FILE* file, u32 size, u32* appended) {
    u32 doneSize;
    u32 maxSize;
    s32 error;
    *appended = 0;
    if ((file->mode & FA_OPEN_UPDATE) == 0 && (file->mode & FA_OPEN_READ) != 0) {
        return FA_ERROR_PARAM;
    }
    if ((file->file->lock.mode & FA_LOCK_MASK) != 0 &&
        ((file->file->lock.mode & FA_LOCK_SHARED) != 0 ||
         ((file->file->lock.mode & FA_LOCK_EXCLUSIVE) != 0 && file->lockCount == 0))) {
        return FA_ERROR_LOCKED;
    }
    file->file->chain.hint = &file->hint;
    maxSize = 0xFFFFFFFF - file->cursor.position;
    if (maxSize < size) {
        size = maxSize;
        SET_FILE_ERROR(file, FA_ERROR_TOO_LARGE);
    }
    error = FaFileAppendClusters(file, size, &doneSize);
    *appended = doneSize;
    if (error != 0) {
        return error;
    }
    return 0;
}

static s32 DoGetInfo(PF_FILE* file, PF_INFO* info) {
    FaVolume* volume;
    u32 clusterSize;
    s32 error;
    file->file->chain.hint = &file->hint;
    volume = GetVolume(file);
    info->fileSize = file->file->entry.fileSize;
    info->position = file->cursor.position;
    clusterSize = volume->layout.sectorSize << volume->layout.clusterShift;
    if (file->file->entry.startCluster != 0) {
        error = FaFileGetUnusedSize(file, &info->unusedSize);
        if (error != 0) {
            return error;
        }
        info->freeSize = info->unusedSize +
            ((file->file->entry.fileSize % clusterSize) != 0 ?
             (clusterSize - (file->file->entry.fileSize % clusterSize)) : 0);
    } else {
        info->unusedSize = 0;
        info->freeSize = 0;
    }
    info->lockMode = file->file->lock.mode & FA_LOCK_MASK;
    info->lockOwner = file->file->lock.owner;
    info->lockCount = file->lockCount;
    info->totalLockCount = file->file->lock.count;
    return 0;
}

// The first file gets the clusters of the other one, which goes away
s32 FaFileDoCombine(FaVolume* volume, FaString* path, FaString* addedPath) {
    FaEntry entry;
    FaEntry added;
    FaIterator iterator;
    FaIterator addedIterator;
    FaIterator savedIterator;
    FaHint hint;
    FaHint addedHint;
    s32 error;
    error = FaPathGetEntry(&iterator, &entry, volume, path, FALSE);
    if (error != 0) {
        return error;
    }
    error = FaPathGetEntry(&addedIterator, &added, volume, addedPath, FALSE);
    if (error != 0) {
        return error;
    }
    if ((entry.attributes & FA_ATTRIBUTE_DIRECTORY) != 0 || (added.attributes & FA_ATTRIBUTE_DIRECTORY) != 0) {
        return FA_ERROR_IS_DIRECTORY;
    }
    if ((entry.attributes & FA_ATTRIBUTE_READ_ONLY) != 0 || (added.attributes & FA_ATTRIBUTE_READ_ONLY) != 0) {
        return FA_ERROR_READ_ONLY;
    }
    if (FaFileIsOpen(&entry) != 0 || FaFileIsOpen(&added) != 0) {
        return FA_ERROR_IS_OPEN;
    }
    if (entry.sector == added.sector && entry.offset == added.offset) {
        return FA_ERROR_PARAM;
    }
    if (0xFFFFFFFF - entry.fileSize < added.fileSize) {
        return FA_ERROR_TOO_LARGE;
    }
    FaHintInit(&hint);
    FaChainInit(&iterator.chain, &hint, volume, &entry.startCluster);
    FaHintInit(&addedHint);
    FaChainInit(&addedIterator.chain, &addedHint, volume, &added.startCluster);
    FaCopy(&savedIterator, &addedIterator, sizeof(savedIterator));
    error = FaEntryRemove(&added, &addedIterator);
    if (error != 0) {
        return error;
    }
    error = FaChainJoin(&iterator, &savedIterator, &entry, &added);
    if (error != 0) {
        return error;
    }
    FaGetEntryTime(&entry.writeDate, &entry.writeTime);
    entry.accessDate = entry.writeDate;
    error = FaEntryUpdate(&entry, TRUE);
    if (error != 0) {
        return error;
    }
    return 0;
}

// What the file has after the offset goes to a new file
s32 FaFileDoDivide(FaVolume* volume, FaString* path, FaString* newPath, u32 offset) {
    FaEntry entry;
    FaEntry newEntry;
    FaEntry savedEntry;
    s8 narrowName[512];
    FaIterator iterator;
    FaIterator newIterator;
    FaString name;
    FaString directory;
    FaHint hint;
    FaHint newHint;
    u32 savedSize;
    u32 savedCluster;
    s32 error;
    s32 result;
    s32 length;
    error = FaPathGetEntry(&iterator, &entry, volume, path, FALSE);
    if (error != 0) {
        return error;
    }
    if ((entry.attributes & FA_ATTRIBUTE_DIRECTORY) != 0) {
        return FA_ERROR_IS_DIRECTORY;
    }
    if ((entry.attributes & FA_ATTRIBUTE_READ_ONLY) != 0) {
        return FA_ERROR_READ_ONLY;
    }
    if (FaFileIsOpen(&entry) != 0) {
        return FA_ERROR_IS_OPEN;
    }
    if (entry.fileSize == 0) {
        return FA_ERROR_PARAM;
    }
    if (entry.fileSize < offset) {
        return FA_ERROR_PARAM;
    }
    if (FaPathSplit(newPath, &directory, &name) != 0) {
        return FA_ERROR_NAME;
    }
    if (FaStringGetEncoding(&name) == FA_ENCODING_UNICODE) {
        length = FaStringGetLength(&name, FA_POSITION_START);
        if (length > 255) {
            return FA_ERROR_NAME;
        }
        FaPathToNarrow(narrowName, (u16*)FaStringGetPosition(&name, FA_POSITION_START));
    }
    FaStringSetMark(&name, narrowName);
    error = FaPathGetEntry(&newIterator, &newEntry, volume, newPath, TRUE);
    if (error != 0) {
        return error;
    }
    if ((newEntry.attributes & FA_ATTRIBUTE_DIRECTORY) == 0) {
        return FA_ERROR_NAME;
    }
    error = CreateEmpty(volume, &newEntry, &name);
    if (error != 0) {
        return error;
    }
    FaHintInit(&hint);
    FaChainInit(&iterator.chain, &hint, volume, &entry.startCluster);
    FaHintInit(&newHint);
    FaChainInit(&newIterator.chain, &newHint, volume, &newEntry.startCluster);

    FaCopy(&savedEntry, &entry, sizeof(savedEntry));
    savedSize = entry.fileSize;
    savedCluster = entry.startCluster;
    FaGetEntryTime(&entry.writeDate, &entry.writeTime);
    entry.accessDate = entry.writeDate;
    if (offset == 0) {
        entry.startCluster = 0;
    }
    entry.fileSize = offset;
    error = FaEntryUpdate(&entry, TRUE);
    if (error != 0) {
        return error;
    }
    if ((volume->cache.mode & FA_CACHE_WRITE_TABLE_THROUGH) != 0) {
        error = FaCacheFlushOwner(volume, NULL);
        if (error != 0) {
            return error;
        }
    }
    result = FaChainDivide(&iterator, &newIterator, &savedEntry, &newEntry, offset);
    if (result != 0) {
        FaCacheFlushTable(volume);
        entry.fileSize = savedSize;
        entry.startCluster = savedCluster;
        FaEntryUpdate(&entry, TRUE);
        FaPathGetEntry(&newIterator, &newEntry, volume, newPath, FALSE);
        FaEntryRemove(&newEntry, &newIterator);
        return result;
    }
    newEntry.writeDate = entry.writeDate;
    newEntry.writeTime = entry.writeTime;
    newEntry.accessDate = entry.accessDate;
    newEntry.attributes = entry.attributes;
    error = FaEntryUpdate(&newEntry, TRUE);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaFileDoInsert(FaVolume* volume, FaString* path, u32 index, u32 count, u32* inserted) {
    FaEntry entry;
    FaIterator iterator;
    FaHint hint;
    u32 clusterSize;
    u32 clusters;
    s32 error;
    u16 time;
    error = FaPathGetEntry(&iterator, &entry, volume, path, FALSE);
    if (error != 0) {
        return error;
    }
    if ((entry.attributes & FA_ATTRIBUTE_DIRECTORY) != 0) {
        return FA_ERROR_IS_DIRECTORY;
    }
    if ((entry.attributes & FA_ATTRIBUTE_READ_ONLY) != 0) {
        return FA_ERROR_READ_ONLY;
    }
    if (FaFileIsOpen(&entry) != 0) {
        return FA_ERROR_IS_OPEN;
    }
    clusterSize = volume->layout.sectorSize << volume->layout.clusterShift;
    clusters = entry.fileSize / clusterSize;
    if ((entry.fileSize % clusterSize) != 0) {
        clusters++;
    }
    if (clusters < index) {
        return FA_ERROR_PARAM;
    }
    FaHintInit(&hint);
    FaChainInit(&iterator.chain, &hint, volume, &entry.startCluster);
    error = FaChainInsert(&iterator, &entry, index, count, inserted);
    if (error != 0) {
        return error;
    }
    FaGetEntryTime(&entry.writeDate, &entry.writeTime);
    entry.accessDate = entry.writeDate;
    error = FaEntryUpdate(&entry, TRUE);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaFileDoDelete(FaVolume* volume, FaString* path, u32 index, u32 count, u32* deleted) {
    FaEntry entry;
    FaIterator iterator;
    FaHint hint;
    u32 clusterSize;
    u32 clusters;
    s32 error;
    error = FaPathGetEntry(&iterator, &entry, volume, path, FALSE);
    if (error != 0) {
        return error;
    }
    if ((entry.attributes & FA_ATTRIBUTE_DIRECTORY) != 0) {
        return FA_ERROR_IS_DIRECTORY;
    }
    if ((entry.attributes & FA_ATTRIBUTE_READ_ONLY) != 0) {
        return FA_ERROR_READ_ONLY;
    }
    if (FaFileIsOpen(&entry) != 0) {
        return FA_ERROR_IS_OPEN;
    }
    if (entry.fileSize == 0) {
        return FA_ERROR_PARAM;
    }
    clusterSize = volume->layout.sectorSize << volume->layout.clusterShift;
    clusters = entry.fileSize / clusterSize;
    if ((entry.fileSize % clusterSize) != 0) {
        clusters++;
    }
    if (clusters <= index) {
        return FA_ERROR_PARAM;
    }
    FaHintInit(&hint);
    FaChainInit(&iterator.chain, &hint, volume, &entry.startCluster);
    error = FaChainDelete(&iterator, &entry, index, count, deleted);
    if (error != 0) {
        return error;
    }
    return 0;
}

// Without a mode it unlocks the file
s32 FaFileDoLock(PF_FILE* file, u32 mode) {
    if ((mode & FA_LOCK_MASK) != 0) {
        if ((file->file->lock.mode & FA_LOCK_MASK) != 0 && (mode & FA_LOCK_NO_WAIT) != 0) {
            if (((mode & FA_LOCK_SHARED) != 0 && (file->file->lock.mode & FA_LOCK_EXCLUSIVE) != 0) ||
                ((mode & FA_LOCK_EXCLUSIVE) != 0 && (file->file->lock.mode & FA_LOCK_SHARED) != 0) ||
                (file->file->lock.owner != NULL && file->file->lock.owner != file)) {
                return FA_ERROR_LOCK;
            }
        }
        if ((mode & FA_LOCK_SHARED) != 0) {
            if (file->file->lock.count == 0 || (file->file->lock.mode & FA_LOCK_EXCLUSIVE) != 0) {
                file->file->lock.waitCount++;
                FaFileLock(file, NULL);
                file->file->lock.waitCount--;
                file->file->lock.mode = FA_LOCK_SHARED;
                file->file->lock.owner = NULL;
            }
        } else if (file->file->lock.owner != file) {
            file->file->lock.waitCount++;
            FaFileLock(file, file);
            file->file->lock.waitCount--;
            file->file->lock.mode = FA_LOCK_EXCLUSIVE;
            file->file->lock.owner = file;
        }
        file->file->lock.count++;
        file->lockCount++;
    } else {
        if (file->lockCount == 0 || file->file->lock.count == 0) {
            return FA_ERROR_LOCK;
        }
        if ((file->file->lock.mode & FA_LOCK_EXCLUSIVE) != 0 && file->file->lock.owner != file) {
            return FA_ERROR_LOCK;
        }
        file->lockCount--;
        file->file->lock.count--;
        if (file->file->lock.count == 0) {
            FaFileUnlock(file);
            if ((file->file->lock.mode & FA_LOCK_EXCLUSIVE) != 0) {
                file->file->lock.owner = NULL;
            }
            file->file->lock.mode &= ~FA_LOCK_MASK;
        }
    }
    return 0;
}

s32 FaFileOpenEntry(FaEntry* entry, FaIterator* iterator, u32 mode, PF_FILE** file) {
    FaVolume* volume = entry->volume;
    FaFile* openFile;
    PF_FILE* handle;
    u16 time;
    *file = NULL;
    if ((entry->attributes & FA_ATTRIBUTE_DIRECTORY) != 0) {
        return FA_ERROR_IS_DIRECTORY;
    }
    if ((entry->attributes & FA_ATTRIBUTE_READ_ONLY) != 0 &&
        ((mode & FA_OPEN_WRITE) != 0 || (mode & FA_OPEN_APPEND) != 0 || (mode & FA_OPEN_UPDATE) != 0)) {
        return FA_ERROR_PARAM;
    }
    if ((mode & FA_OPEN_WRITE) != 0 && FaFileIsOpen(entry) != 0) {
        return FA_ERROR_EXISTS;
    }
    if ((mode & FA_OPEN_WRITE) != 0) {
        MakeEmpty(&iterator->chain, entry);
    } else {
        FaGetEntryTime(&entry->accessDate, &time);
    }
    openFile = GetFile(volume, entry);
    if (openFile == NULL) {
        return FA_ERROR_TOO_MANY_OPEN;
    }
    handle = GetFreeHandle(volume);
    if (handle == NULL) {
        return FA_ERROR_NO_HANDLE;
    }
    handle->file = openFile;
    InitHandle(handle, mode);
    if ((mode & FA_OPEN_WRITE) != 0) {
        handle->file->flags |= FA_FILE_CHANGED;
    }
    if ((handle->mode & FA_OPEN_APPEND) != 0) {
        FaCursorMoveToEnd(handle);
    }
    openFile->handles++;
    *file = handle;
    return 0;
}

u32 FaFileIsOpen(FaEntry* entry) {
    FaVolume* volume = entry->volume;
    s32 i;
    for (i = 0; i < FA_MAX_OPEN_FILES; i++) {
        FaFile* file = &volume->files[i];
        if ((file->flags & FA_FILE_USED) != 0 && (file->flags & FA_FILE_OPEN) != 0 &&
            entry->volume == file->entry.volume &&
            entry->sector == file->entry.sector && entry->offset == file->entry.offset) {
            return TRUE;
        }
    }
    return FALSE;
}

void FaFileFinalizeAll(FaVolume* volume) {
    u16 i;
    for (i = 0; i < FA_MAX_OPEN_FILES; i++) {
        FinalizeFile(&volume->files[i]);
    }
    for (i = 0; i < FA_MAX_OPEN_FILES; i++) {
        FinalizeHandle(&volume->fileHandles[i]);
    }
    volume->openFiles = 0;
}

s32 FaFileRemove(FaString* path) {
    FaVolume* volume = FaPathGetVolume(path);
    s32 error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        return SET_ERROR(volume, error);
    }
    volume->cache.owner = NULL;
    error = DoRemove(volume, path);
    if (error != 0) {
        return SET_ERROR(volume, error);
    }
    error = FaCacheFlushTable(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
    }
    return error;
}

int PFFILE_ferror(PF_FILE* file) {
    FaVolume* volume = GetVolume(file);
    s32 error = FaVolumeCheckRead(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return -1;
    }
    if ((file->file->flags & FA_FILE_USED) == 0 || (file->file->flags & FA_FILE_OPEN) == 0) {
        SET_ERROR(volume, FA_ERROR_NOT_OPEN);
        return -1;
    }
    return file->lastError;
}

s32 FaFileOpen(FaString* path, s32 mode, PF_FILE** file) {
    FaVolume* volume;
    s32 error;
    *file = NULL;
    volume = FaPathGetVolume(path);
    error = FaVolumeCheckWrite(volume);
    if (error != 0 && !(error == FA_ERROR_PROTECTED && mode == FA_OPEN_READ)) {
        return SET_ERROR(volume, error);
    }
    error = DoOpen(volume, path, mode, file);
    if (error != 0) {
        SET_ERROR(volume, error);
    } else {
        volume->openFiles++;
    }
    return error;
}

int PFFILE_fclose(PF_FILE* file) {
    FaVolume* volume;
    s32 error = 0;
    s32 result;
    volume = GetVolume(file);
    result = FaVolumeCheckWrite(volume);
    if (result != 0 && !(result == FA_ERROR_PROTECTED && file->mode == FA_OPEN_READ)) {
        return SET_ERROR(volume, result);
    }
    if ((file->file->flags & FA_FILE_USED) == 0 || (file->file->flags & FA_FILE_OPEN) == 0) {
        return SET_ERROR(volume, FA_ERROR_PARAM);
    }
    volume->cache.owner = file;
    if (file->file->handles - 1 <= 0 &&
        (file->file->entry.attributes & (FA_ATTRIBUTE_DIRECTORY | FA_ATTRIBUTE_VOLUME | FA_ATTRIBUTE_READ_ONLY)) == 0 &&
        (result & FA_ERROR_PROTECTED) == 0 &&
        ((file->file->flags & FA_FILE_CHANGED) != 0 || (volume->fileConfig & 1) != 1)) {
        error = FaEntryUpdate(&file->file->entry, TRUE);
    }
    if (file->lockCount != 0) {
        if ((file->file->lock.mode & FA_LOCK_SHARED) != 0) {
            file->file->lock.count -= file->lockCount;
            file->lockCount = 0;
            if (file->file->lock.count == 0) {
                FaFileUnlock(file);
            }
            file->file->lock.mode &= (u16)~FA_LOCK_MASK;
        } else if (file->file->lock.owner != file) {
            error = FA_ERROR_LOCKED;
        } else {
            file->file->lock.count = 0;
            file->lockCount = 0;
            file->file->lock.owner = NULL;
            FaFileUnlock(file);
            file->file->lock.mode &= (u16)~FA_LOCK_MASK;
        }
    }
    if (error != 0) {
        SET_FILE_ERROR(file, error);
    } else {
        if ((volume->cache.mode & FA_CACHE_OWNERS) != 0) {
            error = FaCacheFlushTable(volume);
            if (error != 0) {
                SET_FILE_ERROR(file, error);
            } else {
                error = FaCacheFlushOwner(volume, file);
                if (error != 0) {
                    SET_FILE_ERROR(file, error);
                }
            }
        }
        if (error == 0) {
            if (--file->file->handles == 0) {
                file->file->flags &= ~FA_FILE_USED;
                file->file->chain.table.clusters = NULL;
            }
            FreeHandle(file);
            volume->openFiles--;
        }
    }
    volume->cache.owner = NULL;
    return error;
}

int PFFILE_fread(void* data, u32 size, u32 count, PF_FILE* file, u32* done) {
    FaVolume* volume;
    u32 doneCount;
    s32 error;
    *done = 0;
    volume = GetVolume(file);
    error = FaVolumeCheckRead(volume);
    if (error != 0) {
        return SET_ERROR(volume, error);
    }
    if ((file->file->flags & FA_FILE_USED) == 0 || (file->file->flags & FA_FILE_OPEN) == 0) {
        return SET_ERROR(volume, FA_ERROR_NOT_OPEN);
    }
    volume->cache.owner = file;
    error = DoRead(volume, data, size, count, file, &doneCount);
    *done = doneCount;
    volume->cache.owner = NULL;
    if (error != 0) {
        SET_FILE_ERROR(file, error);
    }
    return error;
}

int PFFILE_fwrite(void* data, u32 size, u32 count, PF_FILE* file, u32* done) {
    FaVolume* volume;
    u32 doneCount;
    s32 error;
    s32 result;
    *done = 0;
    volume = GetVolume(file);
    result = FaVolumeCheckWrite(&*volume);
    if (result != 0) {
        return SET_ERROR(volume, result);
    }
    if ((file->file->flags & FA_FILE_USED) == 0 || (file->file->flags & FA_FILE_OPEN) == 0) {
        return SET_ERROR(volume, FA_ERROR_NOT_OPEN);
    }
    volume->cache.owner = file;
    error = DoWrite(volume, data, size, count, &*file, &doneCount);
    *done = doneCount;
    volume->cache.owner = NULL;
    if (error != 0) {
        SET_FILE_ERROR(file, error);
    }
    if (doneCount != 0) {
        FaGetEntryTime(&file->file->entry.writeDate, &file->file->entry.writeTime);
        file->file->entry.accessDate = file->file->entry.writeDate;
        file->file->flags = file->file->flags | FA_FILE_CHANGED;
    }
    return error;
}

int PFFILE_feof(PF_FILE* file) {
    FaVolume* volume = GetVolume(file);
    s32 error = FaVolumeCheckRead(volume);
    if (error != 0) {
        return SET_ERROR(volume, error);
    }
    if ((file->file->flags & FA_FILE_USED) == 0 || (file->file->flags & FA_FILE_OPEN) == 0) {
        return SET_ERROR(volume, FA_ERROR_NOT_OPEN);
    }
    if (file->cursor.position >= file->file->entry.fileSize) {
        error = TRUE;
    }
    return error;
}

int PFFILE_fseek(PF_FILE* file, s32 offset, int origin) {
    FaVolume* volume;
    s32 error = 0;
    u32 position;
    u32 distance;
    volume = GetVolume(file);
    error = FaVolumeCheckRead(&*volume);
    if (error != 0) {
        return SET_ERROR(volume, error);
    }
    if ((file->file->flags & FA_FILE_USED) == 0 || (file->file->flags & FA_FILE_OPEN) == 0) {
        return SET_ERROR(volume, FA_ERROR_NOT_OPEN);
    }
    switch (origin) {
    case 1:
        position = file->cursor.position;
        break;
    case 0:
        position = 0;
        break;
    case 2:
        position = file->file->entry.fileSize;
        break;
    default:
        return SET_FILE_ERROR(file, FA_ERROR_PARAM);
    }
    if ((offset & 0x80000000) != 0) {
        distance = ~(offset | offset) & 0x7FFFFFFF;
        distance += 1;
        if (position < distance) {
            return SET_FILE_ERROR(file, FA_ERROR_PARAM);
        }
        position -= distance;
    } else {
        distance = 0xFFFFFFFF - position;
        if (offset > distance) {
            return SET_FILE_ERROR(file, FA_ERROR_TOO_LARGE);
        }
        position += offset;
    }
    InitCursor(&*file);
    file->cursor.position = position;
    UpdateCursor(file);
    return error;
}

int PFFILE_fsetclstlink(PF_FILE* file, u32 mode, PF_CLUSTER_LINK* link) {
    FaVolume* volume = GetVolume(file);
    s32 error = FaVolumeCheckRead(volume);
    if (error != 0) {
        return SET_ERROR(volume, error);
    }
    if (mode == 1) {
        file->file->chain.table.clusters = link->clusters;
        FaFill(link->clusters, 0, sizeof(u32) * link->count);
        file->file->chain.table.maxCount = link->count;
        file->file->chain.table.interval = link->interval;
        file->file->chain.table.offset = 0;
        file->file->chain.table.position = 0;
        file->file->chain.table.savedIndex = 0;
        if (file->file->entry.fileSize != 0 && file->file->chain.table.maxCount != 0) {
            file->file->chain.table.clusters[0] = *file->file->chain.startAddress;
            file->file->chain.table.position++;
        }
        if (file->file->chain.hint != NULL) {
            file->file->chain.hint->index = 0;
            file->file->chain.hint->cluster = 0;
            file->file->chain.hint->stamp = 0;
        }
        file->file->chain.last.cluster = 0;
        file->file->chain.last.maxIndex = 0;
        file->file->chain.lastAccess.index = 0;
        file->file->chain.lastAccess.cluster = 0;
    } else {
        file->file->chain.table.clusters = NULL;
    }
    return error;
}

int PFFILE_fsync(PF_FILE* file) {
    FaVolume* volume = GetVolume(file);
    u16 time;
    s32 error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        return SET_ERROR(volume, error);
    }
    if ((file->file->flags & FA_FILE_USED) == 0 || (file->file->flags & FA_FILE_OPEN) == 0) {
        return SET_ERROR(volume, FA_ERROR_NOT_OPEN);
    }
    error = FaCacheFlushTable(volume);
    if (error != 0) {
        return SET_FILE_ERROR(file, error);
    }
    FaGetEntryTime(&file->file->entry.accessDate, &time);
    error = FaEntryUpdate(&file->file->entry, TRUE);
    if (error != 0) {
        return SET_FILE_ERROR(file, error);
    }
    error = FaCacheFlushOwner(volume, file);
    if (error != 0) {
        SET_FILE_ERROR(file, error);
    }
    return error;
}

int PFFILE_fappend(PF_FILE* file, u32 size, u32* appended) {
    FaVolume* volume;
    u16 time;
    u32 doneSize;
    s32 error;
    *appended = 0;
    volume = GetVolume(file);
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        return SET_FILE_ERROR(file, error);
    }
    if ((file->file->flags & FA_FILE_USED) == 0 || (file->file->flags & FA_FILE_OPEN) == 0) {
        return SET_ERROR(volume, FA_ERROR_NOT_OPEN);
    }
    volume->cache.owner = file;
    error = FaFileDoAppend(file, size, &doneSize);
    *appended = doneSize;
    volume->cache.owner = NULL;
    if (error != 0) {
        return SET_FILE_ERROR(file, error);
    }
    FaGetEntryTime(&file->file->entry.accessDate, &time);
    return 0;
}

int PFFILE_fadjust(PF_FILE* file) {
    FaVolume* volume;
    FaCursor cursor;
    FaHint hint;
    u16 time;
    s32 error;
    volume = GetVolume(file);
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        return SET_FILE_ERROR(file, error);
    }
    if ((file->file->flags & FA_FILE_USED) == 0 || (file->file->flags & FA_FILE_OPEN) == 0) {
        return SET_ERROR(volume, FA_ERROR_NOT_OPEN);
    }
    volume->cache.owner = file;
    cursor = file->cursor;
    hint = file->hint;
    error = DoAdjust(file);
    file->cursor = cursor;
    file->hint = hint;
    volume->cache.owner = NULL;
    if (error != 0) {
        return SET_FILE_ERROR(file, error);
    }
    FaGetEntryTime(&file->file->entry.accessDate, &time);
    return 0;
}

int PFFILE_finfo(PF_FILE* file, PF_INFO* info) {
    FaVolume* volume;
    FaCursor cursor;
    FaHint hint;
    s32 error;
    volume = GetVolume(file);
    error = FaVolumeCheckRead(&*volume);
    if (error != 0) {
        return SET_FILE_ERROR(file, error);
    }
    if ((file->file->flags & FA_FILE_USED) == 0 || (file->file->flags & FA_FILE_OPEN) == 0) {
        return SET_ERROR(volume, FA_ERROR_NOT_OPEN);
    }
    volume->cache.owner = file;
    cursor = file->cursor;
    hint = file->hint;
    error = DoGetInfo(file, info);
    file->cursor = cursor;
    file->hint = hint;
    volume->cache.owner = NULL;
    if (error != 0) {
        return SET_FILE_ERROR(file, error);
    }
    return 0;
}

s32 FaFileCombine(FaString* path, FaString* addedPath) {
    FaVolume* volume = FaPathGetVolume(path);
    s32 error;
    if (volume != FaPathGetVolume(addedPath)) {
        return gFaVolumeSet.lastError = FA_ERROR_PARAM;
    }
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        return SET_ERROR(volume, error);
    }
    volume->cache.owner = NULL;
    error = FaFileDoCombine(volume, path, addedPath);
    if (error != 0) {
        SET_ERROR(volume, error);
    } else {
        error = FaCacheFlushTable(volume);
        if (error != 0) {
            SET_ERROR(volume, error);
        } else {
            error = FaCacheFlushOwner(volume, NULL);
            if (error != 0) {
                SET_ERROR(volume, error);
            }
        }
    }
    volume->cache.owner = NULL;
    return error;
}

s32 FaFileDivide(FaString* path, FaString* newPath, u32 offset) {
    FaVolume* volume = FaPathGetVolume(path);
    s32 error;
    if (volume != FaPathGetVolume(newPath)) {
        return gFaVolumeSet.lastError = FA_ERROR_OTHER_VOLUME;
    }
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        return SET_ERROR(volume, error);
    }
    volume->cache.owner = NULL;
    error = FaFileDoDivide(volume, path, newPath, offset);
    if (error != 0) {
        SET_ERROR(volume, error);
    } else {
        error = FaCacheFlushTable(volume);
        if (error != 0) {
            SET_ERROR(volume, error);
        } else {
            error = FaCacheFlushOwner(volume, NULL);
            if (error != 0) {
                SET_ERROR(volume, error);
            }
        }
    }
    volume->cache.owner = NULL;
    return error;
}

s32 FaFileInsert(FaString* path, u32 index, u32 count, u32* inserted) {
    FaVolume* volume;
    s32 error;
    *inserted = 0;
    volume = FaPathGetVolume(path);
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        return SET_ERROR(volume, error);
    }
    volume->cache.owner = NULL;
    error = FaFileDoInsert(volume, path, index, count, inserted);
    if (error != 0) {
        SET_ERROR(volume, error);
    } else {
        error = FaCacheFlushTable(volume);
        if (error != 0) {
            SET_ERROR(volume, error);
        } else {
            error = FaCacheFlushOwner(volume, NULL);
            if (error != 0) {
                SET_ERROR(volume, error);
            }
        }
    }
    volume->cache.owner = NULL;
    return error;
}

s32 FaFileDelete(FaString* path, u32 index, u32 count, u32* deleted) {
    FaVolume* volume;
    s32 error;
    *deleted = 0;
    volume = FaPathGetVolume(path);
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        return SET_ERROR(volume, error);
    }
    volume->cache.owner = NULL;
    error = FaFileDoDelete(volume, path, index, count, deleted);
    if (error != 0) {
        SET_ERROR(volume, error);
    } else {
        error = FaCacheFlushOwner(volume, NULL);
        if (error != 0) {
            SET_ERROR(volume, error);
        } else {
            error = FaCacheFlushTable(volume);
            if (error != 0) {
                SET_ERROR(volume, error);
            }
        }
    }
    volume->cache.owner = NULL;
    return error;
}

int PFFILE_flock(PF_FILE* file, u32 mode) {
    FaVolume* volume = GetVolume(file);
    s32 error = FaVolumeCheckRead(volume);
    if (error != 0) {
        return SET_ERROR(volume, error);
    }
    if ((file->file->flags & FA_FILE_USED) == 0 || (file->file->flags & FA_FILE_OPEN) == 0) {
        return SET_ERROR(volume, FA_ERROR_NOT_OPEN);
    }
    error = FaFileDoLock(file, mode);
    if (error != 0) {
        SET_ERROR(volume, error);
    }
    return error;
}
