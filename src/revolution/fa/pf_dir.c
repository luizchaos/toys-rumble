#include "revolution/fa_internal.h"

#define FA_DIR_USED 1
#define FA_DIR_OPEN 2

#define MAX_PATH_LENGTH 259

#define SET_ERROR(volume, error) (gFaVolumeSet.lastError = (error), (volume)->lastError = (error))

#define IS_SAME_ENTRY(a, b) ((a)->volume == (b)->volume && (a)->sector == (b)->sector && (a)->offset == (b)->offset)

#define IS_AT(string, text, offset, length)                                                                            \
    (FaStringCompareAt(string, (const s8*)text, FA_POSITION_START, offset, length) == 0)
#define IS_SLASH_AT(string, offset) (IS_AT(string, "\\", offset, 1) || IS_AT(string, "/", offset, 1))

// A short name with small letters has no entries for its long name
#define HAS_LONG_NAME(entry) ((entry)->longNameEntries != 0 && !((entry)->lowerCaseFlags & FA_CASE))

#define COUNT_LONG_ENTRIES(length) ((length % FA_LONG_ENTRY_CHARS != 0 ? 1 : 0) + length / FA_LONG_ENTRY_CHARS)

s32 FaDirIsEmpty(FaIterator* iterator, u32* isEmpty) {
    s32 error;
    u32 index;
    u8 attributes;
    if (*iterator->chain.startAddress == FA_CLUSTER_ROOT ||
        (iterator->chain.volume->layout.type == FAT32 &&
         *iterator->chain.startAddress == iterator->chain.volume->layout.rootCluster)) {
        index = 0;
    } else {
        index = 2; // After `.` and `..`
    }
    *isEmpty = TRUE;
    for (error = FaIteratorMoveTo(iterator, index, FALSE); !FaIteratorIsAtEnd(iterator);
         error = FaIteratorNext(iterator, FALSE)) {
        if (error != 0) {
            return error == FA_ERROR_FREE_CLUSTER ? 0 : error;
        }
        if (iterator->data[0] != FA_ENTRY_DELETED) {
            attributes = iterator->data[FA_OFFSET_ATTRIBUTES];
            if ((attributes & FA_ATTRIBUTE_LONG_NAME) != FA_ATTRIBUTE_LONG_NAME &&
                !(attributes & FA_ATTRIBUTE_VOLUME)) {
                if (iterator->data[0] == FA_ENTRY_END) {
                    *isEmpty = TRUE;
                } else {
                    *isEmpty = FALSE;
                }
                break;
            }
        }
    }
    return 0;
}

FaDirectory* FaDirGet(FaVolume* volume, FaEntry* entry) {
    FaDirectory* unused;
    u32 i;
    unused = NULL;
    for (i = 0; i < FA_MAX_OPEN_DIRS; i++) {
        if (!(volume->dirs[i].flags & FA_DIR_USED) ||
            ((volume->dirs[i].flags & FA_DIR_USED) && !volume->dirs[i].flags & FA_DIR_OPEN)) {
            if (unused == NULL) {
                unused = &volume->dirs[i];
            }
        } else if (IS_SAME_ENTRY(entry, &volume->dirs[i].entry)) {
            return &volume->dirs[i];
        }
    }
    if (unused == NULL) {
        return NULL;
    }
    unused->flags = FA_DIR_USED | FA_DIR_OPEN;
    unused->handles = 0;
    unused->entry = *entry;
    FaChainInit(&unused->chain, NULL, entry->volume, &unused->entry.startCluster);
    return unused;
}

static PF_DIR* GetFreeHandle(FaVolume* volume) {
    u32 i;
    for (i = 0; i < FA_MAX_OPEN_DIRS; i++) {
        if (!(volume->dirHandles[i].flags & FA_DIR_USED)) {
            return &volume->dirHandles[i];
        }
    }
    return NULL;
}

s32 FaDirOpenEntry(FaEntry* entry, FaIterator* iterator, PF_DIR** dir) {
    FaVolume* volume;
    FaDirectory* directory;
    PF_DIR* handle;
    volume = entry->volume;
    *dir = NULL;
    if (!(entry->attributes & FA_ATTRIBUTE_DIRECTORY)) {
        return FA_ERROR_NOT_DIRECTORY;
    }
    directory = FaDirGet(volume, entry);
    if (directory == NULL) {
        return FA_ERROR_TOO_MANY_OPEN;
    }
    handle = GetFreeHandle(volume);
    if (handle == NULL) {
        return FA_ERROR_NO_HANDLE;
    }
    handle->directory = directory;
    handle->flags = FA_DIR_USED;
    FaHintInit(&handle->hint);
    handle->cursor.physicalIndex = 0;
    handle->cursor.logicalIndex = 0;
    handle->cursor.seekIndex = 0;
    directory->handles++;
    *dir = handle;
    return 0;
}

s32 FaDirDoOpen(FaVolume* volume, FaString* path, PF_DIR** dir) {
    s32 error;
    FaDirectory* directory;
    PF_DIR* handle;
    FaEntry entry;
    FaIterator iterator;
    if (IS_SLASH_AT(path, 0) && IS_AT(path, "", 1, 1)) {
        error = FaEntryGetRoot(volume, &entry);
        if (error != 0) {
            return error;
        }
    } else if (FaStringGetLength(path, FA_POSITION_START) == 2 && IS_AT(path, ":", 1, 1)) {
        FaVolumeGetCurrentDir(volume, &entry);
    } else if (FaStringGetLength(path, FA_POSITION_START) == 3 && IS_AT(path, ":", 1, 1) && IS_SLASH_AT(path, 2)) {
        error = FaEntryGetRoot(volume, &entry);
        if (error != 0) {
            return error;
        }
    } else {
        if (IS_AT(path, ":", 1, 1) && IS_SLASH_AT(path, 2)) {
            FaStringSkip(path, 2);
        }
        error = FaPathGetEntry(&iterator, &entry, volume, path, FALSE);
        if (error != 0) {
            return error;
        }
        if (!(entry.attributes & FA_ATTRIBUTE_DIRECTORY)) {
            return FA_ERROR_NAME;
        }
    }
    directory = FaDirGet(volume, &entry);
    if (directory == NULL) {
        return FA_ERROR_TOO_MANY_OPEN;
    }
    handle = GetFreeHandle(volume);
    if (handle == NULL) {
        return FA_ERROR_NO_HANDLE;
    }
    handle->directory = directory;
    handle->flags = FA_DIR_USED;
    FaHintInit(&handle->hint);
    handle->cursor.physicalIndex = 0;
    handle->cursor.logicalIndex = 0;
    handle->cursor.seekIndex = 0;
    directory->handles++;
    *dir = handle;
    return 0;
}

s32 FaDirDoRead(PF_DIR* dir, PF_DIRENT* result) {
    s32 error;
    u32 skips;
    FaEntry entry;
    FaChain chain;
    FaHint hint;
    FaString pattern;
    u32 skippedEntries;
    u32 position;
    FaChainInit(&chain, &hint, dir->directory->chain.volume, &dir->directory->entry.startCluster);
    skips = dir->cursor.seekIndex;
    if (dir->cursor.logicalIndex <= skips) {
        skips -= dir->cursor.logicalIndex;
    } else if (dir->cursor.logicalIndex > skips) {
        dir->cursor.physicalIndex = 0;
        dir->cursor.logicalIndex = 0;
    }
    do {
        FaStringInit(&pattern, (const s8*)"*", FA_ENCODING_NARROW);
        FaStringSetMark(&pattern, NULL);
        error = FaEntryFindPosition(&chain, &entry, dir->cursor.physicalIndex, &pattern, FA_ATTRIBUTE_ANY, 0,
                                    &skippedEntries, &position);
        if (error != 0) {
            return error;
        }
        dir->cursor.physicalIndex = position + 1;
        dir->cursor.logicalIndex++;
    } while (skips-- != 0);
    dir->cursor.seekIndex = dir->cursor.logicalIndex;

    FaStrCopy(result->shortName, entry.shortName);
    if (entry.longName[0] != 0) {
        FaPathToNarrow(result->longName, entry.longName);
    } else {
        result->longName[0] = 0;
    }
    return 0;
}

static void WriteDot(u8* data) {
    s32 i;
    *data = '.';
    for (i = 1; i < 11; i++) {
        data[i] = ' ';
    }
}

static void WriteDotDot(u8* data) {
    s32 i;
    data[0] = '.';
    data[1] = '.';
    for (i = 2; i < 11; i++) {
        data[i] = ' ';
    }
}

