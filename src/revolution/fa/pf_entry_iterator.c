#include "revolution/fa_internal.h"

// Loads the sector of the index if it is another one. A new cluster of the directory gets zeros.
s32 FaIteratorUpdate(FaIterator* iterator, u32 canExtend) {
    u32 previousIndex;
    u32 sectorIndex;
    PF_CACHE_PAGE* page;
    u32 doneSize;
    u32 isCached;
    s32 error;
    u32 i;
    sectorIndex = iterator->index >> iterator->entriesShift;
    previousIndex = iterator->sectorIndex;
    if (sectorIndex != previousIndex) {
        iterator->sectorIndex = sectorIndex;
        error = FaChainGetSector(&iterator->chain, sectorIndex, FALSE, &iterator->sector);
        if (error != 0) {
            return error;
        }
        if (iterator->sector == FA_UNKNOWN && canExtend != FALSE) {
            error = FaChainGetSector(&iterator->chain, sectorIndex, TRUE, &iterator->sector);
            if (error != 0) {
                return error;
            }
            if (iterator->sector != FA_UNKNOWN && previousIndex != FA_UNKNOWN) {
                error = FaCacheGetDataPage(iterator->volume, FA_UNKNOWN, &page, &isCached);
                if (error != 0) {
                    return error;
                }
                FaFill(page->data, 0, iterator->volume->layout.sectorSize);
                for (i = 0; i < iterator->volume->layout.clusterSectors; i++) {
                    error = FaSectorWriteData(iterator->volume, page->data, iterator->sector + i, 0,
                                              iterator->volume->layout.sectorSize, &doneSize, FALSE);
                    if (error != 0) {
                        FaCacheFreeDataPage(iterator->volume, page);
                        return error;
                    }
                    if (doneSize != iterator->volume->layout.sectorSize) {
                        FaCacheFreeDataPage(iterator->volume, page);
                        return FA_ERROR_IO;
                    }
                }
                FaCacheFreeDataPage(iterator->volume, page);
            }
        }
    }
    iterator->offset = (iterator->index & iterator->offsetMask) << 5;
    return 0;
}

static inline s32 Load(FaIterator* iterator) {
    u32 doneSize;
    s32 error;
    if (iterator->sector == FA_UNKNOWN) {
        return FA_ERROR_RANGE;
    }
    error = FaSectorReadData(iterator->volume, iterator->data, iterator->sector, iterator->offset, FA_ENTRY_SIZE,
                             &doneSize, FALSE);
    if (doneSize != FA_ENTRY_SIZE) {
        return FA_ERROR_IO;
    }
    return error;
}

static inline s32 MoveTo(FaIterator* iterator, u32 index, u32 canExtend) {
    u32 previousIndex;
    s32 error;
    previousIndex = iterator->index;
    iterator->index = index;
    error = FaIteratorUpdate(iterator, canExtend);
    if (error != 0) {
        iterator->index = previousIndex;
        FaIteratorUpdate(iterator, FALSE);
    } else {
        error = Load(iterator);
        return error != 0 ? error : 0;
    }
    return error;
}

static inline void ReadFound(FaIterator* iterator, FaEntry* entry) {
    FaEntryReadFields(entry, iterator->data);
    entry->sector = iterator->sector;
    entry->offset = iterator->offset;
    entry->volume = iterator->chain.volume;
    if ((entry->attributes & FA_ATTRIBUTE_DIRECTORY) && entry->startCluster == 0) {
        entry->startCluster = FA_CLUSTER_ROOT;
    }
}

