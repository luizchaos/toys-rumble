#include "revolution/dvd.h"
#include "revolution/os/OSBootInfo.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSInterrupt.h"

#define SOURCE_FILE "dvdfs.c"

#define FST_DIR_MASK 0xFF000000

typedef struct FSTEntry {
    u32 typeAndNameOffset;
    u32 parentOrPosition;
    u32 nextEntryOrLength;
} FSTEntry;

static OSBootInfo* BootInfo;
static FSTEntry* FstStart;
static char* FstStringStart;
static u32 MaxEntryNum;
OSThreadQueue __DVDThreadQueue;
u32 __DVDLongFileNameFlag = 1;

#define ENTRY_IS_DIR(i) (((FstStart[i].typeAndNameOffset & FST_DIR_MASK) == 0) ? FALSE : TRUE)

static void cbForReadSync(s32 result, DVDCommandBlock* block);

void __DVDFSInit(void) {
    BootInfo = (OSBootInfo*)OSPhysicalToCached(0);
    FstStart = (FSTEntry*)BootInfo->fstLocation;
    if (FstStart != NULL) {
        // The first entry is the root directory, and the names follow the last one
        MaxEntryNum = FstStart[0].nextEntryOrLength;
        FstStringStart = (char*)&FstStart[MaxEntryNum];
    }
}

BOOL DVDFastOpen(s32 entryNum, DVDFileInfo* info) {
    if (entryNum < 0 || entryNum >= MaxEntryNum || ENTRY_IS_DIR(entryNum)) {
        return FALSE;
    }

    info->startAddr = FstStart[entryNum].parentOrPosition >> __DVDLayoutFormat;
    info->length = FstStart[entryNum].nextEntryOrLength;
    info->callback = (DVDCallback)NULL;
    info->block.state = DVD_STATE_END;
    return TRUE;
}

BOOL DVDClose(DVDFileInfo* info) {
    DVDCancel(&info->block);
    return TRUE;
}

s32 DVDReadPrio(DVDFileInfo* info, void* addr, s32 length, s32 offset, s32 prio) {
    BOOL result, enabled;
    DVDCommandBlock* block;
    s32 state, readSize;

    if (!(0 <= offset && offset <= info->length)) {
        OSPanic(SOURCE_FILE, 893, "DVDRead(): specified area is out of the file  ");
    }
    if (!(0 <= offset + length && offset + length < info->length + 32)) {
        OSPanic(SOURCE_FILE, 899, "DVDRead(): specified area is out of the file  ");
    }

    block = &info->block;
    result = DVDReadAbsAsyncPrio(block, addr, length, (u32)(info->startAddr + (offset >> 2)), cbForReadSync, prio);
    if (result == FALSE) {
        return DVD_RESULT_FATAL_ERROR;
    }

    enabled = OSDisableInterrupts();
    for (;;) {
        state = ((DVDCommandBlock*)block)->state;
        if (state == DVD_STATE_END) {
            readSize = (s32)block->transferredSize;
            break;
        }
        if (state == DVD_STATE_FATAL_ERROR) {
            readSize = DVD_RESULT_FATAL_ERROR;
            break;
        }
        if (state == DVD_STATE_CANCELED) {
            readSize = DVD_RESULT_CANCELED;
            break;
        }
        OSSleepThread(&__DVDThreadQueue);
    }
    OSRestoreInterrupts(enabled);
    return readSize;
}

static void cbForReadSync(s32 result, DVDCommandBlock* block) {
    OSWakeupThread(&__DVDThreadQueue);
}

void* DVDGetFSTLocation(void) {
    return BootInfo->fstLocation;
}