// With `dta` a search can go on after the new directory
s32 FaDirDoCreate(FaVolume* volume, FaString* path, u32 mode, PF_DTA* dta) {
    u8 checksum;
    u32 sectors;
    u32* nextSector;
    u32 i;
    u16 length;
    u8 longEntries;
    u32 cluster;
    u32 entrySector;
    u16 entryOffset;
    s32 error;
    FaEntry parent;
    FaEntry entry;
    s8 narrowName[512];
    FaIterator iterator;
    FaChain chain;
    u8 data[FA_ENTRY_SIZE];
    FaString directory;
    FaString name;
    FaHint hint;
    u32 nextSectors[2];
    u32 isFound;
    u32 isCached;
    PF_CACHE_PAGE* page;
    u32 sector;
    u32 doneSize;
    u32 position;
    longEntries = 0;
    sector = 0;
    error = FaPathSplit(path, &directory, &name);
    if (error != 0) {
        return error;
    }
    error = FaPathGetEntry(&iterator, &parent, volume, &directory, TRUE);
    if (error != 0) {
        return error;
    }
    if (!(parent.attributes & FA_ATTRIBUTE_DIRECTORY)) {
        return FA_ERROR_NOT_DIRECTORY;
    }
    length = FaStringGetLength(&name, FA_POSITION_START);
    if (length + parent.pathLength > MAX_PATH_LENGTH) {
        return FA_ERROR_PATH;
    }
    if (length > 255) {
        return FA_ERROR_NAME;
    }
    if (FaStringGetEncoding(&name) == FA_ENCODING_UNICODE) {
        FaPathToNarrow(narrowName, (const u16*)FaStringGetPosition(&name, FA_POSITION_START));
    }
    FaStringSetMark(&name, narrowName);
    if (dta != NULL) {
        dta->file = NULL;
        dta->directory = NULL;
        dta->startCluster = parent.startCluster;
        dta->volume = parent.volume;
        dta->required = FA_ATTRIBUTE_DIRECTORY;
        if (FaStringGetEncoding(&name) == FA_ENCODING_NARROW) {
            FaPathCopyPattern(dta->pattern, NULL, &name);
            dta->status |= FA_SEARCH_NARROW;
        } else {
            FaPathCopyPattern(dta->pattern, dta->widePattern, &name);
            dta->status |= FA_SEARCH_UNICODE;
        }
    }

    FaChainInit(&chain, &hint, volume, &parent.startCluster);
    iterator.chain = chain;
    FaChainReset(&iterator.chain, &parent.startCluster);
    error = FaIteratorInit(&iterator, 0);
    if (error != 0) {
        return error;
    }
    error = FaIteratorFindPath(&iterator, &entry, &name, FA_ATTRIBUTE_DIRECTORY, 0, &isFound);
    if (error != 0) {
        return error;
    }
    if (isFound) {
        return FA_ERROR_EXISTS;
    }
    error = FaPathMakeShortName(entry.shortName, &name);
    if (error != 0 && entry.shortName[0] == 0) {
        return FA_ERROR_NAME;
    }
    if (error != 0) {
        error = FaEntrySetTail(&parent, entry.shortName);
        if (error != 0) {
            return error;
        }
        if (FaStringGetEncoding(&name) == FA_ENCODING_NARROW) {
            length = FaPathToUnicode(entry.longName, FaStringGetPosition(&name, FA_POSITION_START));
        } else {
            FaWideCopy(entry.longName, (const u16*)FaStringGetPosition(&name, FA_POSITION_START));
        }
    } else {
        entry.longName[0] = 0;
    }
    entry.startCluster = 0;
    entry.fileSize = 0;
    entry.volume = volume;
    entry.lowerCaseFlags = 0;
    entry.attributes = FA_ATTRIBUTE_DIRECTORY;
    entry.createTimeMs = FaGetEntryTime(&entry.createDate, &entry.createTime);
    entry.accessDate = entry.createDate;
    entry.writeTime = entry.createTime;
    entry.writeDate = entry.createDate;
    entryOffset = entry.offset;
    if (entry.longName[0] != 0 && !(entry.lowerCaseFlags & FA_CASE)) {
        longEntries = (length % (u32)FA_LONG_ENTRY_CHARS != 0 ? 1 : 0) + length / (u32)FA_LONG_ENTRY_CHARS;
        error = FaEntryAllocatePosition(&entry, longEntries + 1, &chain, nextSectors, &name, &position);
        if (error != 0) {
            return error;
        }
        if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE) {
            FaPathSetIndex(entry.shortName, position);
        }
    } else {
        error = FaEntryAllocatePosition(&entry, 1, &chain, nextSectors, &name, &position);
        if (error != 0) {
            return error;
        }
    }

    FaChainReset(&chain, &entry.startCluster);
    error = FaChainGetSector(&chain, 0, TRUE, &sector);
    if (error != 0) {
        return error;
    }
    if (sector == FA_UNKNOWN) {
        return FA_ERROR_FULL;
    }
    cluster = chain.hint->cluster;
    if (volume->layout.type == FAT32 && *iterator.chain.startAddress == volume->layout.rootCluster &&
        entryOffset == 0 && cluster == volume->layout.rootCluster) {
        // The first cluster is the one of the root
        iterator.chain = chain;
        error = FaIteratorInit(&iterator, longEntries);
        if (error != 0) {
            return error;
        }
        if (iterator.data[0] == FA_ENTRY_END) {
            FaChainReset(&chain, &entry.startCluster);
            *chain.startAddress = 0;
            chain.hint->cluster = 0;
            cluster = volume->layout.rootCluster + 1;
            error = FaChainGetSector(&chain, 0, TRUE, &sector);
            if (error != 0) {
                return error;
            }
        }
    }

    error = FaCacheGetDataPage(volume, FA_UNKNOWN, &page, &isCached);
    if (error != 0) {
        return error;
    }
    FaFill(page->data, 0, volume->layout.sectorSize);
    for (sectors = volume->layout.clusterSectors; sectors != 0; sectors--) {
        if (sectors == 1) {
            WriteDot(page->data);
            FaEntryWriteFields(page->data, &entry);
            WriteDotDot(page->data + FA_ENTRY_SIZE);
            if (parent.sector == FA_UNKNOWN) {
                entry.startCluster = 0;
            } else {
                entry.startCluster = parent.startCluster;
            }
            FaEntryWriteFields(page->data + FA_ENTRY_SIZE, &entry);
        }
        error =
            FaSectorWriteData(volume, page->data, sector + sectors - 1, 0, volume->layout.sectorSize, &doneSize, FALSE);
        if (error != 0) {
            break;
        }
        if (doneSize != volume->layout.sectorSize) {
            error = FA_ERROR_IO;
            break;
        }
    }
    FaCacheFreeDataPage(volume, page);
    if (error != 0) {
        return error;
    }

    entry.longNameEntries = longEntries;
    entrySector = entry.sector;
    checksum = FaEntryGetChecksum(&entry);
    if (!(parent.lowerCaseFlags & FA_CASE)) {
        nextSector = nextSectors;
        for (i = longEntries; i >= 1; i--) {
            FaEntryWriteLongName(data, &entry, i, checksum, i == longEntries);
            error = FaSectorWriteData(volume, data, entrySector, entry.offset, FA_ENTRY_SIZE, &doneSize, FALSE);
            if (error != 0) {
                return error;
            }
            if (doneSize != FA_ENTRY_SIZE) {
                return FA_ERROR_IO;
            }
            entry.offset += FA_ENTRY_SIZE;
            if (entry.offset >= volume->layout.sectorSize) {
                entry.offset = 0;
                entrySector = *nextSector++;
            }
        }
        entry.sector = entrySector;
    }
    entry.startCluster = cluster;
    error = FaEntryUpdate(&entry, FALSE);
    if (error != 0) {
        return error;
    }

    if (dta != NULL) {
        dta->index = position + 1;
        FaStrCopy(dta->shortName, entry.shortName);
        if ((dta->status & FA_SEARCH_UNICODE) == FA_SEARCH_UNICODE) {
            FaPathToUnicode(dta->wideShortName, dta->shortName);
        }
        if (entry.longName[0] != 0) {
            if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE) {
                gFaVolumeSet.setting = (gFaVolumeSet.setting & ~FA_ENCODING_MASK) | FA_ENCODING_NARROW;
                FaPathToNarrow(dta->longName, entry.longName);
                gFaVolumeSet.setting = (gFaVolumeSet.setting & ~FA_ENCODING_MASK) | FA_ENCODING_UNICODE;
            } else {
                FaPathToNarrow(dta->longName, entry.longName);
            }
            if ((dta->status & FA_SEARCH_UNICODE) == FA_SEARCH_UNICODE) {
                FaWideCopy(dta->wideLongName, entry.longName);
            }
            dta->ordinal = 1;
            dta->checksum = checksum;
        } else {
            dta->longName[0] = 0;
            if ((dta->status & FA_SEARCH_UNICODE) == FA_SEARCH_UNICODE) {
                dta->wideLongName[0] = 0;
            }
            dta->ordinal = 0;
            dta->checksum = 0;
        }
        dta->fileSize = entry.fileSize;
        dta->writeTime = entry.writeTime;
        dta->writeDate = entry.writeDate;
        dta->attributes = entry.attributes;
        dta->longNameEntries = entry.longNameEntries;
    }
    return 0;
}

