#include "revolution/dvd.h"
#include "revolution/nand.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSTime.h"

/*
 * Keeps the last errors in /shared2/test2/dvderror.dat. The first record is
 * the first error ever stored, and the next ones are used in turn. The second
 * record of the file knows which one comes next.
 */
#define ERROR_DIR "/shared2/test2"
#define ERROR_FILE ERROR_DIR "/dvderror.dat"
#define ERROR_RECORDS 7

#define UNKNOWN_REGISTER 0xFFFFFFFF

#define STORE_OK 1
#define STORE_FAILED 2

#define REPORT(result)                                                                                                 \
    if (Callback) {                                                                                                    \
        Callback(result, NULL);                                                                                        \
    }

static BOOL ExistFlag = FALSE;
static NANDCommandBlock NandBlock;
static NANDFileInfo NandInfo;
static DVDCBCallback Callback;
static u32 NextOffset;
DVDErrorInfo __ErrorInfo __attribute__((aligned(32)));
DVDErrorInfo __FirstErrorInfo __attribute__((aligned(32)));

void cbForNandClose(s32 result, NANDCommandBlock* block) {
    REPORT((result == NAND_RESULT_OK) ? STORE_OK : STORE_FAILED);
}

void cbForNandWrite(s32 result, NANDCommandBlock* block) {
    if (NANDCloseAsync(&NandInfo, cbForNandClose, &NandBlock) != NAND_RESULT_OK) {
        REPORT(STORE_FAILED);
    }
}

void cbForNandSeek(s32 result, NANDCommandBlock* block) {
    if (result == sizeof(DVDErrorInfo) * (1 + NextOffset)) {
        if (NextOffset == 0) {
            __ErrorInfo.nextOffset = (NextOffset + 1) % ERROR_RECORDS;
        }
        DCFlushRange((void*)&__ErrorInfo, sizeof(__ErrorInfo));
        if (NANDWriteAsync(&NandInfo, (void*)&__ErrorInfo, sizeof(__ErrorInfo), cbForNandWrite,
                           &NandBlock) != NAND_RESULT_OK) {
            cbForNandWrite(-1, NULL);
        }
    } else {
        REPORT(STORE_FAILED);
    }
}

void cbForNandWrite0(s32 result, NANDCommandBlock* block) {
    if (result == sizeof(__FirstErrorInfo)) {
        if (NANDSeekAsync(&NandInfo, (s32)(sizeof(DVDErrorInfo) * (1 + NextOffset)), NAND_SEEK_SET, cbForNandSeek,
                          &NandBlock) != NAND_RESULT_OK) {
            cbForNandSeek(-1, NULL);
        }
    } else {
        REPORT(STORE_FAILED);
    }
}

void cbForNandSeek2(s32 result, NANDCommandBlock* block) {
    if (result == sizeof(DVDErrorInfo)) {
        __FirstErrorInfo.nextOffset = (__FirstErrorInfo.nextOffset + 1) % ERROR_RECORDS;
        if (NANDWriteAsync(&NandInfo, (void*)&__FirstErrorInfo, sizeof(__FirstErrorInfo), cbForNandWrite0,
                           &NandBlock) != NAND_RESULT_OK) {
            cbForNandWrite0(-1, NULL);
        }
    } else {
        REPORT(STORE_FAILED);
    }
}

void cbForNandRead(s32 result, NANDCommandBlock* block) {
    if (result == sizeof(DVDErrorInfo)) {
        NextOffset = __FirstErrorInfo.nextOffset;
        if (NANDSeekAsync(&NandInfo, sizeof(DVDErrorInfo), NAND_SEEK_SET, cbForNandSeek2,
                          &NandBlock) != NAND_RESULT_OK) {
            cbForNandSeek2(-1, NULL);
        }
    } else {
        __ErrorInfo.nextOffset = 1;
        if (NANDWriteAsync(&NandInfo, (void*)&__ErrorInfo, sizeof(__ErrorInfo), cbForNandWrite,
                           &NandBlock) != NAND_RESULT_OK) {
            cbForNandWrite(-1, NULL);
        }
    }
}

