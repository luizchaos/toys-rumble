#include "revolution/nand.h"
#include "revolution/os/OSAlarm.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSTime.h"

#define PLAY_RECORD_WORDS 31

#define STATE_IDLE 0
#define STATE_OPEN 1
#define STATE_READ 2
#define STATE_SEEK 3
#define STATE_WAIT 4
#define STATE_WRITE 5
#define STATE_CLOSE 6
#define STATE_ERROR 7
#define STATE_TIMEOUT 8
#define STATE_STOPPED 9

typedef struct OSPlayRecord {
    u32 checksum;
    u32 title[21];
    OSTime playStartTime;
    OSTime playStopTime;
    u32 reserved[6];
} OSPlayRecord;

static NANDCommandBlock Block;
static NANDFileInfo FileInfo;
static OSAlarm PlayRecordAlarm;
static OSPlayRecord PlayRecord __attribute__((aligned(32))) = {0};

static OSTime PlayRecordLastCloseTime;
static s32 PlayRecordLastError;
static BOOL PlayRecordRetry;
static BOOL PlayRecordTerminated;
static BOOL PlayRecordTerminate;
static BOOL PlayRecordError;
static BOOL PlayRecordGet;

static s32 PlayRecordState = STATE_STOPPED;

static void PlayRecordCallback(s32 result, NANDCommandBlock* block);

static u32 SumRecord(const OSPlayRecord* record) {
    u32 sum = 0;
    const u32* word = (const u32*)record;
    int i;

    word++;
    for (i = 0; i < PLAY_RECORD_WORDS; i++) {
        sum += *word++;
    }
    return sum;
}

static void StampRecord(void) {
    PlayRecord.playStopTime = OSGetTime();
    PlayRecord.checksum = SumRecord(&PlayRecord);
}

static void PlayRecordAlarmCallback(OSAlarm* alarm, OSContext* context) {
    PlayRecordCallback(NAND_RESULT_OK, NULL);
}

#define SET_RECORD_ALARM(ticks)                                                                                        \
    do {                                                                                                               \
        OSCreateAlarm(&PlayRecordAlarm);                                                                               \
        OSSetAlarm(&PlayRecordAlarm, ticks, PlayRecordAlarmCallback);                                                  \
    } while (0)

static void PlayRecordCallback(s32 result, NANDCommandBlock* block) {
    s32 next = NAND_RESULT_OK;

    PlayRecordLastError = result;

    if (PlayRecordTerminate) {
        PlayRecordTerminated = TRUE;
        return;
    }

    if (!PlayRecordRetry) {
        switch (PlayRecordState) {
        case STATE_IDLE:
            PlayRecordState = STATE_OPEN;
            break;
        case STATE_OPEN:
            if (result == NAND_RESULT_NOTREADY) {
                PlayRecordRetry = TRUE;
                SET_RECORD_ALARM(OSSecondsToTicks(1));
                return;
            }
            if (result == NAND_RESULT_OK) {
                if (!PlayRecordGet) {
                    PlayRecordState = STATE_READ;
                } else {
                    PlayRecordState = STATE_WAIT;
                }
            } else {
                PlayRecordError = TRUE;
                PlayRecordState = STATE_ERROR;
                return;
            }
            break;
        case STATE_READ:
            if (result == sizeof(OSPlayRecord)) {
                PlayRecordGet = TRUE;
                PlayRecordLastCloseTime = PlayRecord.playStopTime;
                PlayRecordState = STATE_SEEK;
            } else {
                PlayRecordError = TRUE;
                PlayRecordState = STATE_CLOSE;
            }
            break;
        case STATE_SEEK:
            if (result == NAND_RESULT_OK) {
                PlayRecordState = STATE_WAIT;
            } else {
                PlayRecordError = TRUE;
                PlayRecordState = STATE_CLOSE;
            }
            break;
        case STATE_WAIT:
            PlayRecordState = STATE_WRITE;
            break;
        case STATE_WRITE:
            if (result == sizeof(OSPlayRecord)) {
                if (OSGetTime() - PlayRecordLastCloseTime > OSSecondsToTicks((s64)300)) {
                    PlayRecordState = STATE_CLOSE;
                } else {
                    PlayRecordState = STATE_SEEK;
                }
            } else {
                PlayRecordError = TRUE;
                PlayRecordState = STATE_CLOSE;
            }
            break;
        case STATE_CLOSE:
            if (PlayRecordError) {
                PlayRecordState = STATE_ERROR;
                return;
            }
            if (result == NAND_RESULT_OK) {
                PlayRecordLastCloseTime = PlayRecord.playStopTime;
                PlayRecordState = STATE_OPEN;
            } else {
                PlayRecordState = STATE_ERROR;
                PlayRecordError = TRUE;
                return;
            }
            break;
        default:
            PlayRecordState = STATE_ERROR;
            PlayRecordError = TRUE;
            return;
        }
    }

    PlayRecordRetry = FALSE;
    switch (PlayRecordState) {
    case STATE_OPEN:
        next = NANDOpenAsync("/title/00000001/00000002/data/play_rec.dat", &FileInfo, NAND_ACCESS_RW,
                             PlayRecordCallback, &Block);
        break;
    case STATE_READ:
        next = NANDReadAsync(&FileInfo, &PlayRecord, sizeof(OSPlayRecord), PlayRecordCallback, &Block);
        break;
    case STATE_SEEK:
        next = NANDSeekAsync(&FileInfo, 0, NAND_SEEK_SET, PlayRecordCallback, &Block);
        break;
    case STATE_WAIT:
        SET_RECORD_ALARM(OSSecondsToTicks((s64)60));
        break;
    case STATE_WRITE:
        StampRecord();
        next = NANDWriteAsync(&FileInfo, &PlayRecord, sizeof(OSPlayRecord), PlayRecordCallback, &Block);
        break;
    case STATE_CLOSE:
        next = NANDCloseAsync(&FileInfo, PlayRecordCallback, &Block);
        break;
    }

    if (next != NAND_RESULT_OK) {
        if (next == NAND_RESULT_BUSY) {
            SET_RECORD_ALARM(OSSecondsToTicks(1));
            PlayRecordRetry = TRUE;
        } else {
            PlayRecordError = TRUE;
            switch (PlayRecordState) {
            case STATE_READ:
            case STATE_SEEK:
            case STATE_WRITE:
                PlayRecordState = STATE_CLOSE;
                next = NANDCloseAsync(&FileInfo, PlayRecordCallback, &Block);
                if (next == NAND_RESULT_BUSY) {
                    PlayRecordRetry = TRUE;
                    SET_RECORD_ALARM(OSSecondsToTicks(1));
                }
                break;
            default:
                PlayRecordState = STATE_ERROR;
                break;
            }
        }
    }
    PlayRecordLastError = next;
}