s32 FaDirDoChange(FaVolume* volume, FaString* path) {
    s32 error;
    FaEntry entry;
    FaIterator iterator;
    if (IS_SLASH_AT(path, 0) && IS_AT(path, "", 1, 1)) {
        error = FaEntryGetRoot(volume, &entry);
        if (error != 0) {
            return error;
        }
        error = FaVolumeSetCurrentDir(volume, &entry);
        if (error != 0) {
            return error;
        }
        return 0;
    }
    if (FaStringGetLength(path, FA_POSITION_START) == 2 && IS_AT(path, ":", 1, 1)) {
        return 0;
    }
    if (FaStringGetLength(path, FA_POSITION_START) == 3 && IS_AT(path, ":", 1, 1) && IS_SLASH_AT(path, 2)) {
        error = FaEntryGetRoot(volume, &entry);
        if (error != 0) {
            return error;
        }
        error = FaVolumeSetCurrentDir(volume, &entry);
        if (error != 0) {
            return error;
        }
        return 0;
    }
    if (IS_AT(path, ":", 1, 1) && IS_SLASH_AT(path, 2)) {
        FaStringSkip(path, 2);
    }
    error = FaPathGetEntry(&iterator, &entry, volume, path, FALSE);
    if (error != 0) {
        return error;
    }
    if (!(entry.attributes & FA_ATTRIBUTE_DIRECTORY)) {
        return FA_ERROR_NOT_DIRECTORY;
    }
    error = FaVolumeSetCurrentDir(volume, &entry);
    if (error != 0) {
        return error;
    }
    return 0;
}

static u32 IsOpen(FaEntry* entry) {
    FaDirectory* directory;
    u32 i;
    directory = entry->volume->dirs;
    for (i = 0; i < FA_MAX_OPEN_DIRS; i++, directory++) {
        if ((directory->flags & FA_DIR_USED) && (directory->flags & FA_DIR_OPEN) &&
            IS_SAME_ENTRY(entry, &directory->entry)) {
            return TRUE;
        }
    }
    return FALSE;
}

