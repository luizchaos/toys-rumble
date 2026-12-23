#include "revolution/nand/NANDInternal.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSTime.h"
#include "stdarg.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"

/*
 * nanderr.log has 256-byte lines. The first one starts with the number of the
 * last message, and the 63 after it hold the messages in turn.
 */
#define LINE_SIZE 256
#define LOG_MESSAGES 63

#define FD_FREE -255
#define FD_RESERVED -254

enum {
    STAGE_OPEN = 1,
    STAGE_SEEK_HEADER,
    STAGE_READ_HEADER,
    STAGE_SEEK_HEADER_AGAIN,
    STAGE_WRITE_HEADER,
    STAGE_SEEK_LINE,
    STAGE_WRITE_LINE,
    STAGE_CLOSE,
    STAGE_DONE
};

static IOSFd s_fd = FD_FREE;
static int s_stage;
static char s_message[LINE_SIZE] __attribute__((aligned(64)));
static NANDLoggingCallback s_callback = NULL;

static void asyncRoutine(ISFSError result, void* arg);
static void FormatLine(char* line, int number, const char* message);

__attribute__((never_inline)) BOOL reserveFileDescriptor(void) {
    BOOL enabled;
    BOOL busy;

    enabled = OSDisableInterrupts();
    if (s_fd == FD_FREE) {
        s_fd = FD_RESERVED;
        busy = FALSE;
    } else {
        busy = TRUE;
    }
    OSRestoreInterrupts(enabled);
    return busy ? FALSE : TRUE;
}

BOOL NANDLoggingAddMessageAsync(NANDLoggingCallback callback, const char* format, ...) {
    va_list args;
    ISFSError error;

    if (!reserveFileDescriptor()) {
        return FALSE;
    }

    va_start(args, format);
    vsnprintf(s_message, sizeof(s_message), format, args);
    va_end(args);

    s_callback = callback;
    s_stage = STAGE_OPEN;
    error = ISFS_OpenAsync((const u8*)"/shared2/test2/nanderr.log", NAND_ACCESS_RW, asyncRoutine, NULL);
    if (error == ISFS_ERROR_OK) {
        return TRUE;
    } else {
        return FALSE;
    }
}

static void ReportResult(BOOL success) {
    if (s_callback) {
        s_callback(success);
    }
}

// Each stage checks the result of the one before it
static void asyncRoutine(ISFSError result, void* arg) {
    ISFSError error;
    static char s_rBuf[LINE_SIZE] __attribute__((aligned(64)));
    static char s_wBuf[LINE_SIZE] __attribute__((aligned(64)));

    ++s_stage;
    if (s_stage == STAGE_SEEK_HEADER) {
        if (result >= 0) {
            s_fd = result;
            error = ISFS_SeekAsync(s_fd, 0, ISFS_SEEK_SET, asyncRoutine, NULL);
            if (error != ISFS_ERROR_OK) {
                ReportResult(FALSE);
            }
        } else {
            ReportResult(FALSE);
        }
    } else if (s_stage == STAGE_READ_HEADER) {
        if (result == 0) {
            error = ISFS_ReadAsync(s_fd, (u8*)s_rBuf, LINE_SIZE, asyncRoutine, NULL);
            if (error != ISFS_ERROR_OK) {
                ReportResult(FALSE);
            }
        } else {
            ReportResult(FALSE);
        }
    } else if (s_stage == STAGE_SEEK_HEADER_AGAIN) {
        if (result == LINE_SIZE) {
            error = ISFS_SeekAsync(s_fd, 0, ISFS_SEEK_SET, asyncRoutine, NULL);
            if (error != ISFS_ERROR_OK) {
                ReportResult(FALSE);
            }
        } else {
            ReportResult(FALSE);
        }
    } else if (s_stage == STAGE_WRITE_HEADER) {
        if (result == 0) {
            int number = 0;

            s_rBuf[LINE_SIZE - 1] = '\0';
            number = atoi(s_rBuf);
            FormatLine(s_wBuf, number, s_message);
            error = ISFS_WriteAsync(s_fd, (const u8*)s_wBuf, LINE_SIZE, asyncRoutine, NULL);
            if (error != ISFS_ERROR_OK) {
                ReportResult(FALSE);
            }
        } else {
            ReportResult(FALSE);
        }
    } else if (s_stage == STAGE_SEEK_LINE) {
        if (result == LINE_SIZE) {
            int number = atoi(s_rBuf);

            error = ISFS_SeekAsync(s_fd, number * LINE_SIZE, ISFS_SEEK_SET, asyncRoutine, NULL);
            if (error != ISFS_ERROR_OK) {
                ReportResult(FALSE);
            }
        } else {
            ReportResult(FALSE);
        }
    } else if (s_stage == STAGE_WRITE_LINE) {
        int number = atoi(s_rBuf);

        if (result == number * LINE_SIZE) {
            error = ISFS_WriteAsync(s_fd, (const u8*)s_wBuf, LINE_SIZE, asyncRoutine, NULL);
            if (error != ISFS_ERROR_OK) {
                ReportResult(FALSE);
            }
        } else {
            ReportResult(FALSE);
        }
    } else if (s_stage == STAGE_CLOSE) {
        if (result == LINE_SIZE) {
            error = ISFS_CloseAsync(s_fd, asyncRoutine, NULL);
            if (error != ISFS_ERROR_OK) {
                ReportResult(FALSE);
            }
        } else {
            ReportResult(FALSE);
        }
    } else if (s_stage == STAGE_DONE) {
        if (result == ISFS_ERROR_OK) {
            s_fd = FD_FREE;
            ReportResult(TRUE);
        } else {
            ReportResult(FALSE);
        }
    }
}

static void FormatLine(char* line, int number, const char* message) {
    char titleId[64];
    int end = 0;
    OSCalendarTime time;

    memset(line, ' ', LINE_SIZE - 2);
    OSTicksToCalendarTime(OSGetTime(), &time);

    // Turns "/title/xxxxxxxx/yyyyyyyy/..." into "xxxxxxxx-yyyyyyyy"
    strncpy(titleId, nandGetHomeDir() + 7, 8 + 1 + 8);
    titleId[8] = '-';
    titleId[8 + 1 + 8] = '\0';

    end = snprintf(line, LINE_SIZE, "%d %04d/%02d/%02d %02d:%02d:%02d %s %s", number % LOG_MESSAGES + 1, time.year,
                   time.mon + 1, time.mday, time.hour, time.min, time.sec, titleId, message);
    if (end < LINE_SIZE) {
        line[end] = ' ';
    }
    line[LINE_SIZE - 2] = '\r';
    line[LINE_SIZE - 1] = '\n';
}
