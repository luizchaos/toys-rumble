#include "revolution/fa_internal.h"

#define MAX_LONG_ENTRIES 20

// Gives 0 if the entry has the attributes and one of its names matches the pattern
s32 FaEntryIsDifferent(FaEntry* entry, const u8* data, FaString* pattern, u8 attributes, u8 required, u8 excluded,
                       u32* skipped) {
    u32 isVolume;
    s32 isDifferent;
    u32 hasAttributes;
    isDifferent = TRUE;
    hasAttributes = TRUE;
    if ((attributes & FA_ATTRIBUTE_LONG_NAME) == FA_ATTRIBUTE_LONG_NAME) {
        isDifferent = TRUE;
    } else {
        if (attributes == 0) {
            attributes = FA_ATTRIBUTE_NONE;
        }
        if (required & FA_ATTRIBUTE_ALL) {
            required &= 0x7F;
            excluded &= 0x7F;
            if ((required != 0 && required != (required & attributes)) ||
                (excluded != 0 && excluded == (excluded & attributes))) {
                hasAttributes = FALSE;
            }
        } else if (required != FA_ATTRIBUTE_ANY && attributes != required &&
                   (!(attributes & required) || (attributes & excluded))) {
            hasAttributes = FALSE;
        }
        if (!hasAttributes) {
            isDifferent = TRUE;
        } else {
            isVolume = attributes & FA_ATTRIBUTE_VOLUME;
            if (isVolume) {
                entry->longNameEntries = 0;
                entry->longName[0] = 0;
            }
            FaEntryReadShortName(entry, data);
            if (entry->longNameEntries != 0 && entry->ordinal == 1 && entry->checksum == FaEntryGetChecksum(entry)) {
                isDifferent = FaPathCompareLong(entry->longName, pattern) != 0;
            }
            if (isDifferent == TRUE) {
                if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE && !isVolume) {
                    if (FaPathCompareShort(entry->shortName, pattern, FALSE) == 0) {
                        isDifferent = FALSE;
                    }
                } else if (FaPathCompareShort(entry->shortName, pattern, TRUE) == 0) {
                    isDifferent = FALSE;
                }
            }
            if (isDifferent == TRUE) {
                (*skipped)++;
            }
        }
    }
    return isDifferent;
}

s32 FaEntryReadIfMatches(FaEntry* entry, FaIterator* iterator, FaString* pattern, u8 required, u8 excluded,
                         u32* skipped) {
    s32 length;
    u8 attributes;
    s8 name[13];
    attributes = iterator->data[FA_OFFSET_ATTRIBUTES];
    if (FaEntryIsDifferent(entry, iterator->data, pattern, attributes, required, excluded, skipped) == TRUE) {
        if ((attributes & FA_ATTRIBUTE_LONG_NAME) == FA_ATTRIBUTE_LONG_NAME) {
            if (FaEntryReadLongName(entry, iterator->data) != 0) {
                entry->longNameEntries = 0;
                entry->longName[0] = 0;
            }
        } else {
            entry->longNameEntries = 0;
            entry->longName[0] = 0;
        }
        return -1;
    }

    if (entry->longNameEntries == 0 && (iterator->data[FA_OFFSET_CASE] & FA_CASE)) {
        FaPathRestoreCase(entry->shortName, name, iterator->data[FA_OFFSET_CASE]);
        length = FaPathToUnicode(entry->longName, name);
        entry->longNameEntries = length / FA_LONG_ENTRY_CHARS + (length % FA_LONG_ENTRY_CHARS != 0 ? 1 : 0);
        entry->checksum = FaEntryGetChecksum(entry);
        entry->ordinal = 1;
    }
    FaEntryReadFields(entry, iterator->data);
    entry->sector = iterator->sector;
    entry->offset = iterator->offset;
    if ((entry->attributes & FA_ATTRIBUTE_DIRECTORY) && entry->startCluster == 0) {
        entry->startCluster = FA_CLUSTER_ROOT;
    }
    return 0;
}