void cbForNandSeek0(s32 result, NANDCommandBlock* block) {
    if (result == 0) {
        NextOffset = 0;
        __ErrorInfo.nextOffset = 1;
        if (NANDWriteAsync(&NandInfo, (void*)&__FirstErrorInfo, sizeof(__FirstErrorInfo), cbForNandWrite0,
                           &NandBlock) != NAND_RESULT_OK) {
            cbForNandWrite0(-1, NULL);
        }
    } else {
        REPORT(STORE_FAILED);
    }
}

void cbForNandSeek1(s32 result, NANDCommandBlock* block) {
    if (result == sizeof(DVDErrorInfo)) {
        if (NANDReadAsync(&NandInfo, (void*)&__FirstErrorInfo, sizeof(__FirstErrorInfo), cbForNandRead,
                          &NandBlock) != NAND_RESULT_OK) {
            cbForNandRead(-1, NULL);
        }
    } else {
        if (NANDSeekAsync(&NandInfo, 0, NAND_SEEK_SET, cbForNandSeek0, &NandBlock) != NAND_RESULT_OK) {
            cbForNandSeek0(-1, NULL);
        }
    }
}

void cbForNandOpen(s32 result, NANDCommandBlock* block) {
    if (result == NAND_RESULT_OK) {
        if (ExistFlag) {
            if (NANDSeekAsync(&NandInfo, sizeof(DVDErrorInfo), NAND_SEEK_SET, cbForNandSeek1,
                              &NandBlock) != NAND_RESULT_OK) {
                cbForNandSeek1(-1, NULL);
            }
        } else {
            NextOffset = 0;
            __ErrorInfo.nextOffset = 1;
            if (NANDWriteAsync(&NandInfo, (void*)&__FirstErrorInfo, sizeof(__FirstErrorInfo), cbForNandWrite0,
                               &NandBlock) != NAND_RESULT_OK) {
                cbForNandWrite0(-1, NULL);
            }
        }
    } else {
        REPORT(STORE_FAILED);
    }
}

void cbForNandCreate(s32 result, NANDCommandBlock* block) {
    if (result == NAND_RESULT_OK || result == NAND_RESULT_EXISTS) {
        if (result == NAND_RESULT_EXISTS) {
            ExistFlag = TRUE;
        }
        if (NANDPrivateOpenAsync(ERROR_FILE, &NandInfo, NAND_ACCESS_RW, cbForNandOpen, &NandBlock) != NAND_RESULT_OK) {
            REPORT(STORE_FAILED);
        }
    } else {
        REPORT(STORE_FAILED);
    }
}

void cbForNandCreateDir(s32 result, NANDCommandBlock* block) {
    if (result == NAND_RESULT_OK || result == NAND_RESULT_EXISTS) {
        if (NANDPrivateCreateAsync(ERROR_FILE, NAND_PERM_ALL, 0, cbForNandCreate, &NandBlock) != NAND_RESULT_OK) {
            REPORT(STORE_FAILED);
        }
    } else {
        REPORT(STORE_FAILED);
    }
}

void cbForPrepareControlRegister(u32 intType) {
    if (intType == DVD_LOW_INT_TC) {
        __ErrorInfo.control = DVDLowGetControlRegister();
    } else {
        __ErrorInfo.control = UNKNOWN_REGISTER;
    }
    if (NANDPrivateCreateDirAsync(ERROR_DIR, NAND_PERM_ALL, 0, cbForNandCreateDir, &NandBlock) != NAND_RESULT_OK) {
        REPORT(STORE_FAILED);
    }
}

void cbForPrepareStatusRegister(u32 intType) {
    if (intType == DVD_LOW_INT_TC) {
        __ErrorInfo.status = DVDLowGetStatusRegister();
    } else {
        __ErrorInfo.status = UNKNOWN_REGISTER;
    }
    if (!DVDLowPrepareControlRegister(cbForPrepareControlRegister)) {
        REPORT(STORE_FAILED);
    }
}

void __DVDStoreErrorCode(u32 error, DVDCBCallback callback) {
    __ErrorInfo.error = error;
    __ErrorInfo.dateTime = (u32)OSTicksToSeconds(OSGetTime());
    Callback = callback;
    DVDLowPrepareStatusRegister(cbForPrepareStatusRegister);
}
