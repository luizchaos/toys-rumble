#include "revolution/fa_internal.h"

// The pages of a list go from the last used one to the first one, and the free ones are at the end

s32 FaCacheInitList(FaVolume* volume, PF_CACHE_PAGE** first, PF_CACHE_PAGE* pages, u8 (*buffers)[FA_SECTOR_SIZE],
                    u16 count, u32 size, u32 isTable) {
    u32 i;
    u32 step;
    *first = pages;
    step = (volume->layout.sectorSize >> 9) * size;
    if (count / step == 0) {
        return FA_ERROR_NO_PAGE;
    }
    if (count / step == 1) {
        pages->previous = pages;
        pages->next = pages;
        pages->buffer = *buffers;
        pages->data = *buffers;
        pages->changedStart = NULL;
        pages->changedEnd = NULL;
        pages->size = size;
        pages->sector = FA_UNKNOWN;
        pages->options = 0;
        pages->owner = NULL;
        pages->flags &= ~(FA_PAGE_USED | FA_PAGE_CHANGED);
        if (isTable) {
            pages->flags |= FA_PAGE_TABLE;
        } else {
            pages->flags &= ~FA_PAGE_TABLE;
        }
        return 0;
    }

    pages->previous = &pages[count - count % step - step];
    pages->next = &pages[step];
    pages->buffer = *buffers;
    pages->data = *buffers;
    pages->changedStart = NULL;
    pages->changedEnd = NULL;
    pages->size = size;
    pages->sector = FA_UNKNOWN;
    pages->options = 0;
    pages->owner = NULL;
    pages->flags &= ~(FA_PAGE_USED | FA_PAGE_CHANGED);
    if (isTable) {
        pages->flags |= FA_PAGE_TABLE;
    } else {
        pages->flags &= ~FA_PAGE_TABLE;
    }
    for (i = step; i < count - count % step - step; i += step) {
        pages[i].previous = &pages[i - step];
        pages[i].next = &pages[i + step];
        pages[i].buffer = buffers[i];
        pages[i].data = buffers[i];
        pages[i].changedStart = NULL;
        pages[i].changedEnd = NULL;
        pages[i].size = size;
        pages[i].sector = FA_UNKNOWN;
        pages[i].options = 0;
        pages[i].owner = NULL;
        pages[i].flags &= ~(FA_PAGE_USED | FA_PAGE_CHANGED);
        if (isTable) {
            pages[i].flags |= FA_PAGE_TABLE;
        } else {
            pages[i].flags &= ~FA_PAGE_TABLE;
        }
    }
    pages[count - count % step - step].previous = &pages[count - count % step - step - step];
    pages[count - count % step - step].next = pages;
    pages[count - count % step - step].buffer = buffers[count - count % step - step];
    pages[count - count % step - step].data = buffers[count - count % step - step];
    pages[count - count % step - step].changedStart = NULL;
    pages[count - count % step - step].changedEnd = NULL;
    pages[count - count % step - step].size = size;
    pages[count - count % step - step].sector = FA_UNKNOWN;
    pages[count - count % step - step].options = 0;
    pages[count - count % step - step].owner = NULL;
    pages[count - count % step - step].flags &= ~(FA_PAGE_USED | FA_PAGE_CHANGED);
    if (isTable) {
        pages[count - count % step - step].flags |= FA_PAGE_TABLE;
    } else {
        pages[count - count % step - step].flags &= ~FA_PAGE_TABLE;
    }
    return 0;
}

static inline void ClearChanged(PF_CACHE_PAGE* page) {
    page->changedStart = NULL;
    page->changedEnd = NULL;
    page->flags &= ~FA_PAGE_CHANGED;
}

