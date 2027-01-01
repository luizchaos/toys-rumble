#include "revolution/fa_internal.h"

#define TABLE_OFFSET 446
#define MAX_PARTITIONS 4

#define VOLATILE(data, offset) (((volatile u8*)(data))[offset])

s32 FatCheckPartitionTable(u8* sector, u32 sectors, u32* isTable) {
    u32 starts[MAX_PARTITIONS];
    u32 sizes[MAX_PARTITIONS];
    s16 i;
    *isTable = FALSE;
    if (sector[510] != 0x55 || sector[511] != 0xAA) {
        return FA_DISK_NOT_BOOT_SECTOR;
    }
    for (i = 0; i < MAX_PARTITIONS; i++, sector += 16) {
        starts[i] = 0;
        starts[i] = VOLATILE(sector, TABLE_OFFSET + 8) + (VOLATILE(sector, TABLE_OFFSET + 9) << 8) +
                    (sector[TABLE_OFFSET + 10] << 16) + (sector[TABLE_OFFSET + 11] << 24);
        sizes[i] = VOLATILE(sector, TABLE_OFFSET + 12) + (VOLATILE(sector, TABLE_OFFSET + 13) << 8) +
                   (VOLATILE(sector, TABLE_OFFSET + 14) << 16) + (VOLATILE(sector, TABLE_OFFSET + 15) << 24);
        if (starts[i] != 0 && sizes[i] != 0) {
            if (i == 0) {
                *isTable = TRUE;
            }
        } else if (i == 0) {
            return FA_DISK_NOT_BOOT_SECTOR;
        }
    }

    for (i = 0; i < MAX_PARTITIONS; i++) {
        if (starts[i] + sizes[i] > sectors) {
            if (i == 0) {
                *isTable = FALSE;
            }
            return FA_DISK_NOT_BOOT_SECTOR;
        }
    }
    return FA_DISK_OK;
}

BOOL FatIsBootSector(u8* sector) {
    s32 isBoot = TRUE;
    u16 sectorSize;
    u8 clusterSectors;
    u8 media;

    // It starts with a jump
    if (sector[0] != 0xEB || sector[2] != 0x90) {
        if (sector[0] != 0xE9) {
            isBoot = FALSE;
        }
    }
    if (sector[510] != 0x55 || sector[511] != 0xAA) {
        isBoot = FALSE;
    }
    sectorSize = FA_LOAD16(sector, 11);
    if (sectorSize != 512 && sectorSize != 1024 && sectorSize != 2048 && sectorSize != 4096) {
        isBoot = FALSE;
    }
    clusterSectors = sector[13];
    if (clusterSectors != 1 && clusterSectors != 2 && clusterSectors != 4 && clusterSectors != 8 &&
        clusterSectors != 16 && clusterSectors != 32 && clusterSectors != 64 && clusterSectors != 128) {
        isBoot = FALSE;
    }
    media = sector[21];
    if (media != 0xF0 && media != 0xF8 && media != 0xF9 && media != 0xFA && media != 0xFB && media != 0xFC &&
        media != 0xFD && media != 0xFE && media != 0xFF) {
        isBoot = FALSE;
    }
    return isBoot;
}
