#include "revolution/fa_internal.h"

// Each value has 12 bits: two of them are in 3 bytes, and a value can be in two sectors

s32 Fat12Read(FaVolume* volume, u16 cluster, u32* value) {
    u16 offset;
    u16 tableSector;
    u16 sectorOffset;
    u16 word;
    u8 data[sizeof(u16)];
    s32 error;
    u32 table;
    s32 answer;
    offset = cluster + (cluster >> 1);
    tableSector = volume->layout.firstTableSector + (offset >> volume->layout.sectorShift);
    sectorOffset = offset & (volume->layout.sectorSize - 1);
    if (volume->layout.tableFlags & FA_TABLES_ONE_ACTIVE) {
        table = volume->layout.tableFlags & FA_TABLES_ACTIVE;
    } else {
        table = 1;
    }
    do {
        if (sectorOffset < (volume->layout.sectorSize - 1)) {
            error = FaSectorReadTable(volume, &data[0], (u32)tableSector, sectorOffset, 2);
        } else {
            error = FaSectorReadTable(volume, &data[0], (u32)tableSector, sectorOffset, 1);
            if (error == 0) {
                error = FaSectorReadTable(volume, &data[1], tableSector + 1, 0, 1);
            }
        }
        if (error == FA_ERROR_DRIVER && volume->callback != NULL) {
            answer = volume->callback(volume->driverError);
            if (answer == FA_RETRY) {
                continue;
            }
            if (answer == FA_RETRY_NEXT_TABLE && volume->layout.activeTables >= 2 &&
                table < volume->layout.activeTables) {
                table++;
                tableSector += (u16)volume->layout.tableSectors;
                continue;
            }
        }
        if (error != 0) {
            *value = FA_UNKNOWN;
            return error;
        }
    } while (error != 0);
    word = FA_SWAP16(*(u16*)data);
    if ((cluster & 1) != 0) {
        *value = word >> 4;
    } else {
        *value = word & 0xFFF;
    }
    return 0;
}

s32 Fat12Write(FaVolume* volume, u16 cluster, u16 value) {
    s32 error;
    u16 offset;
    u16 tableSector;
    u16 sectorOffset;
    u16 secondSector;
    u16 secondOffset;
    u16 word;
    u8 data[sizeof(u16)];
    u16 i;
    s32 firstError;
    offset = cluster + (cluster >> 1);
    tableSector = volume->layout.firstTableSector + (offset >> volume->layout.sectorShift);
    sectorOffset = offset & (volume->layout.sectorSize - 1);
    if ((cluster & 1) != 0) {
        error = FaSectorReadTable(volume, &data[0], tableSector, sectorOffset, 1);
        if (error != 0) {
            return error;
        }
        word = (u16)((value << 4) + (data[0] & 0xF));
    } else {
        secondSector = volume->layout.firstTableSector + ((offset + 1) >> volume->layout.sectorShift);
        secondOffset = (offset + 1) & (volume->layout.sectorSize - 1);
        error = FaSectorReadTable(volume, &data[0], secondSector, secondOffset, 1);
        if (error != 0) {
            return error;
        }
        word = (u16)data[0] << 8;
        word = (word & 0xF000) + (u16)(value & 0xFFF);
    }
    *(u16*)data = FA_SWAP16(word);

    firstError = 0;
    for (i = 0; i < volume->layout.activeTables; i++) {
        if (sectorOffset < volume->layout.sectorSize - 1) {
            error = FaSectorWriteTable(volume, &data[0], tableSector, sectorOffset, 2);
            if (error != 0 && firstError == 0) {
                firstError = error;
            }
        } else {
            error = FaSectorWriteTable(volume, &data[0], tableSector, sectorOffset, 1);
            if (error != 0 && firstError == 0) {
                firstError = error;
            }
            error = FaSectorWriteTable(volume, &data[1], tableSector + 1, 0, 1);
            if (error != 0 && firstError == 0) {
                firstError = error;
            }
        }
        tableSector += volume->layout.tableSectors;
    }
    return firstError;
}