PF_CACHE_PAGE* FaCacheFind(FaVolume* volume, PF_CACHE_PAGE* first, u32 sector) {
    PF_CACHE_PAGE* page;
    if (sector == FA_UNKNOWN) {
        return NULL;
    }
    if (!(first->flags & FA_PAGE_USED)) {
        return NULL;
    }
    if (first->sector <= sector && first->sector + first->size - 1 >= sector) {
        first->data = &first->buffer[(sector - first->sector) << volume->layout.sectorShift];
        return first;
    }
    for (page = first->next; page != first; page = page->next) {
        if (!(page->flags & FA_PAGE_USED)) {
            return NULL;
        }
        if (page->sector <= sector && page->sector + page->size - 1 >= sector) {
            page->data = &page->buffer[(sector - page->sector) << volume->layout.sectorShift];
            return page;
        }
    }
    return NULL;
}

// Gives 1 if the page has nothing, and 0 if the caller should write first what it has
u32 FaCacheFindFree(PF_CACHE_PAGE* first, PF_CACHE_PAGE** result) {
    PF_CACHE_PAGE* page;
    for (page = first->previous; page != first; page = page->previous) {
        if (!(page->flags & FA_PAGE_USED)) {
            *result = page;
            return 1;
        }
        if (page->sector != FA_UNKNOWN) {
            *result = page;
            return 0;
        }
    }
    if (!(page->flags & FA_PAGE_USED)) {
        *result = page;
        return 1;
    }
    if (page->sector != FA_UNKNOWN) {
        *result = page;
        return 0;
    }
    *result = NULL;
    return 0;
}

s32 FaCacheFlushPage(FaVolume* volume, PF_CACHE_PAGE* page) {
    s32 error;
    u32 done;
    u8* start;
    u32 size;
    u32 sector;
    if (page != NULL && (page->flags & FA_PAGE_CHANGED) && page->sector != FA_UNKNOWN) {
        start = page->changedStart;
        if (start == NULL) {
            size = page->size;
            error = FaVolumeWrite(volume, page->buffer, page->sector, size, &done);
        } else {
            sector = page->sector + ((u32)(start - page->buffer) >> volume->layout.sectorShift);
            size = ((u32)page->changedEnd >> volume->layout.sectorShift) -
                ((u32)start >> volume->layout.sectorShift) + 1;
            error = FaVolumeWrite(volume, start, sector, size, &done);
        }
        if (error != 0) {
            return error;
        }
        if (done != size) {
            return FA_ERROR_IO;
        }
        ClearChanged(page);
    }
    return 0;
}

static inline void MoveToStart(PF_CACHE_PAGE** first, PF_CACHE_PAGE* page) {
    if (page != *first) {
        if (page == (*first)->previous) {
            *first = page;
            return;
        }
        page->previous->next = page->next;
        page->next->previous = page->previous;
        page->next = *first;
        page->previous = (*first)->previous;
        page->next->previous = page;
        page->previous->next = page;
        *first = page;
    }
}

static inline void MoveToEnd(PF_CACHE_PAGE** first, PF_CACHE_PAGE* page) {
    if (page == *first) {
        *first = page->next;
    } else if (page != (*first)->previous) {
        page->previous->next = page->next;
        page->next->previous = page->previous;
        page->next = *first;
        page->previous = (*first)->previous;
        page->next->previous = page;
        page->previous->next = page;
    }
}

s32 FaCacheGetPage(FaVolume* volume, PF_CACHE_PAGE** first, u32 sector, PF_CACHE_PAGE** page, u32* isCached) {
    s32 error;
    *page = FaCacheFind(volume, *first, sector);
    if (*page != NULL) {
        *isCached = TRUE;
    } else {
        *isCached = FALSE;
        if (!FaCacheFindFree(*first, page)) {
            if (*page == NULL) {
                *page = NULL;
                return FA_ERROR_NO_PAGE;
            }
            error = FaCacheFlushPage(volume, *page);
            if (error != 0) {
                *page = NULL;
                return error;
            }
            (*page)->changedStart = NULL;
            (*page)->changedEnd = NULL;
        }

        if (sector != FA_UNKNOWN) {
            if ((*page)->flags & FA_PAGE_TABLE) {
                (*page)->sector = sector - sector % (*page)->size;
                (*page)->data = &(*page)->buffer[(sector % (*page)->size) << volume->layout.sectorShift];
            } else {
                if (volume->layout.type == FAT32 &&
                    (sector < volume->layout.firstDataSector || sector >= volume->layout.sectors) &&
                    sector == volume->layout.infoSector) {
                    (*page)->size = 1;
                }
                (*page)->sector = sector - sector % (*page)->size;
                (*page)->data = &(*page)->buffer[(sector % (*page)->size) << volume->layout.sectorShift];
            }
        } else {
            (*page)->sector = sector;
            (*page)->data = (*page)->buffer;
        }
        (*page)->flags |= FA_PAGE_USED;
    }
    MoveToStart(first, *page);
    return 0;
}