s32 FaDirDoChmod(FaVolume* volume, FaString* path, u8 attributes) {
    s32 error;
    u32 isDirectory;
    FaEntry entry;
    FaIterator iterator;
    FaString directory;
    FaString name;
    u16 time;
    error = FaPathSplit(path, &directory, &name);
    if (error != 0) {
        return error;
    }
    error = FaPathGetEntry(&iterator, &entry, volume, path, FALSE);
    if (error != 0) {
        return error;
    }
    isDirectory = entry.attributes & FA_ATTRIBUTE_DIRECTORY;
    if ((isDirectory && !(attributes & FA_ATTRIBUTE_DIRECTORY)) ||
        (!isDirectory && (attributes & FA_ATTRIBUTE_DIRECTORY))) {
        return FA_ERROR_PARAM;
    }
    if (attributes & FA_ATTRIBUTE_NONE) {
        attributes &= ~FA_ATTRIBUTE_NONE;
    }
    if (isDirectory) {
        if (IsOpen(&entry)) {
            return FA_ERROR_IS_OPEN;
        }
        if ((attributes & FA_ATTRIBUTE_SYSTEM) && (attributes & FA_ATTRIBUTE_LONG_NAME) != FA_ATTRIBUTE_LONG_NAME) {
            return FA_ERROR_PARAM;
        }
        entry.attributes = attributes | FA_ATTRIBUTE_DIRECTORY;
    } else {
        if (FaFileIsOpen(&entry)) {
            return FA_ERROR_IS_OPEN;
        }
        entry.attributes = attributes;
    }
    FaGetEntryTime(&entry.accessDate, &time);
    if (entry.fileSize == 0 && !(entry.attributes & FA_ATTRIBUTE_DIRECTORY)) {
        entry.startCluster = 0;
    }
    error = FaEntryUpdate(&entry, FALSE);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaDirDoRemove(FaVolume* volume, FaString* path) {
    s32 error;
    u32 startCluster;
    FaEntry entry;
    FaIterator iterator;
    FaIterator savedIterator;
    FaChain chain;
    FaString directory;
    FaString name;
    FaHint hint;
    FaHint savedHint;
    u32 isEmpty;
    error = FaPathSplit(path, &directory, &name);
    if (error != 0) {
        return error;
    }
    error = FaPathGetEntry(&iterator, &entry, volume, path, FALSE);
    if (error != 0) {
        return error;
    }
    savedIterator = iterator;
    savedHint = *iterator.chain.hint;
    if (!(entry.attributes & FA_ATTRIBUTE_DIRECTORY) || (entry.attributes & FA_ATTRIBUTE_READ_ONLY)) {
        return FA_ERROR_NOT_DIRECTORY;
    }
    if (IsOpen(&entry)) {
        return FA_ERROR_IS_OPEN;
    }
    if (FaVolumeIsCurrentDir(volume, entry.startCluster) || entry.startCluster == FA_CLUSTER_ROOT ||
        (volume->layout.type == FAT32 && entry.startCluster == volume->layout.rootCluster)) {
        return FA_ERROR_DIRECTORY_IN_USE;
    }
    FaChainInit(&chain, &hint, volume, &entry.startCluster);
    iterator.chain = chain;
    error = FaIteratorInit(&iterator, 0);
    if (error != 0) {
        return error;
    }
    error = FaDirIsEmpty(&iterator, &isEmpty);
    if (error != 0) {
        return error;
    }
    if (!isEmpty) {
        return FA_ERROR_NOT_EMPTY;
    }
    startCluster = entry.startCluster;
    iterator = savedIterator;
    iterator.chain.hint = &savedHint;
    error = FaEntryRemove(&entry, &iterator);
    if (error != 0) {
        return error;
    }
    error = FaChainFree(&iterator.chain, startCluster, FA_UNKNOWN, 0xFFFFFFFF);
    if (error != 0) {
        return error;
    }
    return 0;
}

// The entry of a file that is open can be older than what the library has of it
s32 FaDirDoGetStat(FaVolume* volume, FaString* path, PF_STAT* stat) {
    s32 error;
    s32 i;
    FaEntry entry;
    FaIterator iterator;
    i = 0;
    error = FaPathGetEntry(&iterator, &entry, volume, path, FALSE);
    if (error != 0) {
        return error;
    }
    if (volume->openFiles != 0) {
        for (i = 0; i < FA_MAX_OPEN_FILES; i++) {
            if ((volume->files[i].flags & FA_FILE_USED) && (volume->files[i].flags & FA_FILE_OPEN) &&
                IS_SAME_ENTRY(&entry, &volume->files[i].entry)) {
                stat->fileSize = volume->files[i].entry.fileSize;
                stat->attributes = volume->files[i].entry.attributes;
                stat->writeTime = volume->files[i].entry.writeTime;
                stat->writeDate = volume->files[i].entry.writeDate;
                stat->accessDate = volume->files[i].entry.accessDate;
                stat->createTime = volume->files[i].entry.createTime;
                stat->createDate = volume->files[i].entry.createDate;
                stat->createTimeMs = volume->files[i].entry.createTimeMs;
                break;
            }
        }
    }
    if (volume->openFiles == 0 || i == FA_MAX_OPEN_FILES) {
        if (entry.attributes & FA_ATTRIBUTE_DIRECTORY) {
            stat->fileSize = 0;
        } else {
            stat->fileSize = entry.fileSize;
        }
        stat->attributes = entry.attributes;
        stat->writeTime = entry.writeTime;
        stat->writeDate = entry.writeDate;
        stat->accessDate = entry.accessDate;
        stat->createTime = entry.createTime;
        stat->createDate = entry.createDate;
        stat->createTimeMs = entry.createTimeMs;
    }
    return 0;
}

static u32 IsCurrentDir(FaEntry* entry) {
    FaCurrentDir* current;
    u32 i;
    u32 j;
    for (i = 0; i < FA_MAX_CONTEXTS; i++) {
        if (entry->volume == gFaVolumeSet.currentVolumes[i].volume) {
            current = gFaVolumeSet.currentVolumes[i].volume->currentDirs;
            for (j = 0; j < FA_MAX_CONTEXTS; j++, current++) {
                if ((current->isUsed & 1) && current->entry.startCluster == entry->startCluster) {
                    return TRUE;
                }
            }
        }
    }
    return FALSE;
}

s32 FaDirDoRename(FaVolume* volume, FaString* path, FaString* newPath) {
    FaFile* file;
    s32 error;
    u32 j;
    u32 k;
    u32 i;
    s32 result;
    u32* nextSector;
    u32 sector;
    u32 isLong;
    FaEntry* written;
    u16 firstChar;
    s32 length;
    u32 firstSector;
    FaEntry entry;
    FaEntry newEntry;
    FaEntry parent;
    s8 narrowName[512];
    FaIterator iterator;
    FaIterator newIterator;
    u8 data[FA_ENTRY_SIZE];
    FaString directory;
    FaString oldName;
    FaString newName;
    FaHint hint;
    FaHint newHint;
    u32 nextSectors[2];
    u32 doneSize;
    u32 position;
    u32 isFound;
    u16 time;
    u8 mark[1] = {FA_ENTRY_DELETED};
    result = 0;
    firstChar = 0;
    error = FaPathSplit(path, &directory, &oldName);
    if (error != 0) {
        return error;
    }
    if (FaStringGetEncoding(&oldName) == FA_ENCODING_UNICODE) {
        length = FaStringGetLength(&oldName, FA_POSITION_START);
        if (length > 255) {
            return FA_ERROR_NAME;
        }
        FaPathToNarrow(narrowName, (const u16*)FaStringGetPosition(&oldName, FA_POSITION_START));
    }
    FaStringSetMark(&oldName, narrowName);
    error = FaPathGetEntry(&iterator, &parent, volume, path, TRUE);
    if (error != 0) {
        return error;
    }
    FaChainInit(&iterator.chain, &hint, volume, &iterator.chain.start);
    iterator.chain.start = parent.startCluster;
    error = FaIteratorInit(&iterator, 0);
    if (error != 0) {
        return error;
    }
    error = FaIteratorFindPath(&iterator, &entry, &oldName, FA_ATTRIBUTE_ANY, 0, &isFound);
    if (error != 0) {
        return error;
    }
    if (!isFound) {
        return FA_ERROR_NOT_FOUND;
    }
    if (entry.attributes & FA_ATTRIBUTE_VOLUME) {
        return FA_ERROR_NOT_FOUND;
    }
    if (entry.attributes & FA_ATTRIBUTE_READ_ONLY) {
        return FA_ERROR_READ_ONLY;
    }

    if (IS_AT(newPath, ":", 1, 1) && volume != FaPathGetVolume(newPath)) {
        return FA_ERROR_OTHER_VOLUME;
    }
    error = FaPathSplit(newPath, &directory, &newName);
    if (error != 0) {
        return error;
    }
    if (FaStringGetEncoding(&newName) == FA_ENCODING_UNICODE) {
        length = FaStringGetLength(&newName, FA_POSITION_START);
        if (length > 255) {
            return FA_ERROR_NAME;
        }
        FaPathToNarrow(narrowName, (const u16*)FaStringGetPosition(&newName, FA_POSITION_START));
    }
    FaStringSetMark(&newName, narrowName);
    if (FaStringGetEncoding(&newName) == FA_ENCODING_NARROW) {
        error = FaStrCompare(FaStringGetPosition(&directory, FA_POSITION_START),
                             FaStringGetPosition(&newName, FA_POSITION_START));
    } else {
        error = FaWideCompare((const u16*)FaStringGetPosition(&directory, FA_POSITION_START),
                              (const u16*)FaStringGetPosition(&newName, FA_POSITION_START));
    }
    if (error != 0) {
        error = FaPathGetEntry(&newIterator, &newEntry, volume, newPath, TRUE);
        if (error != 0) {
            return error;
        }
        if (newEntry.startCluster != parent.startCluster) {
            return FA_ERROR_OTHER_DIRECTORY;
        }
    }
    newEntry.startCluster = parent.startCluster;
    FaChainInit(&newIterator.chain, &newHint, volume, &newEntry.startCluster);
    error = FaEntryFind(&newIterator.chain, &newEntry, 0, &newName, FA_ATTRIBUTE_ANY, 0);
    switch (error) {
    case 0:
        return FA_ERROR_EXISTS;
    case FA_ERROR_NOT_FOUND:
        break;
    default:
        return error;
    }

    if (!(entry.attributes & FA_ATTRIBUTE_DIRECTORY)) {
        if (FaFileIsOpen(&entry)) {
            return FA_ERROR_IS_OPEN;
        }
    } else {
        if (IsOpen(&entry)) {
            return FA_ERROR_IS_OPEN;
        }
        if (IsCurrentDir(&entry)) {
            return FA_ERROR_DIRECTORY_IN_USE;
        }
        if (IS_AT(&oldName, "..", 0, 2)) {
            return FA_ERROR_DIRECTORY_IN_USE;
        }
        if (IS_AT(&oldName, ".", 0, 1)) {
            return FA_ERROR_DIRECTORY_IN_USE;
        }
        firstSector = volume->layout.firstDataSector + ((entry.startCluster - 2) << volume->layout.clusterShift);
        file = volume->files;
        for (j = 0; j < FA_MAX_OPEN_FILES; j++, file++) {
            if ((file->flags & FA_FILE_USED) && (file->flags & FA_FILE_OPEN)) {
                if (volume == file->entry.volume && firstSector == file->entry.sector) {
                    return FA_ERROR_IS_OPEN;
                }
                isFound = FALSE;
                error = FaEntryIsInside(&file->entry, entry.startCluster, &isFound);
                if (error != 0) {
                    return error;
                }
                if (isFound) {
                    return FA_ERROR_IS_OPEN;
                }
            }
        }
    }

    length = FaStringGetLength(&newName, FA_POSITION_START);
    if (length + parent.pathLength > MAX_PATH_LENGTH) {
        return FA_ERROR_NAME;
    }
    if (!(entry.attributes & FA_ATTRIBUTE_DIRECTORY) && length > 255) {
        return FA_ERROR_NAME;
    }
    FaCopy(&newEntry, &entry, sizeof(FaEntry));
    isLong = FaPathMakeShortName(newEntry.shortName, &newName);
    if (newEntry.shortName[0] == 0) {
        return FA_ERROR_PATH;
    }
    if (isLong == 0 && entry.longNameEntries == 0) {
        newEntry.longName[0] = 0;
        newEntry.longNameEntries = 0;
        FaGetEntryTime(&newEntry.accessDate, &time);
        error = FaEntryUpdate(&newEntry, TRUE);
        if (error != 0) {
            return error;
        }
    } else {
        if (HAS_LONG_NAME(&entry)) {
            firstChar = entry.longName[0];
            entry.longName[0] = 0;
            for (k = 1; k <= entry.longNameEntries; k++) {
                error = FaIteratorPrevious(&iterator, FALSE);
                if (error != 0) {
                    return error;
                }
                error = FaSectorWriteData(volume, mark, iterator.sector, iterator.offset, 1, &doneSize, FALSE);
                if (error != 0) {
                    return error;
                }
                if (doneSize != 1) {
                    return FA_ERROR_IO;
                }
            }
        }
        error = FaSectorWriteData(volume, mark, entry.sector, entry.offset, 1, &doneSize, FALSE);
        if (error != 0) {
            return error;
        }
        if (doneSize != 1) {
            return FA_ERROR_IO;
        }
        if (volume->cache.mode & FA_CACHE_WRITE_TABLE_THROUGH) {
            error = FaCacheFlushData(volume);
            if (error != 0) {
                return error;
            }
        }

        if (isLong != 0) {
            error = FaEntrySetTail(&parent, newEntry.shortName);
            if (error != 0) {
                return error;
            }
            if (FaStringGetEncoding(&newName) == FA_ENCODING_NARROW) {
                length = FaPathToUnicode(newEntry.longName, FaStringGetPosition(&newName, FA_POSITION_START));
            } else {
                FaWideCopy(newEntry.longName, (const u16*)FaStringGetPosition(&newName, FA_POSITION_START));
            }
            newEntry.longNameEntries = COUNT_LONG_ENTRIES(length);
        } else {
            newEntry.longNameEntries = 0;
        }
        newEntry.lowerCaseFlags = 0;
        FaChainInit(&iterator.chain, &newHint, volume, &parent.startCluster);
        result = FaEntryAllocatePosition(&newEntry, newEntry.longNameEntries + 1, &iterator.chain, nextSectors,
                                         &newName, &position);
        if (result != 0) {
            // Writes the old one again
            if (HAS_LONG_NAME(&entry)) {
                entry.longName[0] = firstChar;
                entry.offset -= (entry.longNameEntries * FA_ENTRY_SIZE) & 0x1FFF;
            }
            written = &entry;
        } else {
            if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE) {
                FaPathSetIndex(newEntry.shortName, position);
            }
            newEntry.checksum = FaEntryGetChecksum(&newEntry);
            FaGetEntryTime(&newEntry.accessDate, &time);
            written = &newEntry;
        }
        if (HAS_LONG_NAME(written)) {
            sector = written->sector;
            nextSector = nextSectors;
            for (i = written->longNameEntries; i >= 1; i--) {
                FaEntryWriteLongName(data, written, i, written->checksum, i == written->longNameEntries);
                error = FaSectorWriteData(volume, data, sector, written->offset, FA_ENTRY_SIZE, &doneSize, FALSE);
                if (error != 0) {
                    return error;
                }
                if (doneSize != FA_ENTRY_SIZE) {
                    return FA_ERROR_IO;
                }
                written->offset += FA_ENTRY_SIZE;
                if (written->offset >= volume->layout.sectorSize) {
                    written->offset = 0;
                    sector = *nextSector++;
                }
            }
            written->sector = sector;
        }
        error = FaEntryUpdate(written, TRUE);
        if (error != 0) {
            return error;
        }
    }
    return result;
}

