#include "revolution/fa_internal.h"

static FaVolume* GetVolume(PF_FILE* file) {
    if (file == NULL) {
        return NULL;
    }
    return file->file->entry.volume;
}

// The next access starts to follow the chain there
void FaFileSaveLastAccess(PF_FILE* file, u32 sector) {
    FaVolume* volume;
    if (file->cursor.position == 0) {
        file->file->chain.lastAccess.cluster = 0;
        file->file->chain.lastAccess.index = 0;
    } else {
        volume = GetVolume(file);
        if ((file->cursor.position & (volume->layout.sectorSize - 1)) == 0 &&
            (file->cursor.sectorIndex & (volume->layout.clusterSectors - 1)) == 0) {
            if (file->cursor.sectorIndex != 0) {
                file->file->chain.lastAccess.index = (file->cursor.sectorIndex - 1) >> volume->layout.clusterShift;
                file->file->chain.lastAccess.cluster =
                    ((sector - 1 - volume->layout.firstDataSector) >> volume->layout.clusterShift) + 2;
            }
        } else {
            file->file->chain.lastAccess.index = file->cursor.sectorIndex >> volume->layout.clusterShift;
            file->file->chain.lastAccess.cluster =
                ((sector - volume->layout.firstDataSector) >> volume->layout.clusterShift) + 2;
        }
    }
}

// The size of the file stays as it is
s32 FaFileAppendClusters(PF_FILE* file, u32 size, u32* doneSize) {
    s32 error;
    FaVolume* volume;
    u32 continuousSize;
    FaCursor cursor;
    FaHint hint;
    u32 sector;
    u32 sectors;
    *doneSize = 0;
    if ((file->file->flags & FA_FILE_USED) == 0 || (file->file->flags & FA_FILE_OPEN) == 0) {
        return FA_ERROR_NOT_OPEN;
    }
    volume = GetVolume(file);
    cursor = file->cursor;
    hint = file->hint;
    file->file->chain.hint = &file->hint;
    sector = FA_UNKNOWN;
    if ((volume->infoFlags & FA_INFO_VALID) != 0 && volume->freeClusters == 0) {
        return FA_ERROR_FULL;
    }

    FaCursorMoveToClusterEnd(file, file->file->entry.fileSize + size);
    if (file->cursor.position == FA_UNKNOWN) {
        *doneSize = 0;
        return FA_ERROR_TOO_LARGE;
    }
    error = FaChainAppendSectors(&file->file->chain, file->cursor.sectorIndex, size, &sector);
    if (error != 0) {
        file->cursor = cursor;
        file->hint = hint;
        return error;
    }
    sectors = 0;
    error = FaChainGetSectors(&file->file->chain, file->cursor.sectorIndex, size, &sector, &sectors);
    file->cursor = cursor;
    file->hint = hint;
    if (error != 0) {
        return error;
    }
    if (sector == FA_UNKNOWN) {
        FaCursorMoveToEnd(file);
        return FA_ERROR_NO_SECTOR;
    }

    continuousSize = sectors << volume->layout.sectorShift;
    if (size < continuousSize) {
        continuousSize = size;
    }
    *doneSize = continuousSize;
    return 0;
}

