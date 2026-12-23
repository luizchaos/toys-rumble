#ifndef REVOLUTION_OS_OSPLAYTIME_H
#define REVOLUTION_OS_OSPLAYTIME_H

#include "revolution/es.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum OSPlayTimeType {
    LIMIT_NONE = 0,
    LIMIT_DURATION = 1,
    LIMIT_LAUNCH_COUNT = 4,
    LIMIT_UNKNOWN = 9
} OSPlayTimeType;

s32 __OSGetPlayTime(ESTicketView* view, OSPlayTimeType* type, u32* remaining);
void __OSInitPlayTime(void);
BOOL OSPlayTimeIsLimited(void);
void __OSWriteExpiredFlag(void);
void __OSWriteExpiredFlagIfSet(void);

#ifdef __cplusplus
}
#endif

#endif