s32 FaDirDoMove(FaVolume* volume, FaString* path, FaString* newPath) {
    u32* nextSector;
    u16 firstChar;
    u32 cluster;
    s32 error;
    u32 sector;
    u32 isLong;
    s32 length;
    u32 firstSector;
    s32 result;
    FaEntry* written;
    u32 i;
    u32 k;
    u32 j;
    FaFile* file;
    FaEntry entry;
    FaEntry newEntry;
    FaEntry parent;
    s8 narrowName[512];
    FaIterator iterator;
    FaIterator newIterator;
    u8 data[FA_ENTRY_SIZE];
    FaString directory;
    FaString oldName;
    FaString newName;
    FaString pattern;
    FaHint hint;
    FaHint newHint;
    u32 nextSectors[2];
    u32 doneSize;
    u32 position;
    u32 isFound;
    u16 time;
    u8 mark[1] = {FA_ENTRY_DELETED};
    firstChar = 0;
    error = FaPathGetEntry(&iterator, &entry, volume, path, FALSE);
    if (error != 0) {
        return error;
    }
    if (volume != FaPathGetVolume(newPath)) {
        return FA_ERROR_OTHER_VOLUME;
    }
    error = FaPathSplit(newPath, &directory, &newName);
    if (error != 0) {
        return error;
    }
    if (FaStringGetEncoding(&newName) == FA_ENCODING_UNICODE) {
        length = FaStringGetLength(&newName, FA_POSITION_START);
        if (length > 255) {
            return FA_ERROR_NAME;
        }
        FaPathToNarrow(narrowName, (const u16*)FaStringGetPosition(&newName, FA_POSITION_START));
    }
    FaStringSetMark(&newName, narrowName);
    error = FaPathGetEntry(&newIterator, &parent, volume, newPath, TRUE);
    if (error != 0) {
        return error;
    }
    newEntry.startCluster = parent.startCluster;
    FaChainInit(&newIterator.chain, &newHint, volume, &newEntry.startCluster);
    error = FaEntryFind(&newIterator.chain, &newEntry, 0, &newName, FA_ATTRIBUTE_ANY, 0);
    switch (error) {
    case 0:
        if (newEntry.sector == entry.sector && newEntry.offset == entry.offset) {
            return 0;
        }
        return FA_ERROR_EXISTS;
    case FA_ERROR_NOT_FOUND:
        break;
    default:
        return error;
    }

    if (!(entry.attributes & FA_ATTRIBUTE_DIRECTORY)) {
        if (FaFileIsOpen(&entry)) {
            return FA_ERROR_IS_OPEN;
        }
    } else {
        if (IsOpen(&entry)) {
            return FA_ERROR_IS_OPEN;
        }
        if (IsCurrentDir(&entry)) {
            return FA_ERROR_DIRECTORY_IN_USE;
        }
        error = FaPathSplit(path, &directory, &oldName);
        if (error != 0) {
            return error;
        }
        if (IS_AT(&oldName, "..", 0, 2)) {
            return FA_ERROR_PARAM;
        }
        if (IS_AT(&oldName, ".", 0, 1)) {
            return FA_ERROR_PARAM;
        }
        firstSector = volume->layout.firstDataSector + ((entry.startCluster - 2) << volume->layout.clusterShift);
        file = volume->files;
        for (j = 0; j < FA_MAX_OPEN_FILES; j++, file++) {
            if ((file->flags & FA_FILE_USED) && (file->flags & FA_FILE_OPEN)) {
                if (volume == file->entry.volume && firstSector == file->entry.sector) {
                    return FA_ERROR_IS_OPEN;
                }
                isFound = FALSE;
                error = FaEntryIsInside(&file->entry, entry.startCluster, &isFound);
                if (error != 0) {
                    return error;
                }
                if (isFound) {
                    return FA_ERROR_IS_OPEN;
                }
            }
        }

        // A directory can't go inside itself: looks at the parents of the new place up to the root
        newEntry.startCluster = parent.startCluster;
        for (;;) {
            if (newEntry.startCluster <= FA_CLUSTER_ROOT) {
                break;
            }
            FaChainInit(&newIterator.chain, &newHint, volume, &newEntry.startCluster);
            FaStringInit(&pattern, (const s8*)"..", FA_ENCODING_NARROW);
            FaStringSetMark(&pattern, NULL);
            error = FaEntryFind(&newIterator.chain, &newEntry, 0, &pattern, FA_ATTRIBUTE_ANY, 0);
            if (error != 0) {
                return error;
            }
            cluster = newEntry.startCluster;
            if (cluster <= FA_CLUSTER_ROOT) {
                break;
            }
            FaChainReset(&newIterator.chain, &newEntry.startCluster);
            error = FaIteratorInit(&newIterator, 0);
            if (error != 0) {
                return error;
            }
            error = FaIteratorFindCluster(&newIterator, &newEntry, cluster, &isFound);
            if (error == 0) {
                if (newEntry.startCluster == entry.startCluster) {
                    return FA_ERROR_PARAM;
                }
            } else {
                return error;
            }
        }
    }

    length = FaStringGetLength(&newName, FA_POSITION_START);
    if (length + parent.pathLength > MAX_PATH_LENGTH) {
        return FA_ERROR_NAME;
    }
    if (!(entry.attributes & FA_ATTRIBUTE_DIRECTORY) && length > 255) {
        return FA_ERROR_NAME;
    }
    FaCopy(&newEntry, &entry, sizeof(FaEntry));
    isLong = FaPathMakeShortName(newEntry.shortName, &newName);
    if (newEntry.shortName[0] == 0) {
        return FA_ERROR_PATH;
    }
    if (HAS_LONG_NAME(&entry)) {
        firstChar = entry.longName[0];
        entry.longName[0] = 0;
        for (k = 1; k <= entry.longNameEntries; k++) {
            error = FaIteratorPrevious(&iterator, FALSE);
            if (error != 0) {
                return error;
            }
            error = FaSectorWriteData(volume, mark, iterator.sector, iterator.offset, 1, &doneSize, FALSE);
            if (error != 0) {
                return error;
            }
            if (doneSize != 1) {
                return FA_ERROR_IO;
            }
        }
    }
    error = FaSectorWriteData(volume, mark, entry.sector, entry.offset, 1, &doneSize, FALSE);
    if (error != 0) {
        return error;
    }
    if (doneSize != 1) {
        return FA_ERROR_IO;
    }
    if (volume->cache.mode & FA_CACHE_WRITE_TABLE_THROUGH) {
        error = FaCacheFlushData(volume);
        if (error != 0) {
            return error;
        }
    }

    if (isLong != 0) {
        error = FaEntrySetTail(&parent, newEntry.shortName);
        if (error != 0) {
            return error;
        }
        if (FaStringGetEncoding(&newName) == FA_ENCODING_NARROW) {
            length = FaPathToUnicode(newEntry.longName, FaStringGetPosition(&newName, FA_POSITION_START));
        } else {
            FaWideCopy(newEntry.longName, (const u16*)FaStringGetPosition(&newName, FA_POSITION_START));
        }
        newEntry.longNameEntries = COUNT_LONG_ENTRIES(length);
    } else {
        newEntry.longNameEntries = 0;
    }
    newEntry.lowerCaseFlags = 0;
    FaChainInit(&newIterator.chain, &hint, volume, &parent.startCluster);
    result = FaEntryAllocatePosition(&newEntry, newEntry.longNameEntries + 1, &newIterator.chain, nextSectors,
                                     &newName, &position);
    if (result != 0) {
        // Writes the old one again
        if (HAS_LONG_NAME(&entry)) {
            entry.longName[0] = firstChar;
            entry.offset -= (entry.longNameEntries * FA_ENTRY_SIZE) & 0x1FFF;
        }
        written = &entry;
    } else {
        if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE) {
            FaPathSetIndex(newEntry.shortName, position);
        }
        newEntry.checksum = FaEntryGetChecksum(&newEntry);
        FaGetEntryTime(&newEntry.accessDate, &time);
        written = &newEntry;

        // The `..` of the directory
        if (entry.attributes & FA_ATTRIBUTE_DIRECTORY) {
            FaChainInit(&iterator.chain, &hint, volume, &entry.startCluster);
            FaStringInit(&pattern, (const s8*)"..", FA_ENCODING_NARROW);
            FaStringSetMark(&pattern, NULL);
            error = FaEntryFind(&iterator.chain, &entry, 0, &pattern, FA_ATTRIBUTE_ANY, 0);
            if (error != 0) {
                return error;
            }
            if (parent.startCluster <= FA_CLUSTER_ROOT || (parent.startCluster == 2 && volume->layout.type == FAT32)) {
                entry.startCluster = 0;
            } else {
                entry.startCluster = parent.startCluster;
            }
            error = FaEntryUpdate(&entry, TRUE);
            if (error != 0) {
                return error;
            }
            if (volume->cache.mode & FA_CACHE_WRITE_TABLE_THROUGH) {
                error = FaCacheFlushData(volume);
                if (error != 0) {
                    return error;
                }
            }
        }
    }
    if (HAS_LONG_NAME(written)) {
        sector = written->sector;
        nextSector = nextSectors;
        for (i = written->longNameEntries; i >= 1; i--) {
            FaEntryWriteLongName(data, written, i, written->checksum, i == written->longNameEntries);
            error = FaSectorWriteData(volume, data, sector, written->offset, FA_ENTRY_SIZE, &doneSize, FALSE);
            if (error != 0) {
                return error;
            }
            if (doneSize != FA_ENTRY_SIZE) {
                return FA_ERROR_IO;
            }
            written->offset += FA_ENTRY_SIZE;
            if (written->offset >= volume->layout.sectorSize) {
                written->offset = 0;
                sector = *nextSector++;
            }
        }
        written->sector = sector;
    }
    error = FaEntryUpdate(written, TRUE);
    if (error != 0) {
        result = error;
    }
    return result;
}

