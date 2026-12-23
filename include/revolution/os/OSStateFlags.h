#ifndef REVOLUTION_OS_OSSTATEFLAGS_H
#define REVOLUTION_OS_OSSTATEFLAGS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define OS_DISC_STATE_SAME 1
#define OS_DISC_STATE_CHANGED 2
#define OS_DISC_STATE_ABSENT 3

#define OS_SHUTDOWN_TYPE_SBY 1
#define OS_SHUTDOWN_TYPE_RETURN_TO_MENU 3
#define OS_SHUTDOWN_TYPE_IDLE 5

typedef struct OSStateFlags {
    u32 checksum;
    u8 flags;
    u8 shutdownType;
    u8 discState;
    u8 returnTo;
    u32 reserved[6];
} OSStateFlags;

BOOL __OSWriteStateFlags(const OSStateFlags* flags);
BOOL __OSReadStateFlags(OSStateFlags* flags);

#ifdef __cplusplus
}
#endif

#endif
