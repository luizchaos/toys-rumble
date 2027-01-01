#include "revolution/fa_internal.h"

FaDiskSet gFaDiskSet;

s32 FaManagerInit(u32 config, void* param) {
    return FaDiskInitSet();
}

s32 FaManagerOpenDisk(FaDiskSetup* setup, FaDisk** disk) {
    s32 error;
    *disk = NULL;
    error = FaDiskOpen(setup, disk);
    if (error != FA_DISK_OK) {
        return error;
    }
    return FA_DISK_OK;
}

s32 FaManagerCloseDisk(FaDisk* disk) {
    return FaDiskClose(disk);
}

s32 FaManagerOpenPartition(FaDisk* disk, s32 index, FaPartition** partition) {
    s32 error;
    *partition = NULL;
    error = FaPartitionOpen(disk, index, partition);
    if (error != FA_DISK_OK) {
        return error;
    }
    return FA_DISK_OK;
}

s32 FaManagerClosePartition(FaPartition* partition) {
    s32 error;
    error = FaPartitionClose(partition);
    if (error != FA_DISK_OK) {
        return error;
    }
    return FA_DISK_OK;
}
