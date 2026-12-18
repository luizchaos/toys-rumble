#include "revolution/nand.h"

#define NANDBOOTINFO_PERMISSION 0x3F

typedef struct OSNandbootInfo {
    u32 checksum;
    u32 words[1031];
} OSNandbootInfo;

static u32 SumInfo(const OSNandbootInfo* info) {
    const u32* word = info->words;
    u32 sum = 0;
    int i;

    for (i = 0; i < 1031; i++) {
        sum += *word++;
    }
    return sum;
}

BOOL __OSCreateNandbootInfo(void) {
    NANDStatus status;
    s32 result = NANDPrivateGetStatus("/shared2/sys/NANDBOOTINFO", &status);

    if (result == NAND_RESULT_OK && status.permission == NANDBOOTINFO_PERMISSION) {
        return TRUE;
    }

    if (result == NAND_RESULT_OK && status.permission != NANDBOOTINFO_PERMISSION) {
        if (NANDPrivateDelete("/shared2/sys/NANDBOOTINFO") != NAND_RESULT_OK) {
            return FALSE;
        }
    } else if (result != NAND_RESULT_NOEXISTS) {
        return FALSE;
    }

    if (NANDPrivateCreate("/shared2/sys/NANDBOOTINFO", NANDBOOTINFO_PERMISSION, 0) != NAND_RESULT_OK) {
        return FALSE;
    }
    return TRUE;
}

BOOL __OSWriteNandbootInfo(OSNandbootInfo* info) {
    NANDFileInfo file;

    info->checksum = SumInfo(info);

    if (NANDPrivateOpen("/shared2/sys/NANDBOOTINFO", &file, NAND_ACCESS_WRITE) == NAND_RESULT_OK) {
        if (NANDWrite(&file, info, sizeof(OSNandbootInfo)) != sizeof(OSNandbootInfo)) {
            NANDClose(&file);
            return FALSE;
        }
        return NANDClose(&file) == NAND_RESULT_OK;
    }
    return FALSE;
}