s32 FaSearchDoNext(PF_DTA* dta) {
    s32 error;
    s32 i;
    FaEntry entry;
    FaChain chain;
    FaHint hint;
    FaString pattern;
    u32 skippedEntries;
    u32 position;
    skippedEntries = 0;
    position = 0;
    i = 0;
    if ((dta->status & FA_SEARCH_NARROW) == FA_SEARCH_NARROW) {
        error = FaStringInit(&pattern, dta->pattern, FA_ENCODING_NARROW);
    } else {
        error = FaStringInit(&pattern, (const s8*)dta->widePattern, FA_ENCODING_UNICODE);
    }
    if (error != 0) {
        return error;
    }
    FaStringSetMark(&pattern, dta->pattern);
    while (position < FA_MAX_ENTRIES) {
        if (dta->index >= FA_MAX_ENTRIES) {
            return FA_ERROR_PARAM;
        }
        entry.startCluster = dta->startCluster;
        FaChainInit(&chain, &hint, dta->volume, &entry.startCluster);
        error = FaEntryFindPosition(&chain, &entry, dta->index, &pattern, dta->required, 0, &skippedEntries, &position);
        if (error != 0) {
            return error;
        }
        dta->index = position + 1;
        if (position == FA_MAX_ENTRIES) {
            return FA_ERROR_NOT_FOUND;
        }
        break;
    }

    FaStrCopy(dta->shortName, entry.shortName);
    if ((dta->status & FA_SEARCH_UNICODE) == FA_SEARCH_UNICODE) {
        FaPathToUnicode(dta->wideShortName, dta->shortName);
    }
    if (entry.longName[0] != 0) {
        if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE) {
            gFaVolumeSet.setting = (gFaVolumeSet.setting & ~FA_ENCODING_MASK) | FA_ENCODING_NARROW;
            FaPathToNarrow(dta->longName, entry.longName);
            gFaVolumeSet.setting = (gFaVolumeSet.setting & ~FA_ENCODING_MASK) | FA_ENCODING_UNICODE;
        } else {
            FaPathToNarrow(dta->longName, entry.longName);
        }
        if ((dta->status & FA_SEARCH_UNICODE) == FA_SEARCH_UNICODE) {
            FaWideCopy(dta->wideLongName, entry.longName);
        }
    } else {
        dta->longName[0] = 0;
        if ((dta->status & FA_SEARCH_UNICODE) == FA_SEARCH_UNICODE) {
            dta->wideLongName[0] = 0;
        }
    }
    if (dta->volume->openFiles != 0) {
        for (i = 0; i < FA_MAX_OPEN_FILES; i++) {
            if ((dta->volume->files[i].flags & FA_FILE_USED) && (dta->volume->files[i].flags & FA_FILE_OPEN) &&
                IS_SAME_ENTRY(&entry, &dta->volume->files[i].entry)) {
                dta->fileSize = dta->volume->files[i].entry.fileSize;
                dta->writeTime = dta->volume->files[i].entry.writeTime;
                dta->writeDate = dta->volume->files[i].entry.writeDate;
                dta->attributes = dta->volume->files[i].entry.attributes;
                dta->longNameEntries = dta->volume->files[i].entry.longNameEntries;
                dta->ordinal = dta->volume->files[i].entry.ordinal;
                dta->checksum = dta->volume->files[i].entry.checksum;
                break;
            }
        }
    }
    if (dta->volume->openFiles == 0 || i == FA_MAX_OPEN_FILES) {
        dta->fileSize = entry.fileSize;
        dta->writeTime = entry.writeTime;
        dta->writeDate = entry.writeDate;
        dta->attributes = entry.attributes;
        dta->longNameEntries = entry.longNameEntries;
        dta->ordinal = entry.ordinal;
        dta->checksum = entry.checksum;
    }
    return 0;
}

s32 FaSearchDoFirst(FaVolume* volume, FaString* path, u8 required, PF_DTA* dta) {
    s32 error;
    FaEntry entry;
    FaIterator iterator;
    FaString directory;
    FaString name;
    error = FaPathSplitPattern(path, &directory, &name);
    if (error != 0) {
        return error;
    }
    error = FaPathGetParent(&iterator, &entry, volume, &directory);
    if (error != 0) {
        return error;
    }
    if (!(entry.attributes & FA_ATTRIBUTE_DIRECTORY)) {
        return FA_ERROR_NOT_DIRECTORY;
    }
    dta->startCluster = entry.startCluster;
    dta->index = 0;
    dta->volume = entry.volume;
    dta->required = required;
    dta->status = 0;
    if (FaStringGetEncoding(&name) == FA_ENCODING_NARROW) {
        FaPathCopyPattern(dta->pattern, NULL, &name);
        dta->status |= FA_SEARCH_NARROW;
    } else {
        FaPathCopyPattern(dta->pattern, dta->widePattern, &name);
        dta->status |= FA_SEARCH_UNICODE;
    }
    return FaSearchDoNext(dta);
}