static inline void FreePage(PF_CACHE_PAGE** first, PF_CACHE_PAGE* page) {
    page->flags &= ~FA_PAGE_CHANGED;
    page->flags &= ~FA_PAGE_USED;
    page->changedStart = NULL;
    page->changedEnd = NULL;
    page->sector = FA_UNKNOWN;
    page->owner = NULL;
    MoveToEnd(first, page);
}

s32 FaCacheRead(FaVolume* volume, PF_CACHE_PAGE** first, u32 sector, PF_CACHE_PAGE** page, u32 hasOwner) {
    s32 error;
    s32 readError;
    u32 done;
    u32 isCached;
    error = FaCacheGetPage(volume, first, sector, page, &isCached);
    if (error != 0) {
        return error;
    }
    if (!isCached) {
        readError = FaVolumeRead(volume, (*page)->buffer, (*page)->sector, (*page)->size, &done);
        if (readError != 0) {
            FreePage(first, *page);
            return readError;
        }
        if (done != (*page)->size && volume->layout.sectors != (*page)->sector + done) {
            FreePage(first, *page);
            return FA_ERROR_IO;
        }
        (*page)->flags &= ~FA_PAGE_CHANGED;
        (*page)->changedStart = NULL;
        (*page)->changedEnd = NULL;
        if (hasOwner) {
            (*page)->owner = volume->cache.owner;
        } else {
            (*page)->owner = NULL;
        }
    }
    return 0;
}

s32 FaCacheReadToWrite(FaVolume* volume, PF_CACHE_PAGE** first, u32 sector, PF_CACHE_PAGE** page, u32 hasOwner) {
    s32 error;
    s32 readError;
    u32 done;
    u32 isCached;
    error = FaCacheGetPage(volume, first, sector, page, &isCached);
    if (error != 0) {
        return error;
    }
    if (!isCached) {
        readError = FaVolumeRead(volume, (*page)->buffer, (*page)->sector, (*page)->size, &done);
        if (readError != 0) {
            FreePage(first, *page);
            return readError;
        }
        if (done != (*page)->size && volume->layout.sectors != (*page)->sector + done) {
            FreePage(first, *page);
            return FA_ERROR_IO;
        }
        (*page)->flags &= ~FA_PAGE_CHANGED;
        (*page)->changedStart = NULL;
        (*page)->changedEnd = NULL;
        if (hasOwner) {
            (*page)->owner = volume->cache.owner;
        } else {
            (*page)->owner = NULL;
        }
    } else if (hasOwner && ((*page)->flags & FA_PAGE_CHANGED) && (volume->cache.mode & FA_CACHE_OWNERS) &&
               (*page)->owner != volume->cache.owner) {
        error = FaCacheFlushPage(volume, *page);
        if (error != 0) {
            *page = NULL;
            return error;
        }
    }
    return 0;
}

static inline PF_CACHE_PAGE* FindNextUsed(PF_CACHE_PAGE** first, PF_CACHE_PAGE* page) {
    PF_CACHE_PAGE* next;
    if (page == NULL) {
        next = *first;
    } else {
        next = page->next;
        if (next == *first) {
            return NULL;
        }
    }
    while (next->flags & FA_PAGE_USED) {
        if (next->sector != FA_UNKNOWN) {
            next->data = next->buffer;
            return next;
        }
        next = next->next;
    }
    return NULL;
}