s32 FaIteratorSearch(FaIterator* iterator, FaEntry* entry, FaString* pattern, u8 required, u8 excluded, u32* isFound) {
    s32 error;
    u32 hasIndex;
    u32 index;
    u8 attributes;
    s8 name[13];
    s32 length;
    error = 0;
    *isFound = FALSE;
    hasIndex = FALSE;
    if (FaStringCompare(pattern, (const s8*)"..") == 0 && (entry->attributes & FA_ATTRIBUTE_DIRECTORY) &&
        entry->startCluster == FA_CLUSTER_ROOT) {
        return FA_ERROR_PATH;
    }
    if (FaStringCompare(pattern, (const s8*)".") == 0) {
        *isFound = TRUE;
        return 0;
    }
    entry->longNameEntries = 0;
    entry->ordinal = 0;
    entry->checksum = 0;
    entry->longName[0] = 0;
    if ((gFaVolumeSet.setting & FA_ENCODING_UNICODE) == FA_ENCODING_UNICODE) {
        hasIndex = FaPathGetIndex(pattern, &index);
    }

    if (hasIndex == TRUE) {
        for (error = FaIteratorInit(iterator, index - 1);; error = FaIteratorPrevious(iterator, FALSE)) {
            if (error != 0) {
                return error;
            }
            if ((iterator->data[FA_OFFSET_ATTRIBUTES] & FA_ATTRIBUTE_LONG_NAME) == FA_ATTRIBUTE_LONG_NAME) {
                if (FaEntryReadLongName(entry, iterator->data) != 0) {
                    return FA_ERROR_NOT_FOUND;
                }
                if (!(iterator->data[0] & FA_LAST_LONG_ENTRY)) {
                    continue;
                }
            } else {
                return 0;
            }

            error = FaIteratorInit(iterator, index);
            if (error != 0) {
                return error;
            }
            attributes = iterator->data[FA_OFFSET_ATTRIBUTES];
            if (attributes == 0) {
                attributes = FA_ATTRIBUTE_NONE;
            }
            if (required & FA_ATTRIBUTE_ALL) {
                required &= 0x7F;
                excluded &= 0x7F;
                if ((required != 0 && required != (required & attributes)) ||
                    (excluded != 0 && excluded == (excluded & attributes))) {
                    error = -1;
                }
            } else if (required != FA_ATTRIBUTE_ANY && attributes != required &&
                       (!(attributes & required) || (attributes & excluded))) {
                error = -1;
            }
            if (error == -1) {
                return 0;
            }
            if (attributes & FA_ATTRIBUTE_VOLUME) {
                return FA_ERROR_NOT_FOUND;
            }
            FaEntryReadShortName(entry, iterator->data);
            if (FaPathMatch(entry->shortName, pattern, FALSE) == FALSE) {
                break;
            }
            ReadFound(iterator, entry);
            *isFound = TRUE;
            return 0;
        }
    } else {
        while (!FaIteratorIsAtEnd(iterator)) {
            if (error != 0) {
                return error;
            }
            if (iterator->data[0] == FA_ENTRY_END) {
                break;
            }
            if (iterator->data[0] == FA_ENTRY_DELETED) {
                entry->longNameEntries = 0;
                entry->longName[0] = 0;
            } else {
                attributes = iterator->data[FA_OFFSET_ATTRIBUTES];
                if ((attributes & FA_ATTRIBUTE_LONG_NAME) == FA_ATTRIBUTE_LONG_NAME) {
                    if (FaEntryReadLongName(entry, iterator->data) != 0) {
                        entry->longNameEntries = 0;
                        entry->longName[0] = 0;
                    }
                } else {
                    if (attributes == 0) {
                        attributes = FA_ATTRIBUTE_NONE;
                    }
                    if (required & FA_ATTRIBUTE_ALL) {
                        required &= 0x7F;
                        excluded &= 0x7F;
                        if ((required != 0 && required != (required & attributes)) ||
                            (excluded != 0 && excluded == (excluded & attributes))) {
                            error = -1;
                        }
                    } else if (required != FA_ATTRIBUTE_ANY && attributes != required &&
                               (!(attributes & required) || (attributes & excluded))) {
                        error = -1;
                    }
                    if (error == -1) {
                        entry->longNameEntries = 0;
                        entry->longName[0] = 0;
                    } else {
                        if (attributes & FA_ATTRIBUTE_VOLUME) {
                            entry->longNameEntries = 0;
                            entry->longName[0] = 0;
                        }
                        FaEntryReadShortName(entry, iterator->data);
                        if (entry->longNameEntries != 0 && entry->ordinal == 1 &&
                            entry->checksum == FaEntryGetChecksum(entry) &&
                            FaPathMatch((const s8*)entry->longName, pattern, TRUE) != FALSE) {
                            ReadFound(iterator, entry);
                            *isFound = TRUE;
                            return 0;
                        }
                        if (FaPathMatch(entry->shortName, pattern, FALSE) != FALSE) {
                            if (iterator->data[FA_OFFSET_CASE] & FA_CASE) {
                                FaPathRestoreCase(entry->shortName, name, iterator->data[FA_OFFSET_CASE]);
                                length = FaPathToUnicode(entry->longName, name);
                                entry->longNameEntries = length / FA_LONG_ENTRY_CHARS +
                                    (length % FA_LONG_ENTRY_CHARS != 0);
                                entry->checksum = FaEntryGetChecksum(entry);
                                entry->ordinal = 1;
                            }
                            ReadFound(iterator, entry);
                            *isFound = TRUE;
                            return 0;
                        }
                        entry->longNameEntries = 0;
                        entry->longName[0] = 0;
                    }
                }
            }
            error = FaIteratorNext(iterator, FALSE);
        }
    }
    return 0;
}