// Sets a bit for each number that a short name of the directory has after its `~`, from the first one
s32 FaEntryMarkTails(FaChain* chain, u32 firstTail, const s8* name, u32* bits) {
    s8 shortName[13];
    s8 wanted[13];
    s32 error;
    u32 mark;
    u32 end;
    u32 digits;
    u32 tail;
    FaIterator iterator;
    FaVolume* volume;
    volume = chain->volume;
    FaFill(bits, 0, volume->tailBits.size * sizeof(u32));
    iterator.chain = *chain;
    for (error = FaIteratorInit(&iterator, 0); !FaIteratorIsAtEnd(&iterator);
         error = FaIteratorNext(&iterator, FALSE)) {
        if (error != 0) {
            return error;
        }
        if (iterator.data[0] == FA_ENTRY_END) {
            break;
        }
        if (iterator.data[0] != FA_ENTRY_DELETED &&
            (iterator.data[FA_OFFSET_ATTRIBUTES] & FA_ATTRIBUTE_LONG_NAME) != FA_ATTRIBUTE_LONG_NAME &&
            !(iterator.data[FA_OFFSET_ATTRIBUTES] & FA_ATTRIBUTE_VOLUME)) {
            FaPathReadShortName(shortName, iterator.data, 0);
            for (mark = 1; shortName[mark] != '~' && shortName[mark] != 0 && mark < 7; mark++) {
            }
            if (mark < 7 && shortName[mark] == '~') {
                for (end = mark + 1; shortName[end] >= '0' && shortName[end] <= '9'; end++) {
                }
                if (shortName[end] == '.' || shortName[end] == 0) {
                    digits = end - mark - 1;
                    tail = 0;
                    while (digits != 0) {
                        tail *= 10;
                        tail += shortName[end - digits] - '0';
                        digits--;
                    }
                    FaStrCopy(wanted, name);
                    FaPathSetTail(wanted, tail);
                    if (FaPathCompareTail(shortName, wanted) == 0 && tail >= firstTail &&
                        tail < firstTail + volume->tailBits.size * 32) {
                        tail -= firstTail;
                        bits[tail >> 5] |= 1 << tail;
                    }
                }
            }
        }
    }
    return 0;
}

s32 FaEntryFindFreeTail(FaEntry* directory, const s8* name, u32* tail) {
    FaHint hint;
    FaChain chain;
    FaVolume* volume;
    u32 first;
    s32 error;
    u32 i;
    volume = directory->volume;
    *tail = 1;
    FaChainInit(&chain, &hint, directory->volume, &directory->startCluster);
    for (first = 1; first <= FA_MAX_ENTRIES; first += volume->tailBits.size * 32) {
        error = FaEntryMarkTails(&chain, first, name, volume->tailBits.bits);
        if (error != 0) {
            return error;
        }
        for (i = 0; i < volume->tailBits.size; i++) {
            if (volume->tailBits.bits[i] != 0xFFFFFFFF) {
                while (volume->tailBits.bits[i] & 1) {
                    volume->tailBits.bits[i] >>= 1;
                    (*tail)++;
                }
                first = FA_MAX_ENTRIES + 1;
                break;
            }
            *tail += 32;
        }
    }
    return 0;
}

u8 FaEntryGetChecksum(FaEntry* entry) {
    u8 name[13];
    u8 sum;
    u16 i;
    FaPathWriteShortName(name, entry->shortName, 0);
    sum = 0;
    for (i = 0; i < 11; i++) {
        sum = ((sum & 1) ? 0x80 : 0) + (sum >> 1) + name[i];
    }
    return sum;
}

void FaEntryReadShortName(FaEntry* entry, const u8* data) {
    FaPathReadShortName(entry->shortName, data, data[FA_OFFSET_ATTRIBUTES]);
    if (entry->shortName[0] == FA_ENTRY_E5) {
        entry->shortName[0] = FA_ENTRY_DELETED;
    }
}

#define GET16(data) FA_SWAP16(*(u16*)(data))
#define GET32(data) FA_SWAP32(*(u32*)(data))
#define SET16(data, value) (*(u16*)(data) = FA_SWAP16(value))
#define SET32(data, value) (*(u32*)(data) = FA_SWAP32((u32)(value)))

