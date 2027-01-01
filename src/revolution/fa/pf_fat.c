#include "revolution/fa_internal.h"

// The values that are not the number of a cluster
static const struct {
    u32 bad;
    u32 end; // From this one to the last one all of them are the end of a chain
    u32 last;
    u32 firstValue; // Of the first entry, together with the media
    u32 secondValue;
} kMarks[3] = {
    {0xFF7, 0xFF8, 0xFFF, 0xF00, 0xFFF},
    {0xFFF7, 0xFFF8, 0xFFFF, 0xFF00, 0xFFFF},
    {0xFFFFFF7, 0xFFFFFF8, 0xFFFFFFF, 0xFFFFF00, 0xFFFFFFF},
};

static inline s32 Read(FaVolume* volume, u32 cluster, u32* value) {
    switch (volume->layout.type) {
    case FAT12:
        return Fat12Read(volume, cluster, value);
    case FAT16:
        return Fat16Read(volume, cluster, value);
    case FAT32:
        return Fat32Read(volume, cluster, value);
    default:
        *value = FA_UNKNOWN;
        return FA_ERROR_TYPE;
    }
}

static inline s32 ReadInPage(FaVolume* volume, u32 cluster, u32* value, PF_CACHE_PAGE* page) {
    switch (volume->layout.type) {
    case FAT12:
        return Fat12ReadInPage(volume, cluster, value, page);
    case FAT16:
        return Fat16ReadInPage(volume, cluster, value, page);
    case FAT32:
        return Fat32ReadInPage(volume, cluster, value, page);
    default:
        return FA_ERROR_TYPE;
    }
}

static inline s32 Write(FaVolume* volume, u32 cluster, u32 value) {
    switch (volume->layout.type) {
    case FAT12:
        if (value > 0xFFF) {
            return FA_ERROR_RANGE;
        }
        return Fat12Write(volume, cluster, value);
    case FAT16:
        if (value > 0xFFFF) {
            return FA_ERROR_RANGE;
        }
        return Fat16Write(volume, cluster, value);
    case FAT32:
        if (value > 0xFFFFFFF) {
            return FA_ERROR_RANGE;
        }
        return Fat32Write(volume, cluster, value);
    default:
        return FA_ERROR_TYPE;
    }
}

static inline s32 WriteInPage(FaVolume* volume, u32 cluster, u32 value, PF_CACHE_PAGE* page) {
    switch (volume->layout.type) {
    case FAT12:
        if (value > 0xFFF) {
            return FA_ERROR_RANGE;
        }
        return Fat12WriteInPage(volume, cluster, value, page);
    case FAT16:
        if (value > 0xFFFF) {
            return FA_ERROR_RANGE;
        }
        return Fat16WriteInPage(volume, cluster, value, page);
    case FAT32:
        if (value > 0xFFFFFFF) {
            return FA_ERROR_RANGE;
        }
        return Fat32WriteInPage(volume, cluster, value, page);
    default:
        return FA_ERROR_TYPE;
    }
}

s32 FaTableLoadPage(FaVolume* volume, PF_CACHE_PAGE* page, u32 cluster) {
    s32 error;
    u32 offset;
    u32 table;
    s32 answer;
    switch (volume->layout.type) {
    case FAT12:
        offset = (u16)(cluster + (cluster >> 1));
        break;
    case FAT16:
        offset = cluster << 1;
        break;
    case FAT32:
        offset = cluster << 2;
        break;
    default:
        return FA_ERROR_TYPE;
    }
    page->sector = (u16)(volume->layout.firstTableSector + (offset >> volume->layout.sectorShift));
    table = (volume->layout.tableFlags & FA_TABLES_ONE_ACTIVE) ? (volume->layout.tableFlags & FA_TABLES_ACTIVE) : 1;
    do {
        error = FaSectorReadTable(volume, page->data, page->sector, 0, volume->layout.sectorSize);
        if (error == FA_ERROR_DRIVER && volume->callback != NULL) {
            answer = volume->callback(volume->driverError);
            if (answer == FA_RETRY) {
                continue;
            }
            if (answer == FA_RETRY_NEXT_TABLE && volume->layout.activeTables >= 2 &&
                table < volume->layout.activeTables) {
                table++;
                page->sector += volume->layout.tableSectors;
                continue;
            }
        }
        if (error != 0) {
            return error;
        }
    } while (error != 0);
    return error;
}

// Looks for free clusters that are together. If there are not so many it gives the longest run that it found.
s32 FaTableFindFree(FaVolume* volume, u32 from, u32 to, u32 count, u32* start, u32* last) {
    u32 limit;
    u32 value;
    u32 found;
    u32 bestStart;
    u32 bestCount;
    s32 error;
    u32 hasWrapped;
    u32 firstFrom;
    u32 isCached;
    PF_CACHE_PAGE* page;
    hasWrapped = FALSE;
    *start = FA_UNKNOWN;
    *last = FA_UNKNOWN;
    found = 0;
    bestStart = FA_UNKNOWN;
    bestCount = 0;
    limit = volume->layout.clusters + 2;
    if (from < 2 || from >= limit) {
        from = 2;
    }
    if (to < 2 || to >= limit) {
        to = limit - 1;
    }
    firstFrom = from;
    error = FaCacheGetDataPage(volume, FA_UNKNOWN, &page, &isCached);
    if (error != 0) {
        return error;
    }
    error = FaTableLoadPage(volume, page, from);
    if (error != 0) {
        FaCacheFreeDataPage(volume, page);
        return error;
    }
    page->options = 0;

    while (from <= to) {
        if (limit <= from) {
            from = 2;
        }
        error = ReadInPage(volume, from, &value, page);
        if (error != 0) {
            return error;
        }
        if (value == 0) {
            if (*start == FA_UNKNOWN) {
                *start = from;
            }
            if (++found >= count) {
                *last = from;
                FaCacheFreeDataPage(volume, page);
                return 0;
            }
        } else {
            if (bestCount < found) {
                bestStart = *start;
                bestCount = found;
            }
            *start = FA_UNKNOWN;
            found = 0;
        }
        from++;
        if (!hasWrapped && !found && from > 2 && from == to) {
            to = firstFrom;
            from = 2;
            hasWrapped = TRUE;
        }
    }
    if (bestCount < found) {
        bestStart = *start;
        bestCount = found;
    }
    if (bestCount != 0) {
        *start = bestStart;
        *last = *start + bestCount - 1;
    }
    FaCacheFreeDataPage(volume, page);
    return 0;
}