s32 FaSearchChmod(PF_DTA* dta, FaEntry* entry, u32 mode, u8 attributes) {
    s32 error;
    u16 time;
    if (attributes & FA_ATTRIBUTE_NONE) {
        attributes &= ~FA_ATTRIBUTE_NONE;
    }
    if (entry->attributes & FA_ATTRIBUTE_DIRECTORY) {
        if (attributes & FA_ATTRIBUTE_SYSTEM) {
            return FA_ERROR_PARAM;
        }
        if (IsOpen(entry)) {
            return FA_ERROR_IS_OPEN;
        }
        entry->attributes = attributes | FA_ATTRIBUTE_DIRECTORY;
    } else {
        if (attributes & FA_ATTRIBUTE_DIRECTORY) {
            return FA_ERROR_PARAM;
        }
        if (FaFileIsOpen(entry)) {
            return FA_ERROR_IS_OPEN;
        }
        entry->attributes = attributes;
    }
    FaGetEntryTime(&entry->accessDate, &time);
    error = FaEntryUpdate(entry, FALSE);
    if (error != 0) {
        return error;
    }
    if (!(mode & FA_EXEC_BY_INDEX)) {
        dta->attributes = entry->attributes;
    }
    error = FaCacheFlushOwner(entry->volume, NULL);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaSearchRemove(PF_DTA* dta, FaEntry* entry, FaIterator* iterator) {
    s32 error;
    u32 startCluster;
    u32 size;
    FaIterator savedIterator;
    FaHint savedHint;
    u32 isEmpty;
    if (entry->attributes & FA_ATTRIBUTE_READ_ONLY) {
        return FA_ERROR_READ_ONLY;
    }
    if (entry->attributes & FA_ATTRIBUTE_DIRECTORY) {
        if (FaVolumeIsCurrentDir(entry->volume, entry->startCluster) || entry->startCluster == FA_CLUSTER_ROOT ||
            (entry->volume->layout.type == FAT32 && entry->startCluster == entry->volume->layout.rootCluster)) {
            return FA_ERROR_DIRECTORY_IN_USE;
        }
        if (IsOpen(entry)) {
            return FA_ERROR_IS_OPEN;
        }
        savedIterator = *iterator;
        savedHint = *iterator->chain.hint;
        FaChainReset(&iterator->chain, &entry->startCluster);
        error = FaIteratorInit(iterator, 0);
        if (error != 0) {
            return error;
        }
        error = FaDirIsEmpty(iterator, &isEmpty);
        if (error != 0) {
            return error;
        }
        if (!isEmpty) {
            return FA_ERROR_NOT_EMPTY;
        }
        *iterator = savedIterator;
        iterator->chain.hint = &savedHint;
        size = 0xFFFFFFFF;
    } else {
        if (FaFileIsOpen(entry)) {
            return FA_ERROR_IS_OPEN;
        }
        size = entry->fileSize;
    }
    entry->longNameEntries = dta->longNameEntries;
    entry->ordinal = dta->ordinal;
    entry->checksum = dta->checksum;
    startCluster = entry->startCluster;
    error = FaEntryRemove(entry, iterator);
    if (error != 0) {
        return error;
    }
    error = FaChainFree(&iterator->chain, startCluster, FA_UNKNOWN, size);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaSearchOpen(PF_DTA* dta, FaEntry* entry, FaIterator* iterator, u32 mode, u8 openMode) {
    s32 error;
    s8 name[13];
    if (mode & FA_EXEC_BY_INDEX) {
        entry->longNameEntries = dta->longNameEntries;
        entry->ordinal = dta->ordinal;
        entry->checksum = dta->checksum;
        if (iterator->data[FA_OFFSET_CASE] & FA_CASE) {
            FaPathRestoreCase(entry->shortName, name, iterator->data[FA_OFFSET_CASE]);
            FaPathToUnicode(entry->longName, name);
        } else {
            error = FaIteratorGetLongName(iterator, entry);
            if (error != 0) {
                return error;
            }
        }
    }
    error = FaFileOpenEntry(entry, iterator, openMode, &dta->file);
    if (error != 0) {
        return error;
    }
    dta->volume->openFiles++;
    return 0;
}

s32 FaSearchOpenDir(PF_DTA* dta, FaEntry* entry, FaIterator* iterator, u32 mode) {
    s32 error;
    s8 name[13];
    if (mode & FA_EXEC_BY_INDEX) {
        entry->longNameEntries = dta->longNameEntries;
        entry->ordinal = dta->ordinal;
        entry->checksum = dta->checksum;
        if (iterator->data[FA_OFFSET_CASE] & FA_CASE) {
            FaPathRestoreCase(entry->shortName, name, iterator->data[FA_OFFSET_CASE]);
            FaPathToUnicode(entry->longName, name);
        } else {
            error = FaIteratorGetLongName(iterator, entry);
            if (error != 0) {
                return error;
            }
        }
    }
    error = FaDirOpenEntry(entry, iterator, &dta->directory);
    if (error != 0) {
        return error;
    }
    dta->volume->openDirs++;
    return 0;
}

s32 FaSearchDoExec(PF_DTA* dta, u32 mode, u8 param) {
    s32 error;
    u32 index;
    FaEntry entry;
    FaIterator iterator;
    FaChain chain;
    FaHint hint;
    u8 dots[11];
    FaString pattern;
    FaString longName;
    u32 isFound;
    if ((mode & FA_EXEC_CHMOD) || (mode & FA_EXEC_REMOVE) || (mode & FA_EXEC_OPEN) || (mode & FA_EXEC_OPEN_DIRECTORY)) {
        if ((mode & FA_EXEC_CHMOD) || (mode & FA_EXEC_REMOVE) || ((mode & FA_EXEC_OPEN) && param != FA_OPEN_READ)) {
            error = FaVolumeCheckWrite(dta->volume);
            if (error != 0) {
                return error;
            }
        }
        entry.shortName[0] = 0;
        entry.startCluster = dta->startCluster;
        FaChainInit(&chain, &hint, dta->volume, &entry.startCluster);
        iterator.chain = chain;
        index = dta->index - 1;
        if (!(mode & FA_EXEC_BY_INDEX)) {
            index -= dta->longNameEntries;
        }
        error = FaIteratorInit(&iterator, index);
        if (error != 0) {
            return error;
        }

        if (!(mode & FA_EXEC_BY_INDEX)) {
            if ((dta->status & FA_SEARCH_NARROW) == FA_SEARCH_NARROW) {
                error = FaStringInit(&pattern, dta->shortName, FA_ENCODING_NARROW);
            } else if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE) {
                error = FaStringInit(&pattern, (const s8*)dta->wideLongName, FA_ENCODING_UNICODE);
            } else {
                error = FaStringInit(&pattern, (const s8*)dta->wideShortName, FA_ENCODING_UNICODE);
            }
            if (error != 0) {
                return error;
            }
            if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE) {
                FaStringSetMark(&pattern, dta->longName);
            } else {
                FaStringSetMark(&pattern, dta->shortName);
            }
            error = FaIteratorFind(&iterator, &entry, &pattern, FA_ATTRIBUTE_ANY, 0, &isFound);
            if (error != 0) {
                return error;
            }
            if ((dta->status & FA_SEARCH_UNICODE) != FA_SEARCH_UNICODE ||
                (gFaVolumeSet.setting & FA_ENCODING_UNICODE) != FA_ENCODING_UNICODE) {
                if (FaPathCompareShort(entry.shortName, &pattern, TRUE) != 0) {
                    return FA_ERROR_NOT_FOUND;
                }
            }
            error = FaStringInit(&longName, dta->longName, FA_ENCODING_NARROW);
            if (error != 0) {
                return error;
            }
            FaStringSetMark(&longName, dta->longName);
            if (FaPathCompareLong(entry.longName, &longName) != 0) {
                return FA_ERROR_NOT_FOUND;
            }
        } else {
            if (iterator.data[0] == FA_ENTRY_END || iterator.data[0] == FA_ENTRY_DELETED) {
                return FA_ERROR_NOT_FOUND;
            }
            if (!(mode & FA_EXEC_OPEN_DIRECTORY) &&
                (iterator.data[FA_OFFSET_ATTRIBUTES] & (FA_ATTRIBUTE_VOLUME | FA_ATTRIBUTE_DIRECTORY))) {
                return FA_ERROR_NOT_FOUND;
            }
            if ((mode & FA_EXEC_OPEN_DIRECTORY) && (!(iterator.data[FA_OFFSET_ATTRIBUTES] & FA_ATTRIBUTE_DIRECTORY) ||
                                                    (iterator.data[FA_OFFSET_ATTRIBUTES] & FA_ATTRIBUTE_VOLUME))) {
                return FA_ERROR_NOT_DIRECTORY;
            }
            error = FaIteratorGetEntry(&iterator, &entry);
            if (error != 0) {
                return error;
            }
        }

        WriteDot(dots);
        if (FaStrCompareN(entry.shortName, (const s8*)dots, 1) == 0) {
            return FA_ERROR_DIRECTORY_IN_USE;
        }
        WriteDotDot(dots);
        if (FaStrCompareN(entry.shortName, (const s8*)dots, 2) == 0) {
            return FA_ERROR_DIRECTORY_IN_USE;
        }
        if (mode & FA_EXEC_CHMOD) {
            error = FaSearchChmod(dta, &entry, mode, param);
        } else if (mode & FA_EXEC_REMOVE) {
            error = FaSearchRemove(dta, &entry, &iterator);
        } else if (mode & FA_EXEC_OPEN) {
            error = FaSearchOpen(dta, &entry, &iterator, mode, param);
        } else if (mode & FA_EXEC_OPEN_DIRECTORY) {
            error = FaSearchOpenDir(dta, &entry, &iterator, mode);
        }
    } else {
        return FA_ERROR_PARAM;
    }
    return error;
}