void FaEntryReadFields(FaEntry* entry, const u8* data) {
    entry->attributes = data[FA_OFFSET_ATTRIBUTES];
    entry->lowerCaseFlags = data[FA_OFFSET_CASE];
    entry->createTimeMs = data[13];
    entry->createTime = GET16(&data[14]);
    entry->createDate = GET16(&data[16]);
    entry->accessDate = GET16(&data[18]);
    entry->writeTime = GET16(&data[22]);
    entry->writeDate = GET16(&data[24]);
    entry->fileSize = GET32(&data[28]);
    entry->startCluster = (GET16(&data[20]) << 16) | GET16(&data[26]);
}

void FaEntryWriteFields(u8* data, const FaEntry* entry) {
    data[FA_OFFSET_ATTRIBUTES] = entry->attributes;
    data[FA_OFFSET_CASE] = entry->lowerCaseFlags;
    data[13] = entry->createTimeMs;
    SET16(&data[14], entry->createTime);
    SET16(&data[16], entry->createDate);
    SET16(&data[18], entry->accessDate);
    SET16(&data[22], entry->writeTime);
    SET16(&data[24], entry->writeDate);
    SET16(&data[20], (u16)(entry->startCluster >> 16));
    SET16(&data[26], (u16)entry->startCluster);
    SET32(&data[28], entry->fileSize);
}

// A long name is in the entries before the main one, from the last part to the first one. Each of them has 13
// characters, in three places.
s32 FaEntryReadLongName(FaEntry* entry, const u8* data) {
    u8 ordinal;
    u8 checksum;
    u32 isLast;
    u8* part;
    u16* c;
    u16* end;
    checksum = data[13];
    ordinal = data[0];
    if ((u8)(ordinal & ~FA_LAST_LONG_ENTRY) > MAX_LONG_ENTRIES) {
        entry->ordinal = 0;
        entry->checksum = 0;
        entry->longNameEntries = 0;
        return FA_ERROR_LONG_NAME;
    }
    if (ordinal & FA_LAST_LONG_ENTRY) {
        entry->longNameEntries = 0;
        ordinal &= ~FA_LAST_LONG_ENTRY;
        isLast = TRUE;
    } else {
        isLast = FALSE;
        if (entry->longNameEntries == 0) {
            return FA_ERROR_LONG_NAME;
        }
        if (ordinal != entry->ordinal - 1 || checksum != entry->checksum) {
            entry->ordinal = 0;
            entry->checksum = 0;
            entry->longNameEntries = 0;
            return FA_ERROR_LONG_NAME;
        }
    }
    entry->ordinal = ordinal;
    entry->checksum = checksum;

    part = (u8*)entry->longName + (ordinal - 1) * 26;
    FaCopy(part, data + 1, 10);
    FaCopy(part + 10, data + 14, 12);
    FaCopy(part + 22, data + 28, 4);
    FaSwapWide(part, 10);
    FaSwapWide(part + 10, 12);
    FaSwapWide(part + 22, 4);
    if (isLast) {
        ((u16*)part)[FA_LONG_ENTRY_CHARS] = 0;
        c = (u16*)part;
        end = (u16*)part + FA_LONG_ENTRY_CHARS;
        while (c < end) {
            if (*c == 0) {
                c++;
                break;
            }
            c++;
        }
        while (c < end) {
            if (*c != 0xFFFF) {
                entry->longNameEntries = 0;
                return FA_ERROR_LONG_NAME;
            }
            c++;
        }
    }
    entry->longNameEntries++;
    return 0;
}

void FaEntryWriteLongName(u8* data, FaEntry* entry, u8 ordinal, u8 checksum, u32 isLast) {
    u8* part;
    u16* c;
    u16* end;
    if (isLast) {
        data[0] = ordinal | FA_LAST_LONG_ENTRY;
    } else {
        data[0] = ordinal;
    }
    data[FA_OFFSET_ATTRIBUTES] = FA_ATTRIBUTE_LONG_NAME;
    data[13] = checksum;
    data[12] = 0;
    *(u16*)&data[26] = 0;
    part = (u8*)entry->longName + (u32)(ordinal - 1) * 26;
    if (isLast) {
        c = (u16*)part;
        end = (u16*)(part + 26);
        while (c < end) {
            if (*c == 0) {
                c++;
                break;
            }
            c++;
        }
        while (c < end) {
            *c++ = 0xFFFF;
        }
    }
    FaCopy(data + 1, part, 10);
    FaCopy(data + 14, part + 10, 12);
    FaCopy(data + 28, part + 22, 4);
    FaSwapWide(data + 1, 10);
    FaSwapWide(data + 14, 12);
    FaSwapWide(data + 28, 4);
}