// Reads from the disk, and then copies over it what the cache has: all of it, a whole page, or an end of a page
s32 FaCacheReadSectors(FaVolume* volume, PF_CACHE_PAGE** first, u8* data, u32 sector, u32 count, u32* done) {
    PF_CACHE_PAGE* page;
    u32 left;
    u32 readCount;
    s32 error;
    *done = 0;
    error = FaVolumeRead(volume, data, sector, count, done);
    if (error != 0) {
        return error;
    }
    page = NULL;
    left = *done;
    readCount = *done;
    do {
        page = FindNextUsed(first, page);
        if (page != NULL && page->sector != FA_UNKNOWN) {
            if (page->sector <= sector && page->sector + page->size >= sector + readCount) {
                FaCopy(data, &page->buffer[(sector - page->sector) << volume->layout.sectorShift],
                       readCount << volume->layout.sectorShift);
                left -= readCount;
            } else if (page->sector >= sector && page->sector + page->size <= sector + readCount) {
                FaCopy(&data[(page->sector - sector) << volume->layout.sectorShift], page->buffer,
                       page->size << volume->layout.sectorShift);
                left -= page->size;
            } else if (page->sector > sector && page->sector < sector + readCount &&
                       page->sector + page->size >= sector + readCount) {
                FaCopy(&data[(page->sector - sector) << volume->layout.sectorShift], page->buffer,
                       (page->size - (page->sector + page->size - (sector + readCount))) << volume->layout.sectorShift);
                left -= page->size - (page->sector + page->size - (sector + readCount));
            } else if (page->sector < sector && page->sector + page->size > sector &&
                       page->sector + page->size <= sector + readCount) {
                FaCopy(data, &page->buffer[(sector - page->sector) << volume->layout.sectorShift],
                       (page->size - (sector - page->sector)) << volume->layout.sectorShift);
                left -= page->size - (sector - page->sector);
            }
        }
    } while (page != NULL && left != 0);
    if (*done != count && volume->layout.sectors != sector + *done) {
        return FA_ERROR_IO;
    }
    return 0;
}

s32 FaCacheWrite(FaVolume* volume, PF_CACHE_PAGE** first, PF_CACHE_PAGE* page, u32 hasOwner) {
    s32 error;
    MoveToStart(first, page);
    page->flags |= FA_PAGE_CHANGED;
    if (page->changedStart == NULL) {
        page->changedStart = page->data;
        page->changedEnd = page->data;
    } else if (page->data < page->changedStart) {
        page->changedStart = page->data;
    } else if (page->data > page->changedEnd) {
        page->changedEnd = page->data;
    }
    if (hasOwner) {
        page->owner = volume->cache.owner;
    } else {
        page->owner = NULL;
    }
    if ((volume->cache.mode & FA_CACHE_WRITE_THROUGH) ||
        ((volume->cache.mode & FA_CACHE_WRITE_TABLE_THROUGH) && (page->flags & FA_PAGE_TABLE))) {
        error = FaCacheFlushPage(volume, page);
        if (error != 0) {
            return error;
        }
    }
    return 0;
}

s32 FaCacheWriteSector(FaVolume* volume, PF_CACHE_PAGE** first, const u8* data, u32 sector) {
    s32 error;
    u32 done;
    PF_CACHE_PAGE* page;
    page = FaCacheFind(volume, *first, sector);
    if (page != NULL) {
        FaCopy(page->data, data, volume->layout.sectorSize);
        page->flags |= FA_PAGE_CHANGED;
        if (page->changedStart == NULL) {
            page->changedStart = page->data;
            page->changedEnd = page->data;
        } else if (page->data < page->changedStart) {
            page->changedStart = page->data;
        } else if (page->data > page->changedEnd) {
            page->changedEnd = page->data;
        }
        error = FaCacheFlushPage(volume, page);
        if (error != 0) {
            return error;
        }
    } else {
        error = FaVolumeWrite(volume, data, sector, 1, &done);
        if (error != 0) {
            return error;
        }
        if (done != 1) {
            return FA_ERROR_IO;
        }
    }
    return 0;
}