s32 FaClusterClear(FaVolume* volume, u32 cluster) {
    PF_CACHE_PAGE* page;
    u32 isCached;
    u32 doneSize;
    u32 sector;
    u32 firstSector;
    u32 i;
    s32 error;
    error = FaCacheGetDataPage(volume, FA_UNKNOWN, &page, &isCached);
    if (error != 0) {
        return error;
    }
    firstSector = volume->layout.firstDataSector + ((cluster - 2) << volume->layout.clusterShift);
    for (i = 0; i < volume->layout.clusterSectors; i++) {
        sector = firstSector + i;
        error = FaSectorReadData(volume, page->data, sector, 0, volume->layout.sectorSize, &doneSize, TRUE);
        if (error != 0 || doneSize != volume->layout.sectorSize) {
            break;
        }
        FaFill(page->data, 0, volume->layout.sectorSize);
        error = FaSectorWriteData(volume, page->data, sector, 0, volume->layout.sectorSize, &doneSize, TRUE);
        if (error != 0 || doneSize != volume->layout.sectorSize) {
            break;
        }
    }
    FaCacheFreeDataPage(volume, page);
    return 0;
}

// Puts a cluster of the chain in the table of the user
static inline s32 Save(FaChain* chain, u32 cluster, u32 index) {
    if (chain->table.maxCount > chain->table.position && chain->table.maxCount != 0) {
        if (index == chain->table.position * (chain->table.interval + 1)) {
            chain->table.offset = 0;
            chain->table.clusters[chain->table.position] = cluster;
            chain->table.position++;
        } else {
            chain->table.offset++;
        }
        chain->table.savedIndex = index;
    }
    return 0;
}

s32 FaChainFindSaved(FaChain* chain, u32 index, u32* cluster, u32* isFound) {
    u32 current;
    u32 next;
    u32 position;
    u32 offset;
    s32 error;
    next = FA_UNKNOWN;
    *isFound = FALSE;
    if (chain->table.position == 0) {
        return 0;
    }
    if (chain->table.savedIndex >= index) {
        position = index / (chain->table.interval + 1);
        offset = index % (chain->table.interval + 1);
        if (offset == 0) {
            *cluster = chain->table.clusters[position];
            *isFound = TRUE;
        } else {
            current = chain->table.clusters[position];
            for (; offset != 0; offset--) {
                error = Read(chain->volume, current, &next);
                if (error != 0) {
                    return error;
                }
                if (next == 0) {
                    return FA_ERROR_FREE_CLUSTER;
                }
                current = next;
            }
            if (next == 0) {
                return FA_ERROR_FREE_CLUSTER;
            }
            if (next == kMarks[chain->volume->layout.type].last) {
                return 0;
            }
            *cluster = next;
            *isFound = TRUE;
        }
    } else {
        return 0;
    }
    return 0;
}

s32 FaChainFindSavedInPage(FaChain* chain, u32 index, u32* cluster, u32* isFound, PF_CACHE_PAGE* page) {
    u32 current;
    u32 next;
    u32 position;
    u32 offset;
    s32 error;
    next = FA_UNKNOWN;
    *isFound = FALSE;
    if (chain->table.position == 0) {
        return 0;
    }
    if (chain->table.savedIndex >= index) {
        position = index / (chain->table.interval + 1);
        offset = index % (chain->table.interval + 1);
        if (offset == 0) {
            *cluster = chain->table.clusters[position];
            *isFound = TRUE;
        } else {
            current = chain->table.clusters[position];
            for (; offset != 0; offset--) {
                error = ReadInPage(chain->volume, current, &next, page);
                if (error != 0) {
                    return error;
                }
                if (next == 0) {
                    return FA_ERROR_FREE_CLUSTER;
                }
                current = next;
            }
            if (next == 0) {
                return FA_ERROR_FREE_CLUSTER;
            }
            if (next == kMarks[chain->volume->layout.type].last) {
                return 0;
            }
            *cluster = next;
            *isFound = TRUE;
        }
    } else {
        return 0;
    }
    return 0;
}

s32 FaChainRead(FaChain* chain, u32 cluster, u32 index, u32* next, u32* isSaved) {
    s32 error;
    *next = FA_UNKNOWN;
    if (chain->table.clusters != NULL && *isSaved == TRUE) {
        error = FaChainFindSaved(chain, index, next, isSaved);
        if (error != 0) {
            return error;
        }
    }
    if (chain->table.clusters == NULL || *isSaved == FALSE) {
        error = Read(chain->volume, cluster, next);
        if (error != 0) {
            return error;
        }
        if (*next == 0) {
            return FA_ERROR_FREE_CLUSTER;
        }
        if (*next == FA_UNKNOWN) {
            return FA_ERROR_FULL;
        }
        if (chain->table.clusters != NULL && *next != kMarks[chain->volume->layout.type].last) {
            error = Save(chain, *next, index);
            if (error != 0) {
                return error;
            }
        }
    }
    return 0;
}