s32 Fat12WriteInPage(FaVolume* volume, u16 cluster, u16 value, PF_CACHE_PAGE* page) {
    s32 error = 0;
    u16 offset;
    u16 tableSector;
    u16 sectorOffset;
    u16 i;
    s32 firstError = 0;
    offset = cluster + (cluster >> 1);
    tableSector = volume->layout.firstTableSector + (offset >> volume->layout.sectorShift);
    sectorOffset = offset & (volume->layout.sectorSize - 1);
    if (page->sector != tableSector) {
        for (i = 0; i < volume->layout.activeTables; i++) {
            error = FaSectorWriteTable(volume, page->data, page->sector + i * volume->layout.tableSectors, 0,
                                       volume->layout.sectorSize);
            if (error != 0 && firstError == 0) {
                firstError = error;
            }
        }
        error = FaSectorReadTable(volume, page->data, tableSector, 0, volume->layout.sectorSize);
        if (error != 0) {
            return error;
        }
        page->sector = tableSector;
    }

    if (cluster & 1) {
        page->data[sectorOffset] = (page->data[sectorOffset] & 0xF) | ((value << 4) & 0xF0);
        if (sectorOffset == volume->layout.sectorSize - 1u) {
            for (i = 0; i < volume->layout.activeTables; i++) {
                error = FaSectorWriteTable(volume, page->data, page->sector + i * volume->layout.tableSectors, 0,
                                           volume->layout.sectorSize);
                if (error != 0 && firstError == 0) {
                    firstError = error;
                }
            }
            error = FaSectorReadTable(volume, page->data, tableSector + 1, 0, volume->layout.sectorSize);
            if (error != 0) {
                return error;
            }
            page->sector = tableSector + 1;
            page->data[0] = value >> 4;
        } else {
            page->data[sectorOffset + 1] = value >> 4;
        }
    } else {
        page->data[sectorOffset] = value;
        if (sectorOffset == volume->layout.sectorSize - 1u) {
            for (i = 0; i < volume->layout.activeTables; i++) {
                error = FaSectorWriteTable(volume, page->data, page->sector + i * volume->layout.tableSectors, 0,
                                           volume->layout.sectorSize);
                if (error != 0 && firstError == 0) {
                    firstError = error;
                }
            }
            error = FaSectorReadTable(volume, page->data, tableSector + 1, 0, volume->layout.sectorSize);
            if (error != 0) {
                return error;
            }
            page->sector = tableSector + 1;
            page->data[0] = (page->data[0] & 0xF0) | (value >> 8);
        } else {
            page->data[sectorOffset + 1] = (page->data[sectorOffset + 1] & 0xF0) | (value >> 8);
        }
    }
    if (error != 0) {
        firstError = error;
    }
    return firstError;
}

s32 Fat12ReadInPage(FaVolume* volume, u16 cluster, u32* value, PF_CACHE_PAGE* page) {
    u32 offset;
    u32 tableSector;
    u32 table;
    u16 i;
    s32 error;
    s32 answer;
    offset = (u16)(cluster + (cluster >> 1));
    tableSector = (u16)(volume->layout.firstTableSector + (offset >> volume->layout.sectorShift));
    if (volume->layout.tableFlags & FA_TABLES_ONE_ACTIVE) {
        table = volume->layout.tableFlags & FA_TABLES_ACTIVE;
    } else {
        table = 1;
    }
    error = 0;
    while (TRUE) {
        if (error == FA_ERROR_DRIVER && volume->callback != NULL) {
            answer = volume->callback(volume->driverError);
            if (answer == FA_RETRY) {
                error = 0;
                continue;
            }
            if (answer == FA_RETRY_NEXT_TABLE && volume->layout.activeTables >= 2 &&
                table < volume->layout.activeTables) {
                table++;
                tableSector += volume->layout.tableSectors;
                error = 0;
                continue;
            }
        } else {
            if (page->sector != tableSector) {
                if (page->options == FA_PAGE_WRITE_ALL) {
                    for (i = 0; i < volume->layout.activeTables; i++) {
                        FaSectorWriteTable(volume, page->data, page->sector + i * volume->layout.tableSectors, 0,
                                           volume->layout.sectorSize);
                    }
                }
                error = FaSectorReadTable(volume, page->data, tableSector, 0, volume->layout.sectorSize);
                if (error != 0) {
                    continue;
                }
                page->sector = tableSector;
            }
            offset &= volume->layout.sectorSize - 1;
            if (offset == volume->layout.sectorSize - 1) {
                *value = page->data[offset];
                if (page->options == FA_PAGE_WRITE_ALL) {
                    for (i = 0; i < volume->layout.activeTables; i++) {
                        FaSectorWriteTable(volume, page->data, page->sector + i * volume->layout.tableSectors, 0,
                                           volume->layout.sectorSize);
                    }
                }
                error = FaSectorReadTable(volume, page->data, tableSector + 1, 0, volume->layout.sectorSize);
                if (error != 0) {
                    continue;
                }
                page->sector = tableSector + 1;
                *value += page->data[0] << 8;
            } else {
                *value = (page->data[offset + 1] << 8) + page->data[offset];
            }
        }
        break;
    }
    if (error != 0) {
        *value = FA_UNKNOWN;
        return error;
    }
    if (cluster & 1) {
        *value >>= 4;
    } else {
        *value &= 0xFFF;
    }
    return 0;
}