// What the pages have goes to them, and if there is more than that all of it goes to the disk too
s32 FaCacheWriteSectors(FaVolume* volume, PF_CACHE_PAGE** first, const u8* data, u32 sector, u32 count, u32* done) {
    PF_CACHE_PAGE* page;
    u8* start;
    u8* end;
    u32 left;
    s32 error;
    page = NULL;
    *done = 0;
    left = count;
    do {
        page = FindNextUsed(first, page);
        if (page != NULL && page->sector != FA_UNKNOWN) {
            if (page->sector <= sector && page->sector + page->size >= sector + count) {
                FaCopy(&page->buffer[(sector - page->sector) << volume->layout.sectorShift], data,
                       count << volume->layout.sectorShift);
                *done += left;
                left = 0;
                page->flags |= FA_PAGE_CHANGED;
                start = &page->buffer[(sector - page->sector) << volume->layout.sectorShift];
                end = &start[(count - 1) << volume->layout.sectorShift];
                if (page->changedStart == NULL) {
                    page->changedStart = start;
                    page->changedEnd = end;
                } else if (start < page->changedStart) {
                    page->changedStart = start;
                } else if (page->changedEnd < end) {
                    page->changedEnd = end;
                }
            } else if (page->sector >= sector && page->sector + page->size <= sector + count) {
                FaCopy(page->buffer, &data[(page->sector - sector) << volume->layout.sectorShift],
                       page->size << volume->layout.sectorShift);
                left -= page->size;
                *done += page->size;
                page->flags |= FA_PAGE_CHANGED;
                page->changedStart = page->buffer;
                page->changedEnd = &page->buffer[(page->size - 1) << volume->layout.sectorShift];
            } else if (page->sector > sector && page->sector < sector + count &&
                       page->sector + page->size >= sector + count) {
                FaCopy(page->buffer, &data[(page->sector - sector) << volume->layout.sectorShift],
                       (sector + count - page->sector) << volume->layout.sectorShift);
                left -= page->size - (page->sector + page->size - (sector + count));
                *done += page->size - (page->sector + page->size - (sector + count));
                page->flags |= FA_PAGE_CHANGED;
                end = &page->buffer[(page->size - (page->sector + page->size - (sector + count)) - 1)
                                    << volume->layout.sectorShift];
                page->changedStart = page->buffer;
                if (page->changedEnd == NULL || page->changedEnd < end) {
                    page->changedEnd = end;
                }
            } else if (page->sector < sector && page->sector + page->size > sector &&
                       page->sector + page->size <= sector + count) {
                FaCopy(&page->buffer[(sector - page->sector) << volume->layout.sectorShift], data,
                       (page->size - (sector - page->sector)) << volume->layout.sectorShift);
                left -= page->size - (sector - page->sector);
                *done += page->size - (sector - page->sector);
                page->flags |= FA_PAGE_CHANGED;
                start = &page->buffer[(page->size - (sector - page->sector) - 1) << volume->layout.sectorShift];
                if (page->changedStart == NULL || start < page->changedStart) {
                    page->changedStart = start;
                }
                page->changedEnd = &page->buffer[(page->size - 1) << volume->layout.sectorShift];
            }
        }
    } while (page != NULL && left != 0);
    if (left != 0) {
        error = FaVolumeWrite(volume, data, sector, count, done);
        if (error != 0) {
            return error;
        }
    }
    return 0;
}

s32 FaCacheFlushList(FaVolume* volume, PF_CACHE_PAGE* first) {
    PF_CACHE_PAGE* page;
    s32 error;
    s32 firstError;
    firstError = 0;
    page = first;
    if (!(first->flags & FA_PAGE_USED)) {
        return 0;
    }
    if ((volume->cache.mode & FA_CACHE_WRITE_THROUGH) ||
        ((volume->cache.mode & FA_CACHE_WRITE_TABLE_THROUGH) && (first->flags & FA_PAGE_TABLE))) {
        return 0;
    }
    do {
        if (!(page->flags & FA_PAGE_USED)) {
            break;
        }
        error = FaCacheFlushPage(volume, page);
        if (error != 0 && firstError == 0) {
            firstError = error;
        }
        page = page->next;
    } while (page != first);
    return firstError;
}

