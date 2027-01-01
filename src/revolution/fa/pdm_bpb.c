#include "revolution/fa_internal.h"

// The type depends only on how many clusters there are
#define MAX_CLUSTERS_FAT12 0xFF5
#define MAX_CLUSTERS_FAT16 0xFFF5

#define ONE_ACTIVE_TABLE 0x80
#define ACTIVE_TABLE 7

void FatLayoutCalculate(FatLayout* layout) {
    u16 value;
    u32 dataSectors;
    layout->sectorShift = 0;
    value = layout->sectorSize;
    while ((value >>= 1) != 0) {
        layout->sectorShift++;
    }
    layout->clusterShift = 0;
    value = layout->clusterSectors;
    while ((value >>= 1) != 0) {
        layout->clusterShift++;
    }

    layout->rootSectors = ((layout->sectorSize + layout->rootEntries * FA_ENTRY_SIZE) - 1) >> layout->sectorShift;
    layout->firstDataSector =
        layout->tables * layout->tableSectors + (layout->rootSectors + layout->reservedSectors);
    dataSectors = layout->sectors - layout->firstDataSector;
    layout->clusters = dataSectors >> layout->clusterShift;
    if (layout->clusters < MAX_CLUSTERS_FAT12) {
        layout->type = FAT12;
        layout->firstRootSector = layout->reservedSectors + layout->tables * layout->tableSectors;
    } else if (layout->clusters < MAX_CLUSTERS_FAT16) {
        layout->type = FAT16;
        layout->firstRootSector = layout->reservedSectors + layout->tables * layout->tableSectors;
    } else {
        layout->type = FAT32;
        layout->firstRootSector = 0;
    }
}

s32 FatLayoutRead(FatLayout* layout, u8* sector) {
    u16 sectors;
    s32 error = FA_DISK_OK;
    u16 tableSectors;
    u16 version;
    if (!FatIsBootSector(sector)) {
        error = FA_DISK_NO_LAYOUT;
    } else {
        layout->sectorSize = FA_LOAD16(sector, 11);
        layout->clusterSectors = sector[13];
        layout->reservedSectors = FA_LOAD16(sector, 14);
        layout->tables = sector[16];
        layout->rootEntries = FA_LOAD16(sector, 17);
        layout->media = sector[21];
        sectors = FA_LOAD16(sector, 19);
        layout->sectors = sectors == 0 ? FA_LOAD32(sector + 32) : sectors;
        tableSectors = FA_LOAD16(sector, 22);
        layout->tableSectors = tableSectors == 0 ? FA_LOAD32(sector + 36) : tableSectors;
        FatLayoutCalculate(layout);

        switch (layout->type) {
        case FAT12:
        case FAT16:
            if (tableSectors == 0) {
                error = FA_DISK_BAD_LAYOUT;
            }
            break;
        case FAT32:
            if (sectors != 0 || tableSectors != 0) {
                error = FA_DISK_BAD_LAYOUT;
            }
            version = FA_LOAD16(sector, 42);
            layout->tableFlags = FA_LOAD16(sector, 40);
            layout->rootCluster = FA_LOAD32(sector + 44);
            layout->infoSector = FA_LOAD16(sector, 48);
            layout->backupSector = FA_LOAD16(sector, 50);
            layout->firstRootSector = layout->firstDataSector + ((layout->rootCluster - 2) << layout->clusterShift);
            if (version != 0) {
                error = FA_DISK_BAD_LAYOUT;
            }
            break;
        default:
            error = FA_DISK_BAD_LAYOUT;
            break;
        }

        if (layout->tableFlags & ONE_ACTIVE_TABLE) {
            layout->activeTables = 1;
            layout->firstTableSector =
                layout->reservedSectors + (layout->tableFlags & ACTIVE_TABLE) * layout->tableSectors;
        } else {
            layout->activeTables = layout->tables;
            layout->firstTableSector = layout->reservedSectors;
        }
    }
    return error;
}

// Only FAT32 has the sector with these counts
s32 FatLayoutReadInfo(FatLayout* layout, u8* sector, u32* freeClusters, u32* nextCluster) {
    u32 freeCount;
    u32 next;
    *freeClusters = FA_UNKNOWN;
    *nextCluster = FA_UNKNOWN;
    if (FA_LOAD32(sector) == 0x41615252 && FA_LOAD32(sector + 484) == 0x61417272 &&
        FA_LOAD32(sector + 508) == 0xAA550000) {
        freeCount = FA_LOAD32(sector + 488);
        next = FA_LOAD32(sector + 492);
        if (freeCount >= 2 && freeCount < layout->clusters + 2) {
            *freeClusters = freeCount;
        }
        if (next >= 2 && next < layout->clusters + 2) {
            *nextCluster = next;
        }
    }
    return FA_DISK_OK;
}
