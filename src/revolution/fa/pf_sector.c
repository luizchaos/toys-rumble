#include "revolution/fa_internal.h"

s32 FaSectorReadTable(FaVolume* volume, u8* data, u32 sector, u16 offset, u16 size) {
    s32 error;
    PF_CACHE_PAGE* page;
    if ((volume->flags & FA_VOLUME_ATTACHED) == 0 || !FaVolumeIsInserted(volume)) {
        return FA_ERROR_NO_ACCESS;
    }
    if (sector >= volume->layout.sectors || offset >= volume->layout.sectorSize ||
        offset + size > volume->layout.sectorSize) {
        return FA_ERROR_PARAM;
    }
    error = FaCacheReadTable(volume, sector, &page);
    if (error != 0) {
        return error;
    }
    FaCopy(data, &page->data[offset], size);
    return 0;
}

// Part of a sector, whole sectors, or whole sectors and the start of another one
s32 FaSectorReadData(FaVolume* volume, u8* data, u32 sector, u32 offset, u32 size, u32* doneSize, u32 hasOwner) {
    s32 error;
    u32 cachedCount;
    u32 count;
    u32 directCount;
    PF_CACHE_PAGE* page;
    u32 done;
    u32 rest;
    *doneSize = 0;
    if ((volume->flags & FA_VOLUME_ATTACHED) == 0 || !FaVolumeIsInserted(volume)) {
        return FA_ERROR_NO_ACCESS;
    }
    if (sector >= volume->layout.sectors || offset >= volume->layout.sectorSize ||
        offset + size > volume->layout.sectorSize) {
        if (offset) {
            return FA_ERROR_PARAM;
        }
    }

    if (offset || size < volume->layout.sectorSize) {
        error = FaCacheReadData(volume, sector, &page, hasOwner);
        if (error != 0) {
            return error;
        }
        FaCopy(data, &page->data[offset], size);
        *doneSize = size;
    } else if (!offset && (size & (volume->layout.sectorSize - 1)) == 0) {
        error = FaCacheReadDataSectors(volume, data, sector, size >> volume->layout.sectorShift, &done);
        if (error != 0) {
            return error;
        }
        *doneSize += done << volume->layout.sectorShift;
        if (done != size >> volume->layout.sectorShift) {
            return FA_ERROR_IO;
        }
    } else if (!offset) {
        page = FaCacheFindData(volume, sector);
        if (page) {
            cachedCount = page->sector + page->size - sector;
            if (cachedCount <= size >> volume->layout.sectorShift) {
                FaCopy(data, page->data, cachedCount << volume->layout.sectorShift);
                *doneSize += cachedCount << volume->layout.sectorShift;
                size -= cachedCount << volume->layout.sectorShift;
                sector += cachedCount;
            } else if (cachedCount > size >> volume->layout.sectorShift) {
                FaCopy(data, page->data, size);
                *doneSize += size;
                size = 0;
            }
        }
        if (size) {
            count = size >> volume->layout.sectorShift;
            rest = (sector + count) % volume->cache.dataBufferSize;
            if (count > rest) {
                directCount = count - rest;
                error = FaCacheReadDataSectors(volume, &data[*doneSize], sector, count - rest, &done);
                if (error != 0) {
                    return error;
                }
                *doneSize += done << volume->layout.sectorShift;
                if (done != directCount) {
                    return FA_ERROR_IO;
                }
                sector += directCount;
                count -= directCount;
            }
            if (count) {
                error = FaCacheReadData(volume, sector, &page, hasOwner);
                if (error != 0) {
                    return error;
                }
                FaCopy(&data[*doneSize], page->data, count << volume->layout.sectorShift);
                *doneSize += count << volume->layout.sectorShift;
            }
        }
    } else {
        return FA_ERROR_PARAM;
    }
    return 0;
}

s32 FaSectorWriteTable(FaVolume* volume, const u8* data, u32 sector, u16 offset, u16 size) {
    s32 error;
    PF_CACHE_PAGE* page;
    if ((volume->flags & FA_VOLUME_ATTACHED) == 0 || !FaVolumeIsInserted(volume) ||
        (volume->flags & FA_VOLUME_PROTECTED) != 0) {
        return FA_ERROR_NO_ACCESS;
    }
    if (sector >= volume->layout.sectors || offset >= volume->layout.sectorSize ||
        offset + size > volume->layout.sectorSize) {
        return FA_ERROR_PARAM;
    }
    error = FaCacheReadTable(volume, sector, &page);
    if (error != 0) {
        return error;
    }
    FaCopy(&page->data[offset], data, size);
    error = FaCacheWriteTable(volume, page);
    if (error != 0) {
        return error;
    }
    return 0;
}

s32 FaSectorWriteData(FaVolume* volume, const u8* data, u32 sector, u32 offset, u32 size, u32* doneSize, u32 hasOwner) {
    s32 error;
    u32 count;
    u32 directCount;
    PF_CACHE_PAGE* page;
    u32 done;
    u32 rest;
    *doneSize = 0;
    if ((volume->flags & FA_VOLUME_ATTACHED) == 0 || !FaVolumeIsInserted(volume) ||
        (volume->flags & FA_VOLUME_PROTECTED) != 0) {
        return FA_ERROR_NO_ACCESS;
    }
    if (sector >= volume->layout.sectors || offset >= volume->layout.sectorSize ||
        offset + size > volume->layout.sectorSize) {
        if (offset) {
            return FA_ERROR_PARAM;
        }
    }

    if (offset || size < volume->layout.sectorSize) {
        error = FaCacheReadDataToWrite(volume, sector, &page, hasOwner);
        if (error != 0) {
            return error;
        }
        FaCopy(&page->data[offset], data, size);
        error = FaCacheWriteData(volume, page, hasOwner);
        if (error != 0) {
            return error;
        }
        *doneSize = size;
    } else if (!offset && (size & (volume->layout.sectorSize - 1)) == 0) {
        error = FaCacheWriteDataSectors(volume, data, sector, size >> volume->layout.sectorShift, &done);
        if (error != 0) {
            return error;
        }
        *doneSize = done << volume->layout.sectorShift;
        if (done != size >> volume->layout.sectorShift) {
            return FA_ERROR_IO;
        }
    } else if (!offset) {
        count = size >> volume->layout.sectorShift;
        rest = (sector + count) % volume->cache.dataBufferSize;
        if (count > rest) {
            directCount = count - rest;
            error = FaCacheWriteDataSectors(volume, data, sector, count - rest, &done);
            if (error != 0) {
                return error;
            }
            *doneSize = done << volume->layout.sectorShift;
            if (done != directCount) {
                return FA_ERROR_IO;
            }
            sector += directCount;
            count -= directCount;
        }
        if (count) {
            error = FaCacheReadDataToWrite(volume, sector, &page, hasOwner);
            if (error != 0) {
                return error;
            }
            FaCopy(page->data, &data[*doneSize], count << volume->layout.sectorShift);
            error = FaCacheWriteData(volume, page, hasOwner);
            if (error != 0) {
                return error;
            }
            *doneSize += count << volume->layout.sectorShift;
        }
    } else {
        return FA_ERROR_PARAM;
    }
    return 0;
}