s32 FaEntryFindPosition(FaChain* chain, FaEntry* entry, u32 index, FaString* pattern, u8 required, u8 excluded,
                        u32* skippedEntries, u32* position) {
    s32 error;
    u32 hasIndex;
    u32 skipped;
    FaIterator iterator;
    hasIndex = FALSE;
    *skippedEntries = 0;
    *position = 0;
    entry->longNameEntries = 0;
    entry->ordinal = 0;
    entry->checksum = 0;
    entry->longName[0] = 0;
    skipped = 0;
    if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE) {
        hasIndex = FaPathGetIndex(pattern, &index);
    }
    iterator.chain = *chain;
    if (hasIndex == TRUE) {
        error = FaIteratorInit(&iterator, index - 1);
        if (error != 0) {
            *skippedEntries = FA_MAX_ENTRIES;
            *position = FA_MAX_ENTRIES;
            return error;
        }
        if (FaEntryReadIfMatches(entry, &iterator, pattern, required, excluded, &skipped) == 0) {
            *skippedEntries = FA_MAX_ENTRIES;
            *position = FA_MAX_ENTRIES;
            return FA_ERROR_NOT_FOUND;
        }
        if (iterator.data[0] & FA_LAST_LONG_ENTRY) {
            error = FaIteratorInit(&iterator, index);
            if (error != 0) {
                *skippedEntries = FA_MAX_ENTRIES;
                *position = FA_MAX_ENTRIES;
                return error;
            }
            if (FaEntryReadIfMatches(entry, &iterator, pattern, required, excluded, &skipped) == 0) {
                entry->volume = chain->volume;
                *skippedEntries = skipped;
                *position = iterator.index;
                return 0;
            }
        }
    } else {
        for (error = FaIteratorInit(&iterator, index); !FaIteratorIsAtEnd(&iterator);
             error = FaIteratorNext(&iterator, FALSE)) {
            if (error != 0) {
                *skippedEntries = FA_MAX_ENTRIES;
                *position = FA_MAX_ENTRIES;
                return error;
            }
            if (iterator.data[0] == FA_ENTRY_END) {
                break;
            }
            if (iterator.data[0] == FA_ENTRY_DELETED) {
                entry->longNameEntries = 0;
                entry->longName[0] = 0;
            } else if (FaEntryReadIfMatches(entry, &iterator, pattern, required, excluded, &skipped) == 0) {
                entry->volume = chain->volume;
                *skippedEntries = skipped;
                *position = iterator.index;
                return 0;
            }
        }
    }
    *skippedEntries = FA_MAX_ENTRIES;
    *position = FA_MAX_ENTRIES;
    return FA_ERROR_NOT_FOUND;
}

s32 FaEntryFind(FaChain* chain, FaEntry* entry, u32 index, FaString* pattern, u8 required, u8 excluded) {
    u32 skipped;
    u32 position;
    return FaEntryFindPosition(chain, entry, index, pattern, required, excluded, &skipped, &position);
}

