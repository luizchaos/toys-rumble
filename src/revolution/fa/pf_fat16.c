#include "revolution/fa_internal.h"

s32 Fat16Read(FaVolume* volume, u32 cluster, u32* value) {
    u32 offset;
    u32 tableSector;
    u16 sectorOffset;
    u8 data[2];
    s32 error;
    u32 table;
    s32 answer;
    offset = cluster * 2;
    tableSector = (u16)(volume->layout.firstTableSector + ((cluster * 2) >> volume->layout.sectorShift));
    sectorOffset = offset & (volume->layout.sectorSize - 1);
    if (volume->layout.tableFlags & FA_TABLES_ONE_ACTIVE) {
        table = volume->layout.tableFlags & FA_TABLES_ACTIVE;
    } else {
        table = 1;
    }
    do {
        error = FaSectorReadTable(volume, data, tableSector, sectorOffset, 2);
        if (error == FA_ERROR_DRIVER && volume->callback != NULL) {
            answer = volume->callback(volume->driverError);
            if (answer == FA_RETRY) {
                continue;
            }
            if (answer == FA_RETRY_NEXT_TABLE && volume->layout.activeTables >= 2 &&
                table < volume->layout.activeTables) {
                table++;
                tableSector += volume->layout.tableSectors;
                continue;
            }
        }
        if (error != 0) {
            *value = FA_UNKNOWN;
            return error;
        }
    } while (error != 0);
    *value = FA_SWAP16(*(u16*)data);
    return 0;
}

s32 Fat16Write(FaVolume* volume, u32 cluster, u32 value) {
    s32 error;
    u32 offset;
    u16 tableSector;
    u16 sectorOffset;
    u8 data[2];
    u32 i;
    s32 firstError;
    offset = cluster * 2;
    tableSector = volume->layout.firstTableSector + ((cluster * 2) >> volume->layout.sectorShift);
    sectorOffset = offset & (volume->layout.sectorSize - 1);
    *(u16*)data = FA_SWAP16((u16)value);
    firstError = 0;
    for (i = 0; i < volume->layout.activeTables; i++) {
        error = FaSectorWriteTable(volume, data, tableSector, sectorOffset, 2);
        if (error != 0 && firstError == 0) {
            firstError = error;
        }
        tableSector += volume->layout.tableSectors;
    }
    return firstError;
}

s32 Fat16WriteInPage(FaVolume* volume, u32 cluster, u32 value, PF_CACHE_PAGE* page) {
    s32 error = 0;
    u32 offset;
    u16 tableSector;
    u16 sectorOffset;
    u32 i;
    s32 firstError = 0;
    offset = cluster * 2;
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
        page->sector = tableSector;
        error = FaSectorReadTable(volume, page->data, tableSector, 0, volume->layout.sectorSize);
    }
    page->data[sectorOffset] = value;
    page->data[sectorOffset + 1] = value >> 8;
    if (error != 0) {
        firstError = error;
    }
    return firstError;
}

s32 Fat16ReadInPage(FaVolume* volume, u32 cluster, u32* value, PF_CACHE_PAGE* page) {
    u32 offset;
    u32 tableSector;
    u32 table;
    u16 i;
    s32 error;
    s32 answer;
    offset = cluster * 2;
    tableSector = (u16)(volume->layout.firstTableSector + (offset >> volume->layout.sectorShift));
    if (volume->layout.tableFlags & FA_TABLES_ONE_ACTIVE) {
        table = volume->layout.tableFlags & FA_TABLES_ACTIVE;
    } else {
        table = 1;
    }
    if (page->sector != tableSector) {
        if (page->options == FA_PAGE_WRITE_ALL) {
            for (i = 0; i < volume->layout.activeTables; i++) {
                FaSectorWriteTable(volume, page->data, page->sector + i * volume->layout.tableSectors, 0,
                                   volume->layout.sectorSize);
            }
        }
        do {
            error = FaSectorReadTable(volume, page->data, tableSector, 0, volume->layout.sectorSize);
            if (error == FA_ERROR_DRIVER && volume->callback != NULL) {
                answer = volume->callback(volume->driverError);
                if (answer == FA_RETRY) {
                    continue;
                }
                if (answer == FA_RETRY_NEXT_TABLE && volume->layout.activeTables >= 2 &&
                    table < volume->layout.activeTables) {
                    table++;
                    tableSector += volume->layout.tableSectors;
                    continue;
                }
            }
            if (error != 0) {
                return error;
            }
            page->sector = tableSector;
        } while (error != 0);
    }
    offset &= volume->layout.sectorSize - 1;
    *value = FA_SWAP16(*(u16*)(page->data + offset));
    return 0;
}