void FaCacheSet(FaVolume* volume, PF_CACHE_PAGE* pages, u8 (*buffers)[FA_SECTOR_SIZE], u16 tablePages,
                u16 dataPages) {
    volume->cache.pages = pages;
    volume->cache.buffers = buffers;
    volume->cache.tablePages = tablePages;
    volume->cache.dataPages = dataPages;
}

void FaCacheSetTableBufferSize(FaVolume* volume, u32 size) {
    if (size != 0) {
        volume->cache.tableBufferSize = size;
    }
}

void FaCacheSetDataBufferSize(FaVolume* volume, u32 size) {
    if (size != 0) {
        volume->cache.dataBufferSize = size;
    }
}

s32 FaCacheInit(FaVolume* volume) {
    s32 error;
    volume->cache.mode &= ~FA_CACHE_WRITE_THROUGH;
    volume->cache.mode |= FA_CACHE_OWNERS;
    volume->cache.mode &= ~FA_CACHE_WRITE_TABLE_THROUGH;
    FaFill(volume->cache.buffers, 0, (volume->cache.tablePages + volume->cache.dataPages) << 9);
    error = FaCacheInitList(volume, &volume->cache.table, volume->cache.pages, volume->cache.buffers,
                            volume->cache.tablePages, volume->cache.tableBufferSize, TRUE);
    if (error != 0) {
        return error;
    }
    error = FaCacheInitList(volume, &volume->cache.data, &volume->cache.pages[volume->cache.tablePages],
                            &volume->cache.buffers[volume->cache.tablePages], volume->cache.dataPages,
                                volume->cache.dataBufferSize, FALSE);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaCacheStartWriteThrough(FaVolume* volume) {
    s32 error;
    error = FaCacheFlush(volume);
    if (error != 0) {
        return error;
    }
    volume->cache.mode |= FA_CACHE_WRITE_THROUGH;
    return 0;
}

s32 FaCacheStopWriteThrough(FaVolume* volume) {
    volume->cache.mode &= ~FA_CACHE_WRITE_THROUGH;
    return 0;
}

s32 FaCacheGetTablePage(FaVolume* volume, u32 sector, PF_CACHE_PAGE** page, u32* isCached) {
    s32 error;
    if (volume->cache.table == NULL) {
        volume->cache.pages->buffer = *volume->cache.buffers;
        volume->cache.pages->data = *volume->cache.buffers;
        *page = volume->cache.pages;
        return 0;
    }
    error = FaCacheGetPage(volume, &volume->cache.table, sector, page, isCached);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaCacheGetDataPage(FaVolume* volume, u32 sector, PF_CACHE_PAGE** page, u32* isCached) {
    s32 error;
    if (volume->cache.data == NULL) {
        volume->cache.pages->buffer = *volume->cache.buffers;
        volume->cache.pages->data = *volume->cache.buffers;
        *page = volume->cache.pages;
        return 0;
    }
    error = FaCacheGetPage(volume, &volume->cache.data, sector, page, isCached);
    if (error != 0) {
        return error;
    }
    return 0;
}

void FaCacheFreeTablePage(FaVolume* volume, PF_CACHE_PAGE* page) {
    if (volume->cache.table != NULL) {
        page->changedStart = NULL;
        page->flags &= ~(FA_PAGE_USED | FA_PAGE_CHANGED);
        page->changedEnd = NULL;
        page->sector = FA_UNKNOWN;
        page->owner = NULL;
        MoveToEnd(&volume->cache.table, page);
    }
}

void FaCacheFreeDataPage(FaVolume* volume, PF_CACHE_PAGE* page) {
    if (volume->cache.data != NULL) {
        page->changedStart = NULL;
        page->flags &= ~(FA_PAGE_USED | FA_PAGE_CHANGED);
        page->changedEnd = NULL;
        page->sector = FA_UNKNOWN;
        page->owner = NULL;
        MoveToEnd(&volume->cache.data, page);
    }
}

s32 FaCacheReadTable(FaVolume* volume, u32 sector, PF_CACHE_PAGE** page) {
    s32 error;
    error = FaCacheRead(volume, &volume->cache.table, sector, page, FALSE);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaCacheReadData(FaVolume* volume, u32 sector, PF_CACHE_PAGE** page, u32 hasOwner) {
    s32 error;
    error = FaCacheRead(volume, &volume->cache.data, sector, page, hasOwner);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaCacheReadDataToWrite(FaVolume* volume, u32 sector, PF_CACHE_PAGE** page, u32 hasOwner) {
    s32 error;
    error = FaCacheReadToWrite(volume, &volume->cache.data, sector, page, hasOwner);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaCacheReadDataSectors(FaVolume* volume, u8* data, u32 sector, u32 count, u32* done) {
    s32 error;
    if (sector >= volume->layout.sectors) {
        return FA_ERROR_RANGE;
    }
    error = FaCacheReadSectors(volume, &volume->cache.data, data, sector, count, done);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaCacheWriteTable(FaVolume* volume, PF_CACHE_PAGE* page) {
    s32 error;
    error = FaCacheWrite(volume, &volume->cache.table, page, FALSE);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaCacheWriteData(FaVolume* volume, PF_CACHE_PAGE* page, u32 hasOwner) {
    s32 error;
    error = FaCacheWrite(volume, &volume->cache.data, page, hasOwner);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaCacheWriteTableSector(FaVolume* volume, const u8* data, u32 sector) {
    s32 error;
    if (sector >= volume->layout.sectors) {
        return FA_ERROR_RANGE;
    }
    error = FaCacheWriteSector(volume, &volume->cache.table, data, sector);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaCacheWriteDataSectors(FaVolume* volume, const u8* data, u32 sector, u32 count, u32* done) {
    s32 error;
    if (sector >= volume->layout.sectors) {
        return FA_ERROR_RANGE;
    }
    error = FaCacheWriteSectors(volume, &volume->cache.data, data, sector, count, done);
    if (error != 0) {
        return error;
    }
    return 0;
}

PF_CACHE_PAGE* FaCacheFindData(FaVolume* volume, u32 sector) {
    return FaCacheFind(volume, volume->cache.data, sector);
}

s32 FaCacheFlushTable(FaVolume* volume) {
    s32 error;
    error = FaCacheFlushList(volume, volume->cache.table);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaCacheFlushData(FaVolume* volume) {
    s32 error;
    error = FaCacheFlushList(volume, volume->cache.data);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaCacheFlushOwner(FaVolume* volume, void* owner) {
    s32 error;
    PF_CACHE_PAGE* first;
    PF_CACHE_PAGE* page;
    error = 0;
    if (volume->cache.mode & (FA_CACHE_WRITE_THROUGH | FA_CACHE_OWNERS | FA_CACHE_WRITE_TABLE_THROUGH)) {
        first = volume->cache.data;
        if (first->owner == NULL || first->owner == owner) {
            error = FaCacheFlushPage(volume, first);
            if (error != 0) {
                return error;
            }
        }
        for (page = first->next; page != first; page = page->next) {
            if (page->owner == NULL || page->owner == owner) {
                error = FaCacheFlushPage(volume, page);
                if (error != 0) {
                    return error;
                }
            }
        }
    }
    return error;
}

s32 FaCacheFlush(FaVolume* volume) {
    s32 error;
    error = FaCacheFlushList(volume, volume->cache.table);
    if (error != 0) {
        return error;
    }
    error = FaCacheFlushList(volume, volume->cache.data);
    if (error != 0) {
        return error;
    }
    return 0;
}

void FaCacheFree(FaVolume* volume) {
    while (volume->cache.table->flags & FA_PAGE_USED) {
        if (volume->cache.table != NULL) {
            FreePage(&volume->cache.table, volume->cache.table);
        }
    }
    while (volume->cache.data->flags & FA_PAGE_USED) {
        if (volume->cache.data != NULL) {
            FreePage(&volume->cache.data, volume->cache.data);
        }
    }
}