// Frees the clusters after the ones that the size of the file needs
s32 FaFileFreeUnused(PF_FILE* file) {
    s32 error;
    FaVolume* volume;
    u32 index;
    u32 clusterSize;
    u32 last;
    u32 unused;
    u32 endMark;
    if ((file->file->flags & FA_FILE_USED) == 0 || (file->file->flags & FA_FILE_OPEN) == 0) {
        return FA_ERROR_NOT_OPEN;
    }
    volume = GetVolume(file);
    file->file->chain.hint = &file->hint;
    index = FA_UNKNOWN;
    if (file->file->chain.last.maxIndex != 0) {
        clusterSize = volume->layout.sectorSize << volume->layout.clusterShift;
        if (file->file->chain.last.maxIndex + 1 ==
            (file->file->entry.fileSize >> (volume->layout.sectorShift + volume->layout.clusterShift)) +
            ((file->file->entry.fileSize & (clusterSize - 1)) ? 1 : 0)) {
            return 0;
        }
    }

    if (file->file->entry.fileSize != 0) {
        error = FaChainTrace(&file->file->chain, file->file->entry.startCluster, file->file->entry.fileSize, &last,
                             &unused);
        if (error != 0) {
            return error;
        }
    } else {
        last = 0;
        unused = file->file->entry.startCluster;
    }
    if (unused != 0) {
        endMark = FaTableGetEndMark(volume);
        if (unused != endMark) {
            if (last != 0) {
                error = FaTableWrite(volume, last, endMark);
                if (error != 0) {
                    return error;
                }
                file->file->chain.last.cluster = last;
                clusterSize = volume->layout.sectorSize << volume->layout.clusterShift;
                file->file->chain.last.maxIndex =
                    (file->file->entry.fileSize >> (volume->layout.sectorShift + volume->layout.clusterShift)) +
                    ((file->file->entry.fileSize & (clusterSize - 1)) ? 1 : 0) - 1;
                index = file->file->chain.last.maxIndex + 1;
            } else {
                file->file->entry.startCluster = 0;
                *file->file->chain.startAddress = 0;
                file->file->chain.last.cluster = 0;
                file->file->chain.last.maxIndex = 0;
                error = FaEntryUpdate(&file->file->entry, 1);
                if (error != 0) {
                    return error;
                }
                if ((volume->cache.mode & FA_CACHE_WRITE_TABLE_THROUGH) != 0) {
                    error = FaCacheFlushOwner(volume, file);
                    if (error != 0) {
                        return error;
                    }
                }
            }
            error = FaChainFree(&file->file->chain, unused, index, FA_UNKNOWN);
            if (error != 0) {
                return error;
            }
        }
    }
    return 0;
}

s32 FaFileGetUnusedSize(PF_FILE* file, u32* size) {
    FaVolume* volume;
    u32 clusterSize;
    u32 usedSize;
    u32 allocatedSize;
    u32 last;
    u32 unused;
    u32 next;
    u32 unusedClusters;
    u32 endMark;
    s32 error;
    u32 rest;
    *size = 0;
    if ((file->file->flags & FA_FILE_USED) == 0 || (file->file->flags & FA_FILE_OPEN) == 0) {
        return FA_ERROR_NOT_OPEN;
    }
    volume = GetVolume(file);
    clusterSize = volume->layout.sectorSize << volume->layout.clusterShift;
    if (file->file->entry.startCluster != 0) {
        if (file->file->entry.fileSize % clusterSize) {
            rest = clusterSize - file->file->entry.fileSize % clusterSize;
        } else {
            rest = 0;
        }
        usedSize = file->file->entry.fileSize + rest;
        if (file->file->chain.last.maxIndex != 0) {
            allocatedSize = (file->file->chain.last.maxIndex + 1) * clusterSize;
        } else {
            if (file->file->entry.fileSize != 0) {
                error = FaChainTrace(&file->file->chain, file->file->entry.startCluster, file->file->entry.fileSize,
                                     &last, &unused);
                if (error != 0) {
                    return error;
                }
            } else {
                unused = file->file->entry.startCluster;
            }
            endMark = FaTableGetEndMark(volume);
            unusedClusters = 0;
            while (unused != endMark) {
                unusedClusters++;
                error = FaTableRead(volume, unused, &next);
                if (error != 0) {
                    return error;
                }
                unused = next;
            }
            allocatedSize = usedSize + unusedClusters * clusterSize;
        }
        *size = allocatedSize - usedSize;
    }
    return 0;
}