// Follows the path from the root or the current directory. The length of the path of the entry changes with each name.
s32 FaPathLookUp(FaIterator* iterator, FaEntry* entry, FaVolume* volume, FaString* path, u32 isPattern, u32 isParent) {
    const s8* start;
    FaString name;
    u32 isFound;
    FaHint hint;
    u32 encoding;
    u32 startCluster;
    FaEntry child;
    s32 error;
    if (FaStringCompareAt(path, (const s8*)":", FA_POSITION_START, 1, 1) == 0) {
        FaStringSkip(path, 2);
    }
    if (FaStringCompareAt(path, (const s8*)"\\", FA_POSITION_START, 0, 1) == 0 ||
        FaStringCompareAt(path, (const s8*)"/", FA_POSITION_START, 0, 1) == 0) {
        error = FaEntryGetRoot(volume, entry);
        if (error != 0) {
            return error;
        }
        if (FaStringGetLength(path, FA_POSITION_START) == 1 &&
            FaStringCompareAt(path, (const s8*)"\0", FA_POSITION_END, 0, 1) == 0) {
            return 0;
        }
    } else {
        error = FaVolumeGetCurrentDir(volume, entry);
        if (error != 0) {
            return error;
        }
    }

    start = FaStringGetPosition(path, FA_POSITION_START);
    FaChainInit(&iterator->chain, &hint, volume, &iterator->chain.start);
    iterator->chain.start = entry->startCluster;
    encoding = FaStringGetEncoding(path);
    FaPathStart(&name, start, encoding);
    error = FaPathNext(&name, isPattern);
    while (name.start != NULL) {
        if (error != 0) {
            return error;
        }
        if (isParent != FALSE && FaStringCompareAt(&name, (const s8*)"\0", FA_POSITION_END, 0, 1) == 0) {
            break;
        }
        if (!(entry->attributes & FA_ATTRIBUTE_DIRECTORY)) {
            return FA_ERROR_PATH;
        }
        if (FaStringGetSize(&name) == 0) {
            return FA_ERROR_PATH;
        }

        iterator->chain.start = entry->startCluster;
        FaChainReset(&iterator->chain, &iterator->chain.start);
        error = FaIteratorInit(iterator, 0);
        if (error != 0) {
            return error;
        }
        startCluster = *iterator->chain.startAddress;
        error = FaIteratorSearch(iterator, entry, &name, FA_ATTRIBUTE_ANY, 0, &isFound);
        if (error != 0) {
            return error;
        }
        if (!isFound) {
            error = FaPathNext(&name, isPattern);
            if (error != 0) {
                return error;
            }
            return !name.start + FA_ERROR_PATH; // FA_ERROR_NOT_FOUND for the last name
        }

        if (isPattern == FALSE) {
            if ((entry->attributes & FA_ATTRIBUTE_DIRECTORY) && entry->startCluster == FA_CLUSTER_ROOT) {
                entry->pathLength = 3;
            } else if ((entry->attributes & FA_ATTRIBUTE_DIRECTORY) && entry->shortName[0] == '.' &&
                       entry->shortName[1] == '.') {
                // Looks in the parent for the name of the directory that the path leaves
                FaChainReset(&iterator->chain, &entry->startCluster);
                error = FaIteratorInit(iterator, 0);
                if (error != 0) {
                    return error;
                }
                child.attributes = entry->attributes;
                child.startCluster = entry->startCluster;
                error = FaIteratorFindCluster(iterator, &child, startCluster, &isFound);
                if (error != 0) {
                    return error;
                }
                if (!isFound) {
                    return FA_ERROR_PATH;
                }
                if (child.longNameEntries != 0) {
                    entry->pathLength -= FaPathGetLongLength(child.longName);
                } else {
                    entry->pathLength -= FaPathGetShortLength(child.shortName);
                }
                entry->pathLength--;
            } else if (!(entry->attributes & FA_ATTRIBUTE_DIRECTORY) || entry->shortName[0] != '.') {
                entry->pathLength += FaStringGetLength(&name, FA_POSITION_START) + 1;
                if (FaStringCompareAt(&name, (const s8*)"\0", FA_POSITION_END, 0, 1) != 0) {
                    entry->pathLength -= FaStringGetLength(&name, FA_POSITION_END);
                }
            }
        }
        error = FaPathNext(&name, isPattern);
    }
    return 0;
}