void FaDirFinalizeAll(FaVolume* volume) {
    u16 i;
    for (i = 0; i < FA_MAX_OPEN_DIRS; i++) {
        volume->dirs[i].flags = 0;
        FaChainFinalize(&volume->dirs[i].chain);
    }
    for (i = 0; i < FA_MAX_OPEN_DIRS; i++) {
        volume->dirHandles[i].flags &= ~FA_DIR_USED;
    }
    volume->openDirs = 0;
}

s32 FaSearchFirst(FaString* path, u8 required, PF_DTA* dta) {
    FaVolume* volume;
    s32 error;
    volume = FaPathGetVolume(path);
    error = FaVolumeCheckRead(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    error = FaSearchDoFirst(volume, path, required, dta);
    if (error != 0) {
        dta->volume = NULL;
        SET_ERROR(volume, error);
    }
    return error;
}

int PFDIR_fsnext(PF_DTA* dta) {
    FaVolume* volume;
    s32 error;
    volume = dta->volume;
    error = FaVolumeCheckRead(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    error = FaSearchDoNext(dta);
    if (error != 0) {
        SET_ERROR(volume, error);
    }
    return error;
}

int PFDIR_fsexec(PF_DTA* dta, u32 mode, u8 param) {
    FaVolume* volume;
    s32 error;
    volume = dta->volume;
    error = FaVolumeCheckRead(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    volume->cache.owner = NULL;
    error = FaSearchDoExec(dta, mode, param);
    if (error != 0) {
        SET_ERROR(volume, error);
    } else {
        error = FaCacheFlushTable(volume);
        if (error != 0) {
            SET_ERROR(volume, error);
        }
    }
    volume->cache.owner = NULL;
    return error;
}

s32 FaDirGetStat(FaString* path, PF_STAT* stat) {
    FaVolume* volume;
    s32 error;
    volume = FaPathGetVolume(path);
    error = FaVolumeCheckRead(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    error = FaDirDoGetStat(volume, path, stat);
    if (error != 0) {
        SET_ERROR(volume, error);
    }
    return error;
}

s32 FaDirRename(FaString* path, FaString* newPath) {
    FaVolume* volume;
    s32 error;
    volume = FaPathGetVolume(path);
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    volume->cache.owner = NULL;
    error = FaDirDoRename(volume, path, newPath);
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

s32 FaDirMove(FaString* path, FaString* newPath) {
    FaVolume* volume;
    s32 error;
    volume = FaPathGetVolume(path);
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    volume->cache.owner = NULL;
    error = FaDirDoMove(volume, path, newPath);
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

s32 FaDirOpen(FaString* path, PF_DIR** dir) {
    FaVolume* volume;
    s32 error;
    volume = FaPathGetVolume(path);
    error = FaVolumeCheckRead(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    error = FaDirDoOpen(volume, path, dir);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    volume->openDirs++;
    return error;
}

int PFDIR_closedir(PF_DIR* dir) {
    FaVolume* volume;
    s32 error;
    if (dir == NULL) {
        volume = NULL;
    } else {
        volume = dir->directory->entry.volume;
    }
    error = FaVolumeCheckRead(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    if (!(dir->directory->flags & FA_DIR_USED) || !(dir->directory->flags & FA_DIR_OPEN)) {
        SET_ERROR(volume, FA_ERROR_PARAM);
        return FA_ERROR_PARAM;
    }
    if (--dir->directory->handles == 0) {
        dir->directory->flags &= ~FA_DIR_USED;
    }
    dir->flags &= ~FA_DIR_USED;
    volume->openDirs--;
    return 0;
}

int PFDIR_readdir(PF_DIR* dir, PF_DIRENT* result) {
    FaVolume* volume;
    s32 error;
    if (dir == NULL) {
        volume = NULL;
    } else {
        volume = dir->directory->entry.volume;
    }
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    if (!(dir->directory->flags & FA_DIR_USED) || !(dir->directory->flags & FA_DIR_OPEN)) {
        SET_ERROR(volume, FA_ERROR_PARAM);
        return FA_ERROR_PARAM;
    }
    error = FaDirDoRead(dir, result);
    if (error != 0) {
        SET_ERROR(volume, error);
    }
    return error;
}

int PFDIR_telldir(PF_DIR* dir, u32* index) {
    FaVolume* volume;
    s32 error;
    if (dir == NULL) {
        volume = NULL;
    } else {
        volume = dir->directory->entry.volume;
    }
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    if (!(dir->directory->flags & FA_DIR_USED) || !(dir->directory->flags & FA_DIR_OPEN)) {
        SET_ERROR(volume, FA_ERROR_PARAM);
        return FA_ERROR_PARAM;
    }
    if (dir->cursor.seekIndex != 0) {
        *index = dir->cursor.seekIndex;
    } else {
        *index = dir->cursor.logicalIndex;
    }
    return error;
}

int PFDIR_seekdir(PF_DIR* dir, u32 index) {
    FaVolume* volume;
    s32 error;
    if (dir == NULL) {
        volume = NULL;
    } else {
        volume = dir->directory->entry.volume;
    }
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    if (!(dir->directory->flags & FA_DIR_USED) || !(dir->directory->flags & FA_DIR_OPEN)) {
        SET_ERROR(volume, FA_ERROR_PARAM);
        return FA_ERROR_PARAM;
    }
    dir->cursor.seekIndex = index;
    return error;
}

s32 FaDirRemove(FaString* path) {
    FaVolume* volume;
    s32 error;
    volume = FaPathGetVolume(path);
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    volume->cache.owner = NULL;
    error = FaDirDoRemove(volume, path);
    if (error != 0) {
        SET_ERROR(volume, error);
    } else {
        error = FaCacheFlushTable(volume);
        if (error != 0) {
            SET_ERROR(volume, error);
        }
    }
    volume->cache.owner = NULL;
    return error;
}

s32 FaDirMake(FaString* path) {
    FaVolume* volume;
    s32 error;
    volume = FaPathGetVolume(path);
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    volume->cache.owner = NULL;
    error = FaDirDoCreate(volume, path, 0, NULL);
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

s32 FaDirCreate(FaString* path, u32 mode, PF_DTA* dta) {
    FaVolume* volume;
    s32 error;
    volume = FaPathGetVolume(path);
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    volume->cache.owner = NULL;
    error = FaDirDoCreate(volume, path, mode, dta);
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

s32 FaDirChange(FaString* path) {
    FaVolume* volume;
    s32 error;
    volume = FaPathGetVolume(path);
    error = FaVolumeCheckRead(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    error = FaDirDoChange(volume, path);
    if (error != 0) {
        SET_ERROR(volume, error);
    } else {
        FaVolumeSetCurrent(volume);
    }
    return error;
}

static s32 ChangeToOpen(FaVolume* volume, PF_DIR* dir) {
    s32 error;
    error = FaVolumeSetCurrentDir(volume, &dir->directory->entry);
    if (error != 0) {
        return error;
    }
    return 0;
}

int PFDIR_fchdir(PF_DIR* dir) {
    FaVolume* volume;
    s32 error;
    if (dir == NULL) {
        volume = NULL;
    } else {
        volume = dir->directory->entry.volume;
    }
    error = FaVolumeCheckRead(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    if (!(dir->directory->flags & FA_DIR_USED) || !(dir->directory->flags & FA_DIR_OPEN)) {
        SET_ERROR(volume, FA_ERROR_PARAM);
        return FA_ERROR_PARAM;
    }
    error = ChangeToOpen(volume, dir);
    if (error != 0) {
        SET_ERROR(volume, error);
    } else {
        FaVolumeSetCurrent(volume);
    }
    return error;
}

s32 FaDirChmodFile(FaString* path, u8 attributes) {
    FaVolume* volume;
    s32 error;
    volume = FaPathGetVolume(path);
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    volume->cache.owner = NULL;
    error = FaDirDoChmod(volume, path, attributes);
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

s32 FaDirChmod(FaString* path, u8 attributes) {
    FaVolume* volume;
    s32 error;
    volume = FaPathGetVolume(path);
    error = FaVolumeCheckWrite(volume);
    if (error != 0) {
        SET_ERROR(volume, error);
        return error;
    }
    volume->cache.owner = NULL;
    error = FaDirDoChmod(volume, path, attributes | FA_ATTRIBUTE_DIRECTORY);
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
