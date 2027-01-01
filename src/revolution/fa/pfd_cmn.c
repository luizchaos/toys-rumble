#include "revolution/fa_system.h"

u8 FaDiskGetLetters(FaDisk* disk, char* letters, u8 maxCount) {
    u32 i;
    u8 count;
    char* dst;
    FaPartition* partition;
    u8 j;
    FaVolume* volume;
    if (letters == NULL || maxCount == 0) {
        return 0;
    }
    partition = gFaDiskSet.partitions;
    dst = letters;
    count = 0;
    for (i = 0; i < FA_MAX_DISKS; ++i, ++partition) {
        if (FaPartitionIsInitialized(partition) && partition->disk == disk) {
            volume = gFaVolumeSet.volumes;
            for (j = 0; j < FA_MAX_DISKS; ++j, ++volume) {
                if (volume->partition == partition) {
                    *dst++ = volume->letter;
                    if (++count == maxCount) {
                        break;
                    }
                }
            }
        }
        if (count == maxCount) {
            break;
        }
    }
    return count;
}