s32 FaIteratorInit(FaIterator* iterator, u32 index) {
    iterator->volume = iterator->chain.volume;
    iterator->entriesShift = iterator->chain.volume->layout.sectorShift - 5;
    iterator->offsetMask = (1 << iterator->entriesShift) - 1;
    iterator->sectorIndex = FA_UNKNOWN;
    return MoveTo(iterator, index, FALSE);
}

// After the last entry of a sector with a 0 there can be another sector, and it goes on there
u32 FaIteratorIsAtEnd(FaIterator* iterator) {
    s32 error;
    u32 index;
    u32 sectorIndex;
    if (iterator->sector == FA_UNKNOWN || iterator->data[0] == FA_ENTRY_END || iterator->index >= FA_MAX_ENTRIES) {
        index = iterator->index;
        sectorIndex = iterator->sectorIndex;
        iterator->index = (iterator->sectorIndex + 1) << iterator->entriesShift;
        error = FaIteratorUpdate(iterator, FALSE);
        if (error != 0) {
            iterator->index = index;
            iterator->sectorIndex = sectorIndex;
            return TRUE;
        }
        if (iterator->sector != FA_UNKNOWN) {
            error = Load(iterator);
            if (error != 0) {
                return TRUE;
            }
            return FALSE;
        }
        return TRUE;
    }
    return FALSE;
}

s32 FaIteratorMoveTo(FaIterator* iterator, u32 index, u32 canExtend) {
    s32 error;
    if (iterator->index != index || iterator->sector != FA_UNKNOWN || canExtend == FALSE) {
        error = MoveTo(iterator, index, canExtend);
        if (error != 0) {
            return error;
        }
    }
    return 0;
}

s32 FaIteratorNext(FaIterator* iterator, u32 canExtend) {
    return FaIteratorMoveTo(iterator, iterator->index + 1, canExtend);
}