// Puts the clusters of a file at the end of the ones of another
s32 FaChainJoin(FaIterator* dst, FaIterator* src, FaEntry* dstEntry, FaEntry* srcEntry) {
    s32 error;
    u32 clusterSize;
    u32 dstClusters;
    u32 srcClusters;
    u32 dstUnusedClusters;
    u32 srcUnusedClusters;
    u32 excess;
    u32 dstLast;
    u32 dstUnused;
    u32 srcUnused;
    u32 endMark;
    FaVolume* volume;
    u32 last;
    u32 next;
    u32 clusters;
    u32 maxClusters;
    dstClusters = 0;
    srcClusters = 0;
    dstUnusedClusters = 0;
    srcUnusedClusters = 0;
    dstUnused = 0;
    volume = dstEntry->volume;
    error = FaChainTrace(&dst->chain, *dst->chain.startAddress, dstEntry->fileSize, &last, &next);
    if (error != 0) {
        return error;
    }
    clusterSize = volume->layout.sectorSize << volume->layout.clusterShift;
    dstLast = last;
    if (dstEntry->fileSize != 0) {
        dstClusters = dstEntry->fileSize / clusterSize;
        if (dstEntry->fileSize % clusterSize) {
            dstClusters++;
        }
    }
    endMark = FaTableGetEndMark(volume);
    if (next != endMark) {
        if (dstEntry->fileSize != 0 && next != 0) {
            dstUnused = next;
        } else {
            dstUnused = *dst->chain.startAddress;
        }
        error = FaChainTrace(&dst->chain, dstUnused, FA_UNKNOWN, &last, &next);
        if (error != 0) {
            return error;
        }
        if (*dst->chain.startAddress != 0) {
            dstUnusedClusters = dst->chain.last.maxIndex + 1 - dstClusters;
        }
    }

    error = FaChainTrace(&src->chain, *src->chain.startAddress, srcEntry->fileSize, &last, &next);
    if (error != 0) {
        return error;
    }
    if (srcEntry->fileSize != 0) {
        srcClusters = srcEntry->fileSize / clusterSize;
        if (srcEntry->fileSize % clusterSize) {
            srcClusters++;
        }
    }
    if (next != endMark) {
        if (srcEntry->fileSize != 0 && next != 0) {
            srcUnused = next;
        } else {
            srcUnused = *src->chain.startAddress;
        }
        error = FaChainTrace(&src->chain, srcUnused, FA_UNKNOWN, &last, &next);
        if (error != 0) {
            return error;
        }
        if (*src->chain.startAddress != 0) {
            srcUnusedClusters = src->chain.last.maxIndex + 1 - srcClusters;
        }

        // A file has less than 4 GB
        maxClusters = 0xFFFFFFFF / clusterSize + 1;
        clusters = srcUnusedClusters + dstClusters + srcClusters;
        if (maxClusters < clusters) {
            excess = clusters - maxClusters;
            error = FaChainTrace(&src->chain, srcUnused,
                                 clusterSize * (src->chain.last.maxIndex + 1 - excess - srcClusters), &last, &next);
            if (error != 0) {
                return error;
            }
            error = FaTableWrite(volume, last, endMark);
            if (error != 0) {
                return error;
            }
            error = FaChainFree(&src->chain, next, FA_UNKNOWN, excess * clusterSize);
            if (error != 0) {
                return error;
            }
            if (srcEntry->fileSize == 0 && srcUnusedClusters == excess) {
                *src->chain.startAddress = 0;
                srcEntry->startCluster = 0;
            }
        }
    }

    if (dstUnusedClusters != 0) {
        error = FaChainFree(&dst->chain, dstUnused, FA_UNKNOWN, dstUnusedClusters * clusterSize);
        if (error != 0) {
            return error;
        }
        if (dstEntry->fileSize == 0) {
            *dst->chain.startAddress = 0;
            dstEntry->startCluster = 0;
        }
    }
    if (*dst->chain.startAddress != 0 && *src->chain.startAddress != 0) {
        error = FaTableWrite(volume, dstLast, *src->chain.startAddress);
        if (error != 0) {
            return error;
        }
    } else if (*dst->chain.startAddress == 0 && *src->chain.startAddress != 0) {
        dstEntry->startCluster = srcEntry->startCluster;
    }
    dstEntry->fileSize = srcEntry->fileSize + dstClusters * clusterSize;
    return 0;
}