void __OSStartPlayRecord(void) {
    if (NANDInit() == NAND_RESULT_OK) {
        PlayRecordTerminate = FALSE;
        PlayRecordGet = FALSE;
        PlayRecordState = STATE_IDLE;
        PlayRecordError = FALSE;
        PlayRecordRetry = FALSE;
        PlayRecordTerminated = FALSE;
        PlayRecordLastError = NAND_RESULT_OK;
        PlayRecordCallback(NAND_RESULT_OK, NULL);
    }
}

void __OSStopPlayRecord(void) {
    BOOL level;
    OSTime start;

    level = OSDisableInterrupts();
    PlayRecordTerminate = TRUE;

    if (PlayRecordState == STATE_ERROR || PlayRecordState == STATE_IDLE || PlayRecordState == STATE_STOPPED ||
        PlayRecordState == STATE_TIMEOUT) {
        OSRestoreInterrupts(level);
    } else if (PlayRecordState == STATE_WAIT) {
        OSCancelAlarm(&PlayRecordAlarm);
        OSRestoreInterrupts(level);
        StampRecord();
        NANDWrite(&FileInfo, &PlayRecord, sizeof(OSPlayRecord));
        NANDClose(&FileInfo);
    } else {
        if (PlayRecordRetry) {
            OSCancelAlarm(&PlayRecordAlarm);
            OSRestoreInterrupts(level);
        } else {
            OSRestoreInterrupts(level);
            start = OSGetTime();
            while (TRUE) {
                if (PlayRecordTerminated) {
                    break;
                }
                if (OSGetTime() - start > OSMillisecondsToTicks(500)) {
                    PlayRecordState = STATE_TIMEOUT;
                    return;
                }
            }
        }

        switch (PlayRecordState) {
        case STATE_READ:
        case STATE_SEEK:
        case STATE_WRITE:
            NANDClose(&FileInfo);
            break;
        case STATE_OPEN:
            if (PlayRecordLastError == NAND_RESULT_OK && !PlayRecordRetry) {
                NANDClose(&FileInfo);
            }
            break;
        case STATE_CLOSE:
            if (PlayRecordRetry) {
                NANDClose(&FileInfo);
            }
            break;
        }
    }
    PlayRecordState = STATE_STOPPED;
}