// If the directory that starts at the cluster has the entry, directly or not: goes from parent to parent with `..`
s32 FaEntryIsInside(FaEntry* entry, u32 directoryCluster, u32* isInside) {
    u32 cluster;
    u32 clusterSector;
    u32 sectorEntries;
    FaHint hint;
    FaIterator iterator;
    s32 error;
    *isInside = FALSE;
    if (entry->sector < entry->volume->layout.firstDataSector) {
        return 0;
    }
    cluster = (entry->sector - entry->volume->layout.firstDataSector) >> entry->volume->layout.clusterShift;
    clusterSector =
        (entry->sector - entry->volume->layout.firstDataSector) & (entry->volume->layout.clusterSectors - 1);
    if (cluster == directoryCluster) {
        *isInside = TRUE;
        return 0;
    }

    iterator.chain.startAddress = &cluster;
    iterator.chain.hint = &hint;
    iterator.chain.volume = entry->volume;
    iterator.chain.stamp = 1;
    iterator.chain.table.clusters = NULL;
    iterator.entriesShift = entry->volume->layout.sectorShift - 5;
    iterator.sectorIndex = clusterSector;
    sectorEntries = 1 << iterator.entriesShift;
    iterator.offsetMask = sectorEntries - 1;
    iterator.volume = entry->volume;
    iterator.sector = entry->sector;
    iterator.offset = entry->offset;
    iterator.index = ((u32)iterator.offset >> 5) + clusterSector * sectorEntries;
    hint.index = 0;
    hint.cluster = cluster;
    hint.stamp = 1;
    if (iterator.index < 2) {
        hint.index = 1;
        iterator.sectorIndex += entry->volume->layout.clusterSectors;
        iterator.index += sectorEntries << entry->volume->layout.clusterShift;
    }
    while (iterator.index != 0) {
        error = Load(&iterator);
        if (error != 0) {
            return error;
        }
        if (FaStrCompareN((const s8*)iterator.data, (const s8*)"..", 2) == 0) {
            break;
        }
        error = FaIteratorPrevious(&iterator, FALSE);
        if (error != 0) {
            return error;
        }
        if (cluster == directoryCluster) {
            *isInside = TRUE;
            return 0;
        }
        if (cluster <= 2) {
            return 0;
        }
        if (iterator.index < 1) {
            hint.index++;
            iterator.sectorIndex += entry->volume->layout.clusterSectors;
            iterator.index += (1 << iterator.entriesShift) << entry->volume->layout.clusterShift;
        }
    }

    cluster = (FA_SWAP16(*(u16*)&iterator.data[20]) << 16) | FA_SWAP16(*(u16*)&iterator.data[26]);
    hint.index = 0;
    iterator.sectorIndex = 0;
    hint.cluster = cluster;
    iterator.sector = entry->volume->layout.firstDataSector + ((cluster - 2) << entry->volume->layout.clusterShift);
    iterator.offset = FA_ENTRY_SIZE;
    iterator.index = 1;
    while (cluster > 2) {
        error = Load(&iterator);
        if (error != 0) {
            return error;
        }
        if (FaStrCompareN((const s8*)iterator.data, (const s8*)"..", 2) == 0) {
            if (cluster == directoryCluster) {
                *isInside = TRUE;
                return 0;
            }
            cluster = (FA_SWAP16(*(u16*)&iterator.data[20]) << 16) | FA_SWAP16(*(u16*)&iterator.data[26]);
            hint.cluster = cluster;
            iterator.sector = entry->volume->layout.firstDataSector +
                ((cluster - 2) << entry->volume->layout.clusterShift);
        } else {
            return 0;
        }
    }
    return 0;
}