// Gives to a new file what is after `size`. If it is not at the start of a cluster that one goes to both files.
s32 FaChainDivide(FaIterator* iterator, FaIterator* newIterator, FaEntry* entry, FaEntry* newEntry, u32 size) {
    u32 fromSector;
    u32 toSector;
    u32 clusterSize;
    u32 i;
    u32 previousLast;
    u32 newSize;
    u32 newStart;
    u32 rest;
    FaVolume* volume;
    u32 cutCluster;
    u32 endMark;
    s32 error;
    u32 last;
    u32 doneSize;
    u32 start;
    u32 newLast;
    u32 next;
    PF_CACHE_PAGE* page;
    u32 isCached;
    start = 0;
    volume = entry->volume;
    newStart = 0;
    previousLast = 0;
    rest = 0;
    if (size == 0) {
        next = entry->startCluster;
    } else {
        error = FaChainTrace(&iterator->chain, *iterator->chain.startAddress, size, &last, &next);
        if (error != 0) {
            return error;
        }
        cutCluster = next;
        endMark = FaTableGetEndMark(volume);
        error = FaTableWrite(volume, last, endMark);
        if (error != 0) {
            return error;
        }
        if (size == entry->fileSize) {
            if (next == endMark) {
                next = 0;
            }
        } else {
            clusterSize = volume->layout.sectorSize << volume->layout.clusterShift;
            rest = size % clusterSize;
            if (rest != 0) {
                for (newSize = 0; newSize < clusterSize; newSize += doneSize) {
                    error = FaChainCreateContinuous(&newIterator->chain, clusterSize, &start, &newLast, &doneSize);
                    if (error != 0) {
                        FaTableWrite(volume, last, cutCluster);
                        return error;
                    }
                    if (doneSize == 0) {
                        break;
                    }
                    if (newSize == 0) {
                        newStart = start;
                    } else {
                        error = FaTableWrite(volume, previousLast, start);
                        if (error != 0) {
                            FaChainFree(&newIterator->chain, newStart, FA_UNKNOWN, newSize);
                            FaTableWrite(volume, last, cutCluster);
                            return error;
                        }
                    }
                    previousLast = newLast;
                }
                if (clusterSize != newSize) {
                    if (newSize != 0) {
                        error = FaChainFree(&newIterator->chain, newStart, FA_UNKNOWN, newSize);
                        if (error != 0) {
                            FaTableWrite(volume, last, cutCluster);
                            return error;
                        }
                    }
                    FaChainFree(&newIterator->chain, newStart, FA_UNKNOWN, newSize); 
                    FaTableWrite(volume, last, cutCluster);
                    return FA_ERROR_FULL;
                }
                error = FaTableWrite(volume, previousLast, next);
                if (error != 0) {
                    FaChainFree(&newIterator->chain, newStart, FA_UNKNOWN, newSize);
                    FaTableWrite(volume, last, cutCluster);
                    return error;
                }
                next = newStart;

                fromSector = volume->layout.firstDataSector + ((last - 2) << volume->layout.clusterShift);
                toSector = volume->layout.firstDataSector + ((start - 2) << volume->layout.clusterShift);
                error = FaCacheGetDataPage(volume, FA_UNKNOWN, &page, &isCached);
                if (error != 0) {
                    FaChainFree(&newIterator->chain, newStart, FA_UNKNOWN, newSize);
                    FaTableWrite(volume, last, cutCluster);
                    return error;
                }
                for (i = 0; i < volume->layout.clusterSectors; fromSector++, toSector++, i++) {
                    error = FaSectorReadData(volume, page->data, fromSector, 0, volume->layout.sectorSize, &doneSize,
                                             FALSE);
                    if (error != 0) {
                        FaChainFree(&newIterator->chain, newStart, FA_UNKNOWN, newSize);
                        FaTableWrite(volume, last, cutCluster);
                        return error;
                    }
                    if (doneSize != volume->layout.sectorSize) {
                        FaChainFree(&newIterator->chain, newStart, FA_UNKNOWN, newSize); 
                        FaTableWrite(volume, last, cutCluster);
                        return FA_ERROR_IO;
                    }
                    error =
                        FaSectorWriteData(volume, page->data, toSector, 0, volume->layout.sectorSize, &doneSize, FALSE);
                    if (error != 0) {
                        FaChainFree(&newIterator->chain, newStart, FA_UNKNOWN, newSize);
                        FaTableWrite(volume, last, cutCluster);
                        return error;
                    }
                    if (doneSize != volume->layout.sectorSize) {
                        FaChainFree(&newIterator->chain, newStart, FA_UNKNOWN, newSize); 
                        FaTableWrite(volume, last, cutCluster);
                        return FA_ERROR_IO;
                    }
                }
                FaCacheFreeDataPage(volume, page);
            }
        }
    }
    newEntry->startCluster = next;
    newEntry->fileSize = rest + (entry->fileSize - size);
    return 0;
}

