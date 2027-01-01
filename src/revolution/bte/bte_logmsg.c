#include "revolution/bte_internal.h"
#include "revolution/os.h"
#include <stdarg.h>
#include <stdio.h>

extern volatile u8 gBtHasNoLog;

void LogMsg(u32 mask, const char* format, ...) {
    static char sText[2000] __attribute__((aligned(32)));
    va_list args;
    va_start(args, format);
    vsprintf(sText, format, args);
    sprintf(sText, "%s\n", sText);
    OSReport(sText);
}

void LogMsg_0(u32 mask, const char* format) {
    if (gBtHasNoLog == FALSE) {
        LogMsg(mask, format);
    }
}

void LogMsg_1(u32 mask, const char* format, u32 a) {
    if (gBtHasNoLog == FALSE) {
        LogMsg(mask, format, a);
    }
}

void LogMsg_2(u32 mask, const char* format, u32 a, u32 b) {
    if (gBtHasNoLog == FALSE) {
        LogMsg(mask, format, a, b);
    }
}

void LogMsg_3(u32 mask, const char* format, u32 a, u32 b, u32 c) {
    if (gBtHasNoLog == FALSE) {
        LogMsg(mask, format, a, b, c);
    }
}

void LogMsg_4(u32 mask, const char* format, u32 a, u32 b, u32 c, u32 d) {
    if (gBtHasNoLog == FALSE) {
        LogMsg(mask, format, a, b, c, d);
    }
}

void LogMsg_5(u32 mask, const char* format, u32 a, u32 b, u32 c, u32 d, u32 e) {
    if (gBtHasNoLog == FALSE) {
        LogMsg(mask, format, a, b, c, d, e);
    }
}

void LogMsg_6(u32 mask, const char* format, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f) {
    if (gBtHasNoLog == FALSE) {
        LogMsg(mask, format, a, b, c, d, e, f);
    }
}