s32 FaIteratorPrevious(FaIterator* iterator, u32 canExtend) {
    u32 previousCluster;
    u32 cluster;
    s32 error;
    if (iterator->index == 0) {
        return 0;
    }
    if (iterator->sectorIndex != (iterator->index - 1) >> iterator->entriesShift) {
        cluster = ((iterator->sector -
                    iterator->volume->layout.firstDataSector) >> iterator->volume->layout.clusterShift) + 2;
        if (iterator->sectorIndex % iterator->volume->layout.clusterSectors == 0 ||
            iterator->volume->layout.clusterSectors == 1) {
            if (iterator->volume->layout.type == FAT32 ||
                (*iterator->chain.startAddress > 1 && iterator->volume->layout.firstDataSector <= iterator->sector)) {
                error = FaTableFindPrevious(iterator->volume, cluster, cluster, &previousCluster);
                if (error != 0) {
                    return error;
                }
                if (previousCluster == FA_UNKNOWN) {
                    return FA_ERROR_BAD_CLUSTER;
                }
            } else {
                previousCluster = *iterator->chain.startAddress;
            }
        } else {
            previousCluster = cluster;
        }

        iterator->index--;
        iterator->sectorIndex--;
        if (iterator->volume->layout.type == FAT32 ||
            (*iterator->chain.startAddress > 1 && iterator->volume->layout.firstDataSector <= iterator->sector)) {
            iterator->sector = iterator->volume->layout.firstDataSector +
                ((previousCluster - 2) << iterator->volume->layout.clusterShift) +
                               (iterator->sectorIndex & (iterator->volume->layout.clusterSectors - 1));
        } else {
            iterator->sector--;
        }
        iterator->offset = (iterator->index & iterator->offsetMask) << 5;
        return 0;
    }
    return FaIteratorMoveTo(iterator, iterator->index - 1, canExtend);
}

// Looks for the directory that starts at the cluster
s32 FaIteratorFindCluster(FaIterator* iterator, FaEntry* entry, u32 cluster, u32* isFound) {
    u8 attributes;
    s32 error;
    s32 length;
    s8 name[13];
    error = 0;
    *isFound = FALSE;
    entry->longNameEntries = 0;
    entry->ordinal = 0;
    entry->checksum = 0;
    if ((entry->attributes & FA_ATTRIBUTE_DIRECTORY) && entry->startCluster == FA_CLUSTER_ROOT) {
        return FA_ERROR_PATH;
    }
    while (!FaIteratorIsAtEnd(iterator)) {
        if (error != 0) {
            return error;
        }
        if (iterator->data[0] == FA_ENTRY_DELETED) {
            entry->longNameEntries = 0;
            entry->longName[0] = 0;
        } else {
            attributes = iterator->data[FA_OFFSET_ATTRIBUTES];
            if ((attributes & FA_ATTRIBUTE_LONG_NAME) == FA_ATTRIBUTE_LONG_NAME) {
                if (FaEntryReadLongName(entry, iterator->data) != 0) {
                    entry->longNameEntries = 0;
                    entry->longName[0] = 0;
                }
            } else if (attributes & FA_ATTRIBUTE_VOLUME) {
                entry->longNameEntries = 0;
                entry->longName[0] = 0;
            } else if (!(attributes & FA_ATTRIBUTE_DIRECTORY)) {
                entry->longNameEntries = 0;
                entry->longName[0] = 0;
            } else {
                FaEntryReadShortName(entry, iterator->data);
                if (entry->longNameEntries != 0 && entry->ordinal == 1 &&
                    entry->checksum == FaEntryGetChecksum(entry)) {
                    FaEntryReadFields(entry, iterator->data);
                    entry->sector = iterator->sector;
                    entry->offset = iterator->offset;
                    entry->volume = iterator->chain.volume;
                    if ((entry->attributes & FA_ATTRIBUTE_DIRECTORY) && entry->startCluster != cluster) {
                        entry->longNameEntries = 0;
                        entry->longName[0] = 0;
                        goto next;
                    }
                    if ((entry->attributes & FA_ATTRIBUTE_DIRECTORY) && entry->startCluster == 0) {
                        entry->startCluster = FA_CLUSTER_ROOT;
                    }
                    *isFound = TRUE;
                }
                if (iterator->data[FA_OFFSET_CASE] & FA_CASE) {
                    FaPathRestoreCase(entry->shortName, name, iterator->data[FA_OFFSET_CASE]);
                    length = FaPathToUnicode(entry->longName, name);
                    entry->longNameEntries = length / FA_LONG_ENTRY_CHARS + (length % FA_LONG_ENTRY_CHARS != 0);
                    entry->checksum = FaEntryGetChecksum(entry);
                    entry->ordinal = 1;
                }
                FaEntryReadFields(entry, iterator->data);
                entry->sector = iterator->sector;
                entry->offset = iterator->offset;
                entry->volume = iterator->chain.volume;
                if ((entry->attributes & FA_ATTRIBUTE_DIRECTORY) && entry->startCluster != cluster) {
                    entry->longNameEntries = 0;
                    entry->longName[0] = 0;
                    *isFound = FALSE;
                } else {
                    if ((entry->attributes & FA_ATTRIBUTE_DIRECTORY) && entry->startCluster == 0) {
                        entry->startCluster = FA_CLUSTER_ROOT;
                    }
                    *isFound = TRUE;
                    return 0;
                }
            }
        }
    next:
        error = FaIteratorNext(iterator, FALSE);
    }
    return 0;
}