s32 FaChainInsert(FaIterator* iterator, FaEntry* entry, u32 index, u32 count, u32* inserted) {
    u32 size;
    u32 clusterSize;
    u32 newSize;
    u32 newStart;
    u32 previousLast;
    FaVolume* volume;
    u32 clusters;
    u32 maxClusters;
    u32 rest;
    u32 padding;
    s32 error;
    u32 last;
    u32 next;
    u32 doneSize;
    u32 start;
    u32 newLast;
    volume = entry->volume;
    clusterSize = volume->layout.sectorSize << volume->layout.clusterShift;
    newStart = 0;
    previousLast = 0;
    error = FaChainTrace(&iterator->chain, *iterator->chain.startAddress, index * clusterSize, &last, &next);
    if (error != 0) {
        return error;
    }
    clusters = entry->fileSize / clusterSize;
    if (entry->fileSize % clusterSize) {
        clusters++;
    }
    clusters += count;
    maxClusters = 0xFFFFFFFF / clusterSize + 1;
    if (maxClusters < clusters) {
        count = clusters - maxClusters;
    }

    size = count * clusterSize;
    for (newSize = 0; newSize < size; newSize += doneSize) {
        error = FaChainCreateContinuous(&iterator->chain, size, &start, &newLast, &doneSize);
        if (error != 0) {
            return error;
        }
        if (doneSize == 0) {
            if (newSize != 0) {
                break;
            }
            return FA_ERROR_FULL;
        }
        if (newSize == 0) {
            newStart = start;
        } else {
            error = FaTableWrite(volume, previousLast, start);
            if (error != 0) {
                return error;
            }
        }
        previousLast = newLast;
    }
    if (next == 0) {
        next = entry->startCluster != 0 ? entry->startCluster : FaTableGetEndMark(volume);
    }
    error = FaTableWrite(volume, previousLast, next);
    if (error != 0) {
        return error;
    }
    if (index != 0) {
        error = FaTableWrite(volume, last, newStart);
        if (error != 0) {
            return error;
        }
    } else {
        entry->startCluster = newStart;
    }

    clusters = entry->fileSize / clusterSize;
    rest = entry->fileSize % clusterSize;
    if (rest) {
        clusters++;
    }
    padding = 0;
    if (index == clusters && rest != 0) {
        padding = clusterSize - rest;
    }
    entry->fileSize = entry->fileSize + (newSize + padding);
    *inserted = newSize / clusterSize;
    return 0;
}

s32 FaChainDelete(FaIterator* iterator, FaEntry* entry, u32 index, u32 count, u32* deleted) {
    u32 clusterSize;
    u32 offset;
    FaVolume* volume;
    u32 size;
    u32 maxSize;
    s32 error;
    u32 previous;
    u32 next;
    u32 start;
    u32 last;
    volume = entry->volume;
    clusterSize = volume->layout.sectorSize << volume->layout.clusterShift;
    offset = index * clusterSize;
    error = FaChainTrace(&iterator->chain, *iterator->chain.startAddress, offset, &previous, &start);
    if (error != 0) {
        return error;
    }
    if (index == 0) {
        start = entry->startCluster;
    }
    size = count * clusterSize;
    maxSize = entry->fileSize - offset;
    if (size > maxSize) {
        size = maxSize;
    }
    error = FaChainTrace(&iterator->chain, start, size, &last, &next);
    if (error != 0) {
        return error;
    }
    if (index == 0) {
        if (next == FaTableGetEndMark(volume)) {
            next = 0;
        }
        entry->startCluster = next;
    }
    entry->fileSize -= size;
    FaGetEntryTime(&entry->writeDate, &entry->writeTime);
    entry->accessDate = entry->writeDate;
    error = FaEntryUpdate(entry, 1);
    if (error != 0) {
        return error;
    }
    if ((volume->cache.mode & FA_CACHE_WRITE_TABLE_THROUGH) != 0) {
        error = FaCacheFlushOwner(volume, NULL);
        if (error != 0) {
            return error;
        }
    }
    error = FaChainFree(&iterator->chain, start, FA_UNKNOWN, size);
    if (error != 0) {
        return error;
    }
    if (index != 0) {
        error = FaTableWrite(volume, previous, next);
        if (error != 0) {
            return error;
        }
    }
    *deleted = size / clusterSize;
    if (size % clusterSize) {
        *deleted = size / clusterSize + 1;
    }
    return 0;
}