// Looks for so many free entries together. They can go on in two sectors more, which it gives in `nextSectors`. If
// there is an entry with that name it gives that one.
s32 FaEntryAllocatePosition(FaEntry* entry, u8 count, FaChain* chain, u32* nextSectors, FaString* name, u32* position) {
    FaVolume* volume;
    u32 freeSector;
    u16 freeOffset;
    u32 lastSector;
    u32 secondSector;
    u32 thirdSector;
    u32 isFound;
    u32 freeCount;
    u32 index;
    s32 error;
    u32 sector;
    u32 skipped;
    FaIterator iterator;
    FaEntry found;
    if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE && FaPathHasIndex(name) == TRUE) {
        return FA_ERROR_NAME;
    }
    volume = chain->volume;
    freeSector = FA_UNKNOWN;
    freeCount = 0;
    index = 0;
    freeOffset = 0;
    lastSector = FA_UNKNOWN;
    thirdSector = FA_UNKNOWN;
    secondSector = FA_UNKNOWN;
    isFound = FALSE;
    nextSectors[1] = FA_UNKNOWN;
    nextSectors[0] = FA_UNKNOWN;
    iterator.sector = 0;
    iterator.index = 0;
    iterator.chain = *chain;
    error = FaIteratorInit(&iterator, 0);
    for (;;) {
        if (error != 0) {
            if (error == FA_ERROR_RANGE) {
                break;
            }
            return error;
        }
        if (iterator.sector == FA_UNKNOWN) {
            break;
        }

        if (!isFound && freeCount == 0) {
            freeOffset = iterator.offset;
            freeSector = iterator.sector;
            lastSector = iterator.sector;
        }
        if (!isFound) {
            if (iterator.data[0] == FA_ENTRY_END || iterator.data[0] == FA_ENTRY_DELETED) {
                if (lastSector != iterator.sector) {
                    if (secondSector == FA_UNKNOWN) {
                        secondSector = iterator.sector;
                    } else {
                        thirdSector = iterator.sector;
                    }
                    lastSector = iterator.sector;
                }
                freeCount++;
            } else {
                freeCount = 0;
                secondSector = FA_UNKNOWN;
                thirdSector = FA_UNKNOWN;
            }
        }
        if (freeCount >= count) {
            if (!isFound) {
                index = iterator.index;
                isFound = TRUE;
            }
            if (iterator.data[0] == FA_ENTRY_END) {
                break;
            }
        }

        if (iterator.data[0] != FA_ENTRY_END && iterator.data[0] != FA_ENTRY_DELETED &&
            FaEntryReadIfMatches(&found, &iterator, name, FA_ATTRIBUTE_ANY, 0, &skipped) == 0) {
            *entry = found;
            entry->volume = chain->volume;
            return FA_ERROR_EXISTS;
        }
        if (iterator.offset + FA_ENTRY_SIZE == volume->layout.sectorSize) {
            error = FaChainGetSector(chain, iterator.sectorIndex + 1, FALSE, &sector);
            if (error != 0) {
                return error;
            }
            if (sector == FA_UNKNOWN && isFound == TRUE) {
                break;
            }
        }
        error = FaIteratorNext(&iterator, TRUE);
    }
    if (!isFound) {
        return FA_ERROR_NO_ENTRY;
    }
    nextSectors[0] = secondSector;
    nextSectors[1] = thirdSector;
    entry->sector = freeSector;
    entry->offset = freeOffset;
    *position = index;
    return 0;
}

s32 FaEntryAllocate(FaEntry* entry, u8 count, FaChain* chain, u32* nextSectors, FaString* name) {
    u32 position;
    return FaEntryAllocatePosition(entry, count, chain, nextSectors, name, &position);
}

s32 FaEntryGetRoot(FaVolume* volume, FaEntry* entry) {
    entry->longName[0] = '\\';
    entry->longName[1] = 0;
    entry->longNameEntries = 0;
    entry->ordinal = 0;
    entry->checksum = 0;
    entry->shortName[0] = '\\';
    entry->shortName[1] = 0;
    entry->lowerCaseFlags = 0;
    entry->attributes = FA_ATTRIBUTE_DIRECTORY;
    entry->createTimeMs = 0;
    entry->createTime = 0;
    entry->createDate = 0;
    entry->accessDate = 0;
    entry->writeTime = 0;
    entry->writeDate = 0;
    entry->fileSize = 0;
    entry->volume = volume;
    entry->pathLength = 3;
    entry->startCluster = FA_CLUSTER_ROOT;
    entry->sector = FA_UNKNOWN;
    entry->offset = 0;
    return 0;
}