s32 FaChainReadInPage(FaChain* chain, u32 cluster, u32 index, u32* next, u32* isSaved, PF_CACHE_PAGE* page) {
    s32 error;
    *next = FA_UNKNOWN;
    if (chain->table.clusters != NULL && *isSaved == TRUE) {
        error = FaChainFindSavedInPage(chain, index, next, isSaved, page);
        if (error != 0) {
            return error;
        }
    }
    if (chain->table.clusters == NULL || *isSaved == FALSE) {
        error = ReadInPage(chain->volume, cluster, next, page);
        if (error != 0) {
            return error;
        }
        if (*next == 0) {
            return FA_ERROR_FREE_CLUSTER;
        }
        if (*next == FA_UNKNOWN) {
            return FA_ERROR_FULL;
        }
        if (chain->table.clusters != NULL && *next != kMarks[chain->volume->layout.type].last) {
            error = Save(chain, *next, index);
            if (error != 0) {
                return error;
            }
        }
    }
    return 0;
}

static inline s32 Forget(FaChain* chain, u32 index) {
    u32 position;
    position = index / (chain->table.interval + 1);
    if (chain->table.maxCount >= position) {
        if (index % (chain->table.interval + 1) == 0) {
            chain->table.clusters[position] = 0;
        }
        if (chain->table.savedIndex >= index) {
            chain->table.position = (index - 1) / (chain->table.interval + 1);
            chain->table.offset = (index - 1) % (chain->table.interval + 1);
            chain->table.savedIndex = index - 1;
        }
    }
    return 0;
}

s32 FaChainWrite(FaChain* chain, u32 cluster, u32 index, u32 next, u32 isSaved) {
    s32 error;
    u32 saved;
    error = Write(chain->volume, cluster, next);
    if (error != 0) {
        return error;
    }
    if (chain->table.clusters != NULL && isSaved == TRUE) {
        if (next == 0) {
            Forget(chain, index);
        } else if (cluster != kMarks[chain->volume->layout.type].last) {
            error = FaChainFindSaved(chain, index, &saved, &isSaved);
            if (error != 0) {
                return error;
            }
            if (isSaved == FALSE) {
                error = Save(chain, cluster, index);
                if (error != 0) {
                    return error;
                }
            }
        }
    }
    return 0;
}

s32 FaChainWriteInPage(FaChain* chain, u32 cluster, u32 index, u32 next, u32 isSaved, PF_CACHE_PAGE* page) {
    s32 error;
    u32 saved;
    error = WriteInPage(chain->volume, cluster, next, page);
    if (error != 0) {
        return error;
    }
    if (chain->table.clusters != NULL && isSaved == TRUE) {
        if (next == 0) {
            Forget(chain, index);
        } else if (cluster != kMarks[chain->volume->layout.type].last) {
            error = FaChainFindSavedInPage(chain, index, &saved, &isSaved, page);
            if (error != 0) {
                return error;
            }
            if (isSaved == FALSE) {
                error = Save(chain, cluster, index);
                if (error != 0) {
                    return error;
                }
            }
        }
    }
    return 0;
}

static inline s32 WriteAllTables(FaVolume* volume, PF_CACHE_PAGE* page) {
    u16 i;
    u32 sector;
    s32 firstError;
    s32 error;
    firstError = 0;
    sector = page->sector;
    for (i = 0; i < volume->layout.activeTables; i++) {
        error = FaSectorWriteTable(volume, page->data, sector, 0, volume->layout.sectorSize);
        if (error != 0 && firstError == 0) {
            firstError = error;
        }
        sector += volume->layout.tableSectors;
    }
    return firstError;
}

// Makes a chain with free clusters that are together, which can be less than the ones it was asked for
s32 FaChainCreate(FaChain* chain, u32 count, u32 index, u32* start, u32* last, u32 isCleared) {
    FaVolume* volume;
    u32 endMark;
    u32 firstCluster;
    u32 lastCluster;
    u32 cluster;
    s32 error;
    u32 isCached;
    PF_CACHE_PAGE* page;
    volume = chain->volume;
    endMark = kMarks[volume->layout.type].last;
    *start = FA_UNKNOWN;
    *last = FA_UNKNOWN;
    lastCluster = FA_UNKNOWN;
    error = FaTableFindFree(volume, volume->lastFreeCluster, FA_UNKNOWN, count, &firstCluster, &lastCluster);
    if (error != 0) {
        return error;
    }
    if (firstCluster == FA_UNKNOWN) {
        return 0;
    }
    if (isCleared != FALSE) {
        error = FaClusterClear(volume, firstCluster);
        if (error != 0) {
            return error;
        }
    }
    error = FaCacheGetDataPage(volume, FA_UNKNOWN, &page, &isCached);
    if (error != 0) {
        return error;
    }
    error = FaTableLoadPage(volume, page, firstCluster);
    if (error != 0) {
        FaCacheFreeDataPage(volume, page);
        return error;
    }
    page->options = 0;

    for (cluster = firstCluster; cluster < lastCluster; cluster++) {
        error = FaChainWriteInPage(chain, cluster, index, cluster + 1, TRUE, page);
        if (error != 0) {
            FaCacheFreeDataPage(volume, page);
            return error;
        }
        if ((volume->infoFlags & FA_INFO_VALID) && volume->freeClusters != FA_UNKNOWN && volume->freeClusters != 0 &&
            (volume->layout.type != FAT32 || lastCluster != volume->layout.rootCluster)) {
            volume->freeClusters--;
        }
        if (*start == FA_UNKNOWN) {
            *start = cluster;
        }
        *last = cluster;
        index++;
    }
    if (lastCluster != FA_UNKNOWN) {
        error = FaChainWriteInPage(chain, lastCluster, index, endMark, TRUE, page);
        if (error != 0) {
            FaCacheFreeDataPage(volume, page);
            return error;
        }
        if (*start == FA_UNKNOWN) {
            *start = cluster;
        }
        *last = cluster;
        if (volume->freeClusters != FA_UNKNOWN && volume->freeClusters != 0 &&
            (volume->layout.type != FAT32 || lastCluster != volume->layout.rootCluster)) {
            volume->freeClusters--;
        }
    }
    volume->lastFreeCluster = lastCluster + 1;
    chain->last.cluster = lastCluster;
    chain->last.maxIndex = index;
    *last = lastCluster;

    error = WriteAllTables(volume, page);
    if (error != 0) {
        FaCacheFreeDataPage(volume, page);
        return error;
    }
    FaCacheFreeDataPage(volume, page);
    if (volume->layout.type == FAT32 && (volume->infoFlags & FA_INFO_UPDATE)) {
        if (FaTableWriteInfo(volume) != 0) {
            volume->freeClusters = FA_UNKNOWN;
            volume->infoFlags &= ~FA_INFO_VALID;
        }
    }
    return 0;
}