s32 FaIteratorFindPath(FaIterator* iterator, FaEntry* entry, FaString* path, u8 required, u8 excluded, u32* isFound) {
    s32 error;
    *isFound = FALSE;
    if (required & excluded) {
        return FA_ERROR_PARAM;
    }
    if (FaStringCompareAt(path, (const s8*)":", FA_POSITION_START, 1, 1) == 0) {
        FaStringSkip(path, 2);
    }
    if (FaStringCompareAt(path, (const s8*)"\\", FA_POSITION_START, 0, 1) == 0 ||
        FaStringCompareAt(path, (const s8*)"/", FA_POSITION_START, 0, 1) == 0) {
        error = FaEntryGetRoot(iterator->volume, entry);
        if (error != 0) {
            return error;
        }
        if (FaStringGetLength(path, FA_POSITION_START) == 1 &&
            FaStringCompareAt(path, (const s8*)"\0", FA_POSITION_END, 0, 1) == 0) {
            return 0;
        }
    } else {
        error = FaVolumeGetCurrentDir(iterator->volume, entry);
        if (error != 0) {
            return error;
        }
    }
    error = FaIteratorSearch(iterator, entry, path, required, excluded, isFound);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaIteratorFind(FaIterator* iterator, FaEntry* entry, FaString* pattern, u8 required, u8 excluded, u32* isFound) {
    s32 error;
    *isFound = FALSE;
    if (required & excluded) {
        return FA_ERROR_PARAM;
    }
    error = FaIteratorSearch(iterator, entry, pattern, required, excluded, isFound);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaPathGetEntry(FaIterator* iterator, FaEntry* entry, FaVolume* volume, FaString* path, u32 isParent) {
    return FaPathLookUp(iterator, entry, volume, path, FALSE, isParent);
}

s32 FaPathGetParent(FaIterator* iterator, FaEntry* entry, FaVolume* volume, FaString* path) {
    return FaPathLookUp(iterator, entry, volume, path, TRUE, TRUE);
}

s32 FaIteratorGetEntry(FaIterator* iterator, FaEntry* entry) {
    FaEntryReadShortName(entry, iterator->data);
    FaEntryReadFields(entry, iterator->data);
    entry->sector = iterator->sector;
    entry->offset = iterator->offset;
    entry->volume = iterator->volume;
    return 0;
}

// The name stays in little endian
s32 FaIteratorGetLongName(FaIterator* iterator, FaEntry* entry) {
    u32 i;
    u32 offset;
    s32 error;
    if (entry->longNameEntries != 0 && !(entry->lowerCaseFlags & FA_CASE)) {
        for (i = 0; i < entry->longNameEntries; i++) {
            error = FaIteratorPrevious(iterator, FALSE);
            if (error != 0) {
                return error;
            }
            error = Load(iterator);
            if (error != 0) {
                return error;
            }
            offset = i * 26;
            FaCopy((u8*)entry->longName + offset, &iterator->data[1], 10);
            FaCopy((u8*)entry->longName + offset + 10, &iterator->data[14], 12);
            FaCopy((u8*)entry->longName + offset + 22, &iterator->data[28], 4);
        }
        entry->longName[entry->longNameEntries * 26 / sizeof(u16)] = 0;
    }
    return 0;
}
