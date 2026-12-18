#include <string.h>
#include "revolution/nand.h"

typedef struct OSStateFlags {
    u32 checksum;
    u32 words[7];
} OSStateFlags;

static OSStateFlags StateFlags __attribute__((aligned(32)));

static u32 SumFlags(const OSStateFlags* flags) {
    const u32* word = flags->words;
    u32 sum = 0;
    int left = 7;

    while (left-- > 0) {
        sum += *word++;
    }
    return sum;
}

BOOL __OSWriteStateFlags(const OSStateFlags* flags) {
    NANDFileInfo file;
    s32 status;

    memcpy(&StateFlags, flags, sizeof(OSStateFlags));
    StateFlags.checksum = SumFlags(&StateFlags);

    status = NANDOpen("/title/00000001/00000002/data/state.dat", &file, NAND_ACCESS_WRITE);
    if (status == NAND_RESULT_OK) {
        status = NANDWrite(&file, &StateFlags, sizeof(OSStateFlags));
        if (status != sizeof(OSStateFlags)) {
            NANDClose(&file);
            return FALSE;
        }
        status = NANDClose(&file);
        if (status != NAND_RESULT_OK) {
            return FALSE;
        }
    } else {
        return FALSE;
    }
    return TRUE;
}

BOOL __OSReadStateFlags(OSStateFlags* flags) {
    NANDFileInfo file;
    s32 read;

    if (NANDOpen("/title/00000001/00000002/data/state.dat", &file, NAND_ACCESS_READ) == NAND_RESULT_OK) {
        read = NANDRead(&file, &StateFlags, sizeof(OSStateFlags));
        NANDClose(&file);
        if (read != sizeof(OSStateFlags)) {
            NANDDelete("/title/00000001/00000002/data/state.dat");
            memset(flags, 0, sizeof(OSStateFlags));
            return FALSE;
        }
    } else {
        memset(flags, 0, sizeof(OSStateFlags));
        return FALSE;
    }

    if (StateFlags.checksum != SumFlags(&StateFlags)) {
        memset(flags, 0, sizeof(OSStateFlags));
        return FALSE;
    }

    memcpy(flags, &StateFlags, sizeof(OSStateFlags));
    return TRUE;
}