static inline s32 CreateOrFree(FaChain* chain, u32 count, u32 index, u32* start, u32* last) {
    s32 error;
    error = FaChainCreate(chain, count, index, start, last, FALSE);
    if (error != 0) {
        if (*start != FA_UNKNOWN) {
            FaChainFree(chain, *start, index, FA_UNKNOWN);
        }
        *start = FA_UNKNOWN;
        *last = FA_UNKNOWN;
        return error;
    }
    return 0;
}

// Gives in `start` the first of the clusters that it added, and in `last` the cluster where it stopped
s32 FaChainWalk(FaChain* chain, u32 index, u32 mode, u32 count, u32* start, u32* last) {
    s32 error;
    u32 badMark;
    u32 endMark;
    u32 cluster;
    u32 next;
    u32 steps;
    u32 missing;
    u32 position;
    u32* startAddress;
    u32 accessCluster;
    u32 isCached;
    u32 isSaved;
    PF_CACHE_PAGE* page;
    badMark = kMarks[chain->volume->layout.type].bad;
    endMark = kMarks[chain->volume->layout.type].end;
    *last = FA_UNKNOWN;
    *start = FA_UNKNOWN;
    if (chain->lastAccess.index != 0 && chain->lastAccess.index <= index) {
        accessCluster = chain->lastAccess.cluster;
        startAddress = &accessCluster;
        steps = index - chain->lastAccess.index;
        position = chain->lastAccess.index + 1;
    } else {
        startAddress = chain->startAddress;
        steps = index;
        position = 1;
    }
    cluster = *startAddress;
    next = *startAddress;

    if (mode == FA_WALK_APPEND) {
        if (steps != 0 && count != 0) {
            steps = steps + count - 1;
        } else {
            steps = count;
        }
        missing = steps;
        if (chain->last.cluster != 0) {
            steps = 0;
            missing = chain->last.maxIndex + count - index;
            cluster = chain->last.cluster;
            next = kMarks[chain->volume->layout.type].last;
            position = chain->last.maxIndex + 1;
        }
    } else {
        if (mode == FA_WALK_EXTEND && cluster == 0) {
            steps++;
        }
        missing = steps;
    }

    if (steps != 0) {
        error = FaCacheGetDataPage(chain->volume, FA_UNKNOWN, &page, &isCached);
        if (error != 0) {
            return error;
        }
        error = FaTableLoadPage(chain->volume, page, cluster);
        if (error != 0) {
            FaCacheFreeDataPage(chain->volume, page);
            return error;
        }
        page->options = 0;
        isSaved = TRUE;
        while (steps-- != 0 && cluster < badMark) {
            if (cluster != 0) {
                error = FaChainReadInPage(chain, cluster, position, &next, &isSaved, page);
                if (error != 0 && next != FA_UNKNOWN) {
                    FaCacheFreeDataPage(chain->volume, page);
                    return error;
                }
            } else {
                next = kMarks[chain->volume->layout.type].last;
                position--;
            }
            if ((next < 2 || next >= chain->volume->layout.clusters + 2) && next < endMark) {
                FaCacheFreeDataPage(chain->volume, page);
                return FA_ERROR_BAD_CLUSTER;
            }
            if (mode != FA_WALK_FIND && next >= endMark) {
                break;
            }
            cluster = next;
            position++;
        }
        missing = steps;
        FaCacheFreeDataPage(chain->volume, page);
    }

    if (mode != FA_WALK_FIND && next >= endMark) {
        *start = 0;
        error = CreateOrFree(chain, ++missing, position, start, &next);
        if (error != 0) {
            return error;
        }
        if (next == FA_UNKNOWN) {
            return FA_ERROR_FULL;
        }
        if (*startAddress == 0) {
            *startAddress = *start;
        } else {
            error = FaChainWrite(chain, cluster, position - 1, *start, TRUE);
            if (error != 0) {
                return error;
            }
        }
        cluster = next;
    }
    *last = cluster;
    return 0;
}

s32 FaChainCountContinuous(FaChain* chain, u32 firstCluster, u32 index, u32 size, u32* sectors) {
    FaVolume* volume;
    u32 cluster;
    s32 error;
    u32 next;
    u32 isSaved;
    volume = chain->volume;
    next = FA_UNKNOWN;
    cluster = firstCluster;
    isSaved = TRUE;
    while (next != 0) {
        error = FaChainRead(chain, cluster, index, &next, &isSaved);
        if (error != 0) {
            return error;
        }
        if (cluster + 1 != next) {
            if (next == kMarks[volume->layout.type].last) {
                chain->last.cluster = cluster;
                chain->last.maxIndex = index - 1;
            }
            break;
        }
        chain->hint->index++;
        chain->hint->cluster = next;
        *sectors += volume->layout.clusterSectors;
        if (*sectors << volume->layout.sectorShift >= size) {
            break;
        }
        cluster = next;
        index++;
    }
    return 0;
}

