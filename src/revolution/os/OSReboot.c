#include "revolution/os/OSArena.h"
#include "revolution/os/OSInterrupt.h"

#define OS_BOOT_PARTITION_TYPE (*(u32*)0x80003194)

extern u32 __OSNextPartitionType;

void __OSBootDol(u32 dolOffset, u32 restartCode, char* const argv[]);

static void* SaveStart = NULL;
static void* SaveEnd = NULL;

void __OSReboot(u32 resetCode, u32 dolOffset) {
    char* argv[1];

    OSDisableInterrupts();
    OSSetArenaLo((void*)0x81280000);
    OSSetArenaHi((void*)0x812F0000);
    argv[0] = NULL;
    __OSNextPartitionType = OS_BOOT_PARTITION_TYPE;
    __OSBootDol(dolOffset, resetCode | 0x80000000, argv);
}

void OSGetSaveRegion(void** start, void** end) {
    *start = SaveStart;
    *end = SaveEnd;
}
