#ifndef REVOLUTION_OS_OSRESET_H
#define REVOLUTION_OS_OSRESET_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define OS_SHUTDOWN_EVENT_FATAL 0
#define OS_SHUTDOWN_EVENT_RESTART 1
#define OS_SHUTDOWN_EVENT_SHUTDOWN 2
#define OS_SHUTDOWN_EVENT_UNKNOWN3 3
#define OS_SHUTDOWN_EVENT_LAUNCH_APP 4
#define OS_SHUTDOWN_EVENT_RETURN_TO_MENU 5
#define OS_SHUTDOWN_EVENT_MENU_LAUNCH 6

typedef BOOL (*OSShutdownFunction)(BOOL final, u32 event);

typedef struct OSShutdownFunctionInfo {
    OSShutdownFunction func;
    u32 priority;
    struct OSShutdownFunctionInfo* next;
    struct OSShutdownFunctionInfo* prev;
} OSShutdownFunctionInfo;

extern BOOL __OSIsReturnToIdle;

void OSRegisterShutdownFunction(OSShutdownFunctionInfo* info);
BOOL __OSCallShutdownFunctions(BOOL final, u32 event);
void __OSShutdownDevices(u32 event);
u8 __OSGetDiscState(u8 previous);
void OSShutdownSystem(void);
void OSRestart(u32 resetCode);
void OSReturnToMenu(void);
void OSReturnToDataManager(void);
void OSReturnToSetting(int page);
void OSLaunchManualViewer(const char* arg);
void __OSReturnToMenuForError(void);
void __OSHotResetForError(void);
u32 OSGetResetCode(void);
void OSResetSystem(int reset, u32 resetCode, BOOL forceMenu);
void OSSetBootDol(u32 dolOffset);

#ifdef __cplusplus
}
#endif

#endif