s32 FaChainCountFrom(FaChain* chain, u32 firstCluster, u32 index, u32 size, u32* count) {
    FaVolume* volume;
    u32 cluster;
    u32 totalSize;
    s32 error;
    u32 next;
    u32 isSaved;
    volume = chain->volume;
    next = FA_UNKNOWN;
    cluster = firstCluster;
    isSaved = TRUE;
    totalSize = 0;
    while (next != 0) {
        totalSize += volume->layout.sectorSize * volume->layout.clusterSectors;
        (*count)++;
        if (totalSize >= size) {
            break;
        }
        error = FaChainRead(chain, cluster, index, &next, &isSaved);
        if (error != 0) {
            return error;
        }
        if (next == kMarks[volume->layout.type].last) {
            chain->last.cluster = cluster;
            chain->last.maxIndex = index - 1;
            break;
        }
        cluster = next;
        index++;
    }
    return 0;
}

static inline s32 Find(FaChain* chain, u32 index, u32 canExtend, u32* cluster) {
    s32 error;
    u32 start;
    u32 last;
    *cluster = FA_UNKNOWN;
    error = FaChainWalk(chain, index, canExtend ? FA_WALK_EXTEND : FA_WALK_FIND, 0, &start, &last);
    if (error != 0) {
        return error;
    }
    if (last >= 2 && last < chain->volume->layout.clusters + 2) {
        *cluster = last;
    }
    return 0;
}

s32 FaChainGetCluster(FaChain* chain, u32 index, u32 canExtend, u32* cluster) {
    FaVolume* volume;
    FaHint* hint;
    u32 type;
    s32 error;
    u32 isFound;
    volume = chain->volume;
    type = volume->layout.type;
    hint = chain->hint;
    if (*chain->startAddress == 0 && canExtend == FALSE) {
        *cluster = FA_UNKNOWN;
        return 0;
    }
    if (*chain->startAddress == FA_CLUSTER_ROOT) {
        if (type <= FAT16) {
            *cluster = FA_UNKNOWN;
            return 0;
        }
        *chain->startAddress = volume->layout.rootCluster;
    }
    if (chain->table.clusters != NULL && canExtend == FALSE) {
        error = FaChainFindSaved(chain, index, cluster, &isFound);
        if (error != 0) {
            return error;
        }
        if (isFound == TRUE) {
            hint->stamp = chain->stamp;
            hint->index = index;
            hint->cluster = *cluster;
            return 0;
        }
    }
    error = Find(chain, index, canExtend, cluster);
    if (error != 0) {
        return error;
    }
    if (*cluster == FA_UNKNOWN) {
        return 0;
    }
    hint->stamp = chain->stamp;
    hint->index = index;
    hint->cluster = *cluster;
    return 0;
}

static inline s32 Append(FaChain* chain, u32 index, u32 count, u32* cluster) {
    s32 error;
    u32 start;
    u32 last;
    *cluster = FA_UNKNOWN;
    error = FaChainWalk(chain, index, FA_WALK_APPEND, count, &start, &last);
    if (error != 0) {
        return error;
    }
    if (start >= 2 && start < chain->volume->layout.clusters + 2) {
        *cluster = start;
    }
    return 0;
}

s32 FaChainAppend(FaChain* chain, u32 index, u32 count, u32* cluster) {
    FaVolume* volume;
    FaHint* hint;
    u32 type;
    s32 error;
    volume = chain->volume;
    type = volume->layout.type;
    hint = chain->hint;
    if (*chain->startAddress == FA_CLUSTER_ROOT) {
        if (type <= FAT16) {
            *cluster = FA_UNKNOWN;
            return 0;
        }
        *chain->startAddress = volume->layout.rootCluster;
    }
    error = Append(chain, index, count, cluster);
    if (error != 0) {
        return error;
    }
    if (*cluster == FA_UNKNOWN) {
        return 0;
    }
    hint->stamp = chain->stamp;
    hint->index = index;
    hint->cluster = *cluster;
    return 0;
}

static inline s32 GetRootSector(FaVolume* volume, u32 index, u32* sector) {
    if (index >= volume->layout.rootSectors) {
        *sector = FA_UNKNOWN;
        return 0;
    }
    *sector = volume->layout.firstRootSector + index;
    return 0;
}

s32 FaChainGetSectorWithMode(FaChain* chain, u32 sectorIndex, u32 mode, u32 size, u32* sector) {
    s32 error;
    FaVolume* volume;
    u32 type;
    u32 index;
    u32 cluster;
    u32 sectors;
    u32 hasRest;
    u32 count;
    volume = chain->volume;
    type = volume->layout.type;
    if (*chain->startAddress == FA_CLUSTER_ROOT && type <= FAT16) {
        error = GetRootSector(volume, sectorIndex, sector);
        if (error != 0) {
            return error;
        }
        return 0;
    }

    index = sectorIndex >> volume->layout.clusterShift;
    if (mode == FA_WALK_APPEND) {
        sectors = size / volume->layout.sectorSize;
        hasRest = (size - sectors * volume->layout.sectorSize) != 0;
        count = (sectors + hasRest) / volume->layout.clusterSectors;
        count += (sectors + hasRest) % volume->layout.clusterSectors != 0;
        error = FaChainAppend(chain, index, count, &cluster);
        if (error != 0) {
            return error;
        }
    } else {
        error = FaChainGetCluster(chain, index, mode, &cluster);
        if (error != 0) {
            return error;
        }
    }
    if (cluster == FA_UNKNOWN) {
        *sector = FA_UNKNOWN;
        return 0;
    }
    *sector = (((cluster - 2) << volume->layout.clusterShift) + volume->layout.firstDataSector) +
        (sectorIndex & (volume->layout.clusterSectors - 1));
    return 0;
}