s32 FaVolumeMakeRoot(FaVolume* volume) {
    s32 error;
    u32 sector;
    PF_CACHE_PAGE* page;
    u32 doneSize;
    u32 isCached;
    switch (volume->layout.type) {
    case FAT32:
        FaTableMakeRoot(volume);
        break;
    case FAT12:
    case FAT16:
        error = FaCacheGetDataPage(volume, FA_UNKNOWN, &page, &isCached);
        if (error != 0) {
            return error;
        }
        FaFill(page->data, 0, volume->layout.sectorSize);
        for (sector = volume->layout.firstRootSector; sector < volume->layout.firstDataSector; sector++) {
            error = FaSectorWriteData(volume, page->data, sector, 0, volume->layout.sectorSize, &doneSize, FALSE);
            if (error != 0) {
                FaCacheFreeDataPage(volume, page);
                return error;
            }
            if (doneSize != volume->layout.sectorSize) {
                FaCacheFreeDataPage(volume, page);
                return FA_ERROR_IO;
            }
        }
        FaCacheFreeDataPage(volume, page);
        break;
    default:
        return FA_ERROR_FORMAT;
    }
    FaVolumeSetLabel(volume, (const u8*)"NO NAME    ");
    return 0;
}

static void WriteShortName(u8* data, const FaEntry* entry) {
    FaPathWriteShortName(data, entry->shortName, entry->attributes);
    if (data[0] == FA_ENTRY_DELETED) {
        data[0] = FA_ENTRY_E5;
    }
}

s32 FaEntryUpdate(FaEntry* entry, u32 isChanged) {
    FaVolume* volume;
    s32 error;
    u32 doneSize;
    u8 data[FA_ENTRY_SIZE];
    volume = entry->volume;
    if (entry->startCluster == FA_CLUSTER_ROOT) {
        return FA_ERROR_BAD_CLUSTER;
    }
    if (isChanged == TRUE) {
        entry->attributes |= FA_ATTRIBUTE_ARCHIVE;
    }
    WriteShortName(data, entry);
    FaEntryWriteFields(data, entry);
    error = FaSectorWriteData(volume, data, entry->sector, entry->offset, FA_ENTRY_SIZE, &doneSize, FALSE);
    if (error != 0) {
        return error;
    }
    if (doneSize != FA_ENTRY_SIZE) {
        return FA_ERROR_IO;
    }
    return 0;
}

// Changes the number after the `~` if the directory has that name already
s32 FaEntrySetTail(FaEntry* directory, s8* name) {
    u32 i;
    u32 tail;
    s32 error;
    for (i = 1; name[i] != '~' && name[i] != 0 && i < 7; i++) {
    }
    if (i < 7 && name[i] == '~') {
        for (i = i + 1; name[i] >= '0' && name[i] <= '9'; i++) {
        }
        if (name[i] == '.' || name[i] == 0) {
            error = FaEntryFindFreeTail(directory, name, &tail);
            if (error != 0) {
                return error;
            }
            if (tail != 1) {
                FaPathSetTail(name, tail);
            }
        }
    }
    return 0;
}

u8 FaGetEntryTime(u16* date, u16* time) {
    FaDate now;
    FaTime nowTime;
    FaSystemGetTime(&now, &nowTime);
    *date = (now.day & 0x1F) | ((now.month & 0xF) << 5) | (((now.year - 1980) & 0x7F) << 9);
    *time = ((nowTime.second >> 1) & 0x1F) | ((nowTime.minute & 0x3F) << 5) | ((nowTime.hour & 0x1F) << 11);
    return nowTime.millisecond;
}

s32 FaEntryRemove(FaEntry* entry, FaIterator* iterator) {
    u32 doneSize;
    s32 error;
    u32 i;
    FaVolume* volume;
    u8 mark[1] = {FA_ENTRY_DELETED};
    volume = entry->volume;
    if (entry->longNameEntries != 0 && !(entry->lowerCaseFlags & FA_CASE)) {
        for (i = 1; i <= entry->longNameEntries; i++) {
            error = FaIteratorPrevious(iterator, FALSE);
            if (error != 0) {
                return error;
            }
            error = FaSectorWriteData(volume, mark, iterator->sector, iterator->offset, 1, &doneSize, FALSE);
            if (error != 0) {
                return error;
            }
            if (doneSize != 1) {
                return FA_ERROR_IO;
            }
        }
    }
    error = FaSectorWriteData(volume, mark, entry->sector, entry->offset, 1, &doneSize, FALSE);
    if (error != 0) {
        return error;
    }
    if (doneSize != 1) {
        return FA_ERROR_IO;
    }
    error = FaCacheFlushOwner(volume, NULL);
    if (error != 0) {
        return error;
    }
    return 0;
}