s32 FaChainGetSector(FaChain* chain, u32 sectorIndex, u32 canExtend, u32* sector) {
    s32 error;
    u32 mode;
    mode = canExtend ? FA_WALK_EXTEND : FA_WALK_FIND;
    error = FaChainGetSectorWithMode(chain, sectorIndex, mode, 0, sector);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaChainAppendSectors(FaChain* chain, u32 sectorIndex, u32 size, u32* sector) {
    s32 error = FaChainGetSectorWithMode(chain, sectorIndex, FA_WALK_APPEND, size, sector);
    if (error != 0) {
        return error;
    }
    return 0;
}

// Gives how many sectors are together from there, until `size`
s32 FaChainGetSectors(FaChain* chain, u32 sectorIndex, u32 size, u32* sector, u32* count) {
    FaVolume* volume;
    u32 index;
    u32 cluster;
    s32 error;
    cluster = FA_UNKNOWN;
    volume = chain->volume;
    if (*sector != FA_UNKNOWN) {
        cluster = ((*sector - volume->layout.firstDataSector) >> volume->layout.clusterShift) + 2;
    } else {
        error = FaChainGetSector(chain, sectorIndex, FALSE, sector);
        if (error != 0) {
            return error;
        }
        if (*sector != FA_UNKNOWN) {
            cluster = ((*sector - volume->layout.firstDataSector) >> volume->layout.clusterShift) + 2;
        }
    }
    if (*sector != FA_UNKNOWN) {
        *count = volume->layout.firstDataSector + ((cluster - 1) << volume->layout.clusterShift) - *sector;
    } else {
        *count = 0;
    }
    if (*sector != FA_UNKNOWN && (*count << volume->layout.sectorShift) < size) {
        index = sectorIndex >> volume->layout.clusterShift;
        error = FaChainCountContinuous(chain, cluster, index + 1, size, count);
        if (error != 0) {
            return error;
        }
    }
    return 0;
}

s32 FaChainCountClusters(FaChain* chain, u32 size, u32* count) {
    u32 cluster;
    u32 index;
    s32 error;
    *count = 0;
    if (*chain->startAddress < 2) {
        return 0;
    }
    if (chain->last.cluster != 0) {
        *count = chain->last.maxIndex + 1;
        return 0;
    }
    if (chain->hint->cluster != 0) {
        if (size <= (chain->hint->index +
                     1) * (chain->volume->layout.sectorSize * chain->volume->layout.clusterSectors)) {
            *count = chain->hint->index + 1;
            return 0;
        }
        *count = chain->hint->index;
        cluster = chain->hint->cluster;
        index = chain->hint->index + 1;
        size -= chain->hint->index * (chain->volume->layout.sectorSize * chain->volume->layout.clusterSectors);
    } else {
        cluster = *chain->startAddress;
        index = 1;
    }
    error = FaChainCountFrom(chain, cluster, index, size, count);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaTableCountFree(FaVolume* volume, u32* count) {
    u32 cluster;
    s32 error;
    u32 next;
    u32 isCached;
    PF_CACHE_PAGE* page;
    if ((volume->infoFlags & FA_INFO_VALID) != 0 && volume->freeClusters != FA_UNKNOWN) {
        *count = volume->freeClusters;
        return 0;
    }
    *count = 0;
    cluster = 2;
    error = FaCacheGetDataPage(volume, FA_UNKNOWN, &page, &isCached);
    if (error != 0) {
        return error;
    }
    error = FaTableLoadPage(volume, page, cluster);
    if (error != 0) {
        FaCacheFreeDataPage(volume, page);
        return error;
    }
    page->options = 0;
    for (; cluster >= 2 && cluster < volume->layout.clusters + 2; cluster++) {
        error = ReadInPage(volume, cluster, &next, page);
        if (error != 0) {
            FaCacheFreeDataPage(volume, page);
            return error;
        }
        if (next == 0) {
            (*count)++;
        }
    }
    FaCacheFreeDataPage(volume, page);
    volume->infoFlags |= FA_INFO_VALID;
    volume->freeClusters = *count;
    if (volume->layout.type == FAT32 && (volume->infoFlags & FA_INFO_UPDATE) != 0) {
        error = FaTableWriteInfo(volume);
        if (error != 0) {
            volume->freeClusters = FA_UNKNOWN;
            volume->infoFlags &= ~FA_INFO_VALID;
        }
    }
    return 0;
}

// Without an index it does not change the table of the user
s32 FaChainFree(FaChain* chain, u32 cluster, u32 index, u32 size) {
    s32 error;
    FaVolume* volume = chain->volume;
    u32 endMark;
    u32 next;
    u32 sizeLeft;
    u32 clusterSize;
    u32 isCached;
    PF_CACHE_PAGE* page;
    if (cluster == 0) {
        return 0;
    }
    endMark = kMarks[volume->layout.type].end;
    if (size != 0) {
        sizeLeft = size;
        clusterSize = volume->layout.sectorSize << volume->layout.clusterShift;
    } else {
        return 0;
    }
    error = FaCacheGetDataPage(volume, FA_UNKNOWN, &page, &isCached);
    if (error != 0) {
        return error;
    }
    error = FaTableLoadPage(volume, page, cluster);
    if (error != 0) {
        FaCacheFreeDataPage(volume, page);
        return error;
    }
    page->options = FA_PAGE_WRITE_ALL;

    next = cluster;
    while (cluster < endMark) {
        if (size != 0 && sizeLeft == 0) {
            break;
        }
        error = ReadInPage(volume, cluster, &next, page);
        if (error != 0) {
            FaCacheFreeDataPage(volume, page);
            return error;
        }
        if (next == 0) {
            error = WriteAllTables(volume, page);
            if (error != 0) {
                FaCacheFreeDataPage(volume, page);
                return error;
            }
            FaCacheFreeDataPage(volume, page);
            return 0;
        }
        if (index != FA_UNKNOWN) {
            error = FaChainWriteInPage(chain, cluster, index, 0, TRUE, page);
            index++;
        } else {
            error = WriteInPage(volume, cluster, 0, page);
        }
        if (error != 0) {
            FaCacheFreeDataPage(volume, page);
            return error;
        }
        if (size != 0 && sizeLeft != 0) {
            if (sizeLeft <= clusterSize) {
                sizeLeft = 0;
            } else {
                sizeLeft -= clusterSize;
            }
        }
        if (volume->freeClusters != FA_UNKNOWN) {
            volume->freeClusters++;
        }
        cluster = next;
    }

    error = WriteAllTables(volume, page);
    if (error != 0) {
        FaCacheFreeDataPage(volume, page);
        return error;
    }
    FaCacheFreeDataPage(volume, page);
    if (volume->layout.type == FAT32 && (volume->infoFlags & FA_INFO_UPDATE) != 0) {
        error = FaTableWriteInfo(volume);
        if (error != 0) {
            volume->freeClusters = FA_UNKNOWN;
            volume->infoFlags &= ~FA_INFO_VALID;
        }
    }
    return 0;
}

s32 FaTableFindPrevious(FaVolume* volume, u32 cluster, u32 wanted, u32* previous) {
    s32 error;
    u32 endMark;
    u32 next;
    PF_CACHE_PAGE* page;
    u32 isCached;
    endMark = kMarks[volume->layout.type].end;
    *previous = FA_UNKNOWN;
    error = FaCacheGetDataPage(volume, FA_UNKNOWN, &page, &isCached);
    if (error != 0) {
        return error;
    }
    page->options = 0;
    while (cluster < endMark) {
        error = ReadInPage(volume, cluster, &next, page);
        if (error != 0) {
            FaCacheFreeDataPage(volume, page);
            return error;
        }
        if (wanted == next) {
            *previous = cluster;
            return 0;
        }
        cluster--;
        if ((cluster < 2 || cluster >= volume->layout.clusters + 2) && cluster < endMark) {
            *previous = wanted;
            return 0;
        }
    }
    FaCacheFreeDataPage(volume, page);
    return FA_ERROR_FREE_CLUSTER;
}

s32 FaTableClear(FaVolume* volume) {
    u32 sector;
    PF_CACHE_PAGE* page;
    s32 error;
    u32 isCached;
    error = FaCacheGetTablePage(volume, FA_UNKNOWN, &page, &isCached);
    if (error != 0) {
        return error;
    }
    FaFill(page->data, 0, volume->layout.sectorSize);
    for (sector = volume->layout.reservedSectors; sector < volume->layout.firstRootSector; sector++) {
        error = FaCacheWriteTableSector(volume, page->data, sector);
        if (error != 0) {
            FaCacheFreeTablePage(volume, page);
            return error;
        }
    }
    FaCacheFreeTablePage(volume, page);

    error = Write(volume, 0, volume->layout.media | kMarks[volume->layout.type].firstValue);
    if (error != 0) {
        return error;
    }
    error = Write(volume, 1, kMarks[volume->layout.type].secondValue);
    if (error != 0) {
        return error;
    }
    error = FaCacheFlushTable(volume);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaTableMakeRoot(FaVolume* volume) {
    s32 error;
    u32 sector;
    u32 doneSize;
    u32 i;
    u32 isCached;
    PF_CACHE_PAGE* page;
    error = Write(volume, volume->layout.rootCluster, kMarks[volume->layout.type].last);
    if (error != 0) {
        return error;
    }
    error = FaCacheFlushTable(volume);
    if (error != 0) {
        return error;
    }
    error = FaCacheGetDataPage(volume, FA_UNKNOWN, &page, &isCached);
    if (error != 0) {
        return error;
    }
    FaFill(page->data, 0, volume->layout.sectorSize);
    sector = volume->layout.firstDataSector + ((volume->layout.rootCluster - 2) << volume->layout.clusterShift);
    for (i = 0; i < volume->layout.clusterSectors; i++) {
        error = FaSectorWriteData(volume, page->data, sector + i, 0, volume->layout.sectorSize, &doneSize, FALSE);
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
    return 0;
}

#define INFO_FREE_CLUSTERS 488

s32 FaTableWriteInfo(FaVolume* volume) {
    s32 error;
    PF_CACHE_PAGE* page;
    u32 isCached;
    u32 doneSize;
    error = 0;
    if ((volume->infoFlags & FA_INFO_VALID) != 0) {
        error = FaCacheGetDataPage(volume, FA_UNKNOWN, &page, &isCached);
        if (error != 0) {
            return error;
        }
        error = FaSectorReadData(volume, page->data, volume->layout.infoSector, 0, volume->layout.sectorSize,
                                 &doneSize, FALSE);
        if (error == 0 && doneSize != volume->layout.sectorSize) {
            error = FA_ERROR_IO;
        }
        if (error == 0) {
            if ((u32)(page->data + INFO_FREE_CLUSTERS) & 3) {
                page->data[INFO_FREE_CLUSTERS] = volume->freeClusters;
                page->data[INFO_FREE_CLUSTERS + 1] = volume->freeClusters >> 8;
                page->data[INFO_FREE_CLUSTERS + 2] = volume->freeClusters >> 16;
                page->data[INFO_FREE_CLUSTERS + 3] = volume->freeClusters >> 24;
            } else {
                ((u32*)page->data)[INFO_FREE_CLUSTERS / sizeof(u32)] = FA_SWAP32(volume->freeClusters);
            }
            error = FaSectorWriteData(volume, page->data, volume->layout.infoSector, 0, volume->layout.sectorSize,
                                      &doneSize, FALSE);
            if (error == 0 && doneSize != volume->layout.sectorSize) {
                error = FA_ERROR_IO;
            }
        }
        FaCacheFreeDataPage(volume, page);
    }
    return error;
}

void FaHintInit(FaHint* hint) {
    hint->index = 0;
    hint->cluster = 0;
    hint->stamp = 0;
}

// Follows the chain for so many bytes. Gives the last cluster that has them and the one after it.
s32 FaChainTrace(FaChain* chain, u32 cluster, u32 size, u32* last, u32* afterLast) {
    s32 error;
    u32 next;
    u32 previous = cluster;
    u32 index;
    u32 clusterSize;
    u32 count;
    FaVolume* volume;
    u32 i;
    u32 isSaved;
    *last = 0;
    *afterLast = 0;
    if (*chain->startAddress < 2) {
        return 0;
    }
    if (cluster < 2) {
        return 0;
    }
    if (size == 0) {
        return 0;
    }
    volume = chain->volume;
    if (size == FA_UNKNOWN && chain->last.cluster != 0) {
        *last = chain->last.cluster;
        *afterLast = kMarks[volume->layout.type].last;
        return 0;
    }

    clusterSize = volume->layout.sectorSize * volume->layout.clusterSectors;
    count = size / clusterSize;
    if (size % clusterSize != 0) {
        count++;
    }
    if (*chain->startAddress == cluster) {
        index = 1;
    } else {
        index = chain->hint->index + 1;
    }
    next = FA_UNKNOWN;
    isSaved = TRUE;
    for (i = 0; i < count; i++) {
        error = FaChainRead(chain, cluster, index, &next, &isSaved);
        if (error != 0) {
            return error;
        }
        previous = cluster;
        if (next == kMarks[volume->layout.type].last) {
            chain->last.cluster = cluster;
            chain->last.maxIndex = index - 1;
            break;
        }
        cluster = next;
        index++;
    }
    chain->hint->index = index - 1;
    *last = previous;
    *afterLast = next;
    return 0;
}

s32 FaTableWrite(FaVolume* volume, u32 cluster, u32 value) {
    s32 error;
    switch (volume->layout.type) {
    case FAT12:
        if (value > 0xFFF) {
            error = FA_ERROR_RANGE;
            break;
        }
        error = Fat12Write(volume, cluster, value);
        break;
    case FAT16:
        if (value > 0xFFFF) {
            error = FA_ERROR_RANGE;
            break;
        }
        error = Fat16Write(volume, cluster, value);
        break;
    case FAT32:
        if (value > 0xFFFFFFF) {
            error = FA_ERROR_RANGE;
            break;
        }
        error = Fat32Write(volume, cluster, value);
        break;
    default:
        error = FA_ERROR_TYPE;
        break;
    }
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaTableRead(FaVolume* volume, u32 cluster, u32* value) {
    s32 error;
    switch (volume->layout.type) {
    case FAT12:
        error = Fat12Read(volume, cluster, value);
        break;
    case FAT16:
        error = Fat16Read(volume, cluster, value);
        break;
    case FAT32:
        error = Fat32Read(volume, cluster, value);
        break;
    default:
        *value = FA_UNKNOWN;
        error = FA_ERROR_TYPE;
        break;
    }
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaChainCreateContinuous(FaChain* chain, u32 size, u32* start, u32* last, u32* doneSize) {
    u32 clusterSize;
    u32 count;
    u32 created;
    s32 error;
    clusterSize = chain->volume->layout.sectorSize << chain->volume->layout.clusterShift;
    count = size / clusterSize;
    if (size % clusterSize != 0) {
        count++;
    }
    error = CreateOrFree(chain, count, 1, start, last);
    if (error != 0) {
        return error;
    }
    if (*start == FA_UNKNOWN || *last == FA_UNKNOWN) {
        *doneSize = 0;
        return 0;
    }
    created = *last - *start + 1;
    if (count == created) {
        *doneSize = size;
    } else {
        *doneSize = created * clusterSize;
    }
    return 0;
}

s32 FaChainReset(FaChain* chain, u32* start) {
    chain->startAddress = start;
    chain->stamp = 1;
    if (chain->hint != NULL) {
        chain->hint->stamp = 0;
    }
    chain->lastAccess.cluster = 0;
    chain->lastAccess.index = 0;
    chain->last.cluster = 0;
    chain->last.maxIndex = 0;
    chain->table.clusters = NULL;
    return 0;
}

s32 FaChainInit(FaChain* chain, FaHint* hint, FaVolume* volume, u32* start) {
    chain->hint = hint;
    chain->volume = volume;
    chain->startAddress = start;
    chain->stamp = 1;
    if (hint != NULL) {
        hint->stamp = 0;
    }
    chain->lastAccess.cluster = 0;
    chain->lastAccess.index = 0;
    chain->last.cluster = 0;
    chain->last.maxIndex = 0;
    chain->table.clusters = NULL;
    return 0;
}

s32 FaChainFinalize(FaChain* chain) {
    chain->table.clusters = NULL;
    return 0;
}

u32 FaTableGetEndMark(FaVolume* volume) {
    return kMarks[volume->layout.type].last;
}
