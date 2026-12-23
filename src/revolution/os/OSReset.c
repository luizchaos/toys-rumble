#include "revolution/hw_regs.h"
#include "revolution/os/OSArena.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSReset.h"
#include "revolution/os/OSRtc.h"
#include "revolution/os/OSStateFlags.h"
#include "revolution/os/OSStateTM.h"
#include "revolution/os/OSThread.h"
#include "string.h"

#define OS_ACTIVE_THREADS (*(OSThreadQueue*)0x800000DC)

#define OS_APP_TYPE_DISC 0x80
#define OS_APP_TYPE_CHANNEL 0x81

#define OS_RETURN_TO_MENU 0
#define OS_RETURN_TO_DATA_MANAGER 1

#define DVD_COVER_CLOSED 2
#define SC_STATUS_BUSY 1

#define TICKET_VIEW_SIZE 0xE0

typedef struct SCIdleModeInfo {
    u8 wc24;
    u8 slotLight;
} SCIdleModeInfo;

typedef struct OSIOSRev {
    u8 reserved;
    u8 major;
    u8 minor;
    u8 micro;
    u8 month;
    u8 date;
    u16 year;
} OSIOSRev;

typedef struct OSShutdownFunctionQueue {
    OSShutdownFunctionInfo* head;
    OSShutdownFunctionInfo* tail;
} OSShutdownFunctionQueue;

typedef struct OSRebootParams {
    BOOL valid;
    u32 restartCode;
    u32 launchCode;
    void* regionStart;
    void* regionEnd;
    BOOL argsUseDefault;
    void* argsAddr;
} OSRebootParams;

extern OSRebootParams __OSRebootParams;
extern BOOL __OSInNandBoot;
extern BOOL __OSInReboot;

void SCInit(void);
u32 SCCheckStatus(void);
BOOL SCGetIdleMode(SCIdleModeInfo* info);
void __OSStopPlayRecord(void);
void __OSStopAudioSystem(void);
void __DVDPrepareReset(void);
u32 __DVDGetCoverStatus(void);
BOOL __PADDisableRecalibration(BOOL disable);
void __OSGetIOSRev(OSIOSRev* rev);
void __OSLaunchMenu(void);
void __OSRelaunchTitle(u32 resetCode);
void __OSReturnToMenul(BOOL settings, const char* arg, ...);
void __OSReboot(u32 resetCode, u32 dolOffset);
u8 OSGetAppType(void);
void __VISetRGBModeImm(void);
s32 ESP_InitLib(void);
s32 ESP_DiGetTicketView(const void* ticket, void* view);
BOOL OSPlayTimeIsLimited(void);
s32 __OSGetPlayTime(void* view, u32* type, u32* remaining);
void __OSWriteExpiredFlagIfSet(void);

static OSShutdownFunctionQueue ShutdownFunctionQueue;
BOOL __OSIsReturnToIdle;
static u32 bootThisDol;

void OSRegisterShutdownFunction(OSShutdownFunctionInfo* info) {
    OSShutdownFunctionInfo* next;
    OSShutdownFunctionInfo* prev;

    for (next = ShutdownFunctionQueue.head; next != NULL && next->priority <= info->priority; next = next->next) {
    }

    if (next == NULL) {
        prev = ShutdownFunctionQueue.tail;
        if (prev == NULL) {
            ShutdownFunctionQueue.head = info;
        } else {
            prev->next = info;
        }
        info->prev = prev;
        info->next = NULL;
        ShutdownFunctionQueue.tail = info;
        return;
    }

    info->next = next;
    prev = next->prev;
    next->prev = info;
    info->prev = prev;
    if (prev == NULL) {
        ShutdownFunctionQueue.head = info;
    } else {
        prev->next = info;
    }
}

BOOL __OSCallShutdownFunctions(BOOL final, u32 event) {
    OSShutdownFunctionInfo* info;
    BOOL err;
    u32 priority;

    priority = 0;
    err = FALSE;
    for (info = ShutdownFunctionQueue.head; info != NULL; info = info->next) {
        if (err && priority != info->priority) {
            break;
        }
        err |= !info->func(final, event);
        priority = info->priority;
    }
    err |= !__OSSyncSram();

    return !err;
}

static void KillThreads(void) {
    OSThread* thread;
    OSThread* next;

    for (thread = OS_ACTIVE_THREADS.head; thread != NULL; thread = next) {
        next = thread->linkActive.next;
        switch (thread->state) {
        case OS_THREAD_STATE_READY:
        case OS_THREAD_STATE_WAITING:
            OSCancelThread(thread);
            break;
        }
    }
}

void __OSShutdownDevices(u32 event) {
    BOOL disabled;
    BOOL keepRecalibration;

    switch (event) {
    case OS_SHUTDOWN_EVENT_FATAL:
    case OS_SHUTDOWN_EVENT_RETURN_TO_MENU:
    case OS_SHUTDOWN_EVENT_MENU_LAUNCH:
        keepRecalibration = FALSE;
        break;
    default:
        keepRecalibration = TRUE;
        break;
    }

    __OSStopAudioSystem();

    if (!keepRecalibration) {
        disabled = __PADDisableRecalibration(TRUE);
    }

    while (!__OSCallShutdownFunctions(FALSE, event)) {
    }
    while (!__OSSyncSram()) {
    }

    OSDisableInterrupts();
    __OSCallShutdownFunctions(TRUE, event);
    LCDisable();

    if (!keepRecalibration) {
        __PADDisableRecalibration(disabled);
    }

    KillThreads();
}

u8 __OSGetDiscState(u8 previous) {
    u32 flags;

    if (__DVDGetCoverStatus() != DVD_COVER_CLOSED) {
        return OS_DISC_STATE_ABSENT;
    }
    if (previous == OS_DISC_STATE_SAME && __OSGetRTCFlags(&flags) && flags == 0) {
        return OS_DISC_STATE_SAME;
    }
    return OS_DISC_STATE_CHANGED;
}

void OSShutdownSystem(void) {
    OSStateFlags flags;
    OSIOSRev rev;
    SCIdleModeInfo idle;

    memset(&idle, 0, sizeof(idle));
    SCInit();
    while (SCCheckStatus() == SC_STATUS_BUSY) {
    }
    SCGetIdleMode(&idle);

    __OSStopPlayRecord();
    __OSUnRegisterStateEvent();
    __DVDPrepareReset();
    __OSReadStateFlags(&flags);
    flags.discState = __OSGetDiscState(flags.discState);
    if (idle.wc24 == TRUE) {
        flags.shutdownType = OS_SHUTDOWN_TYPE_IDLE;
    } else {
        flags.shutdownType = OS_SHUTDOWN_TYPE_SBY;
    }
    __OSClearRTCFlags();
    __OSWriteStateFlags(&flags);
    __OSGetIOSRev(&rev);

    if (idle.wc24 == TRUE) {
        __OSIsReturnToIdle = TRUE;
        OSDisableScheduler();
        __OSShutdownDevices(OS_SHUTDOWN_EVENT_RETURN_TO_MENU);
        OSEnableScheduler();
        __OSLaunchMenu();
    } else {
        OSDisableScheduler();
        __OSShutdownDevices(OS_SHUTDOWN_EVENT_SHUTDOWN);
        __OSShutdownToSBY();
    }
}

void OSRestart(u32 resetCode) {
    u8 appType = OSGetAppType();

    __OSStopPlayRecord();
    __OSUnRegisterStateEvent();

    if (appType == OS_APP_TYPE_CHANNEL) {
        OSDisableScheduler();
        __OSShutdownDevices(OS_SHUTDOWN_EVENT_LAUNCH_APP);
        OSEnableScheduler();
        __OSRelaunchTitle(resetCode);
    } else if (appType == OS_APP_TYPE_DISC) {
        OSDisableScheduler();
        __OSShutdownDevices(OS_SHUTDOWN_EVENT_LAUNCH_APP);
        OSEnableScheduler();
        __OSReboot(resetCode, bootThisDol);
    }

    OSDisableScheduler();
    __OSShutdownDevices(OS_SHUTDOWN_EVENT_RESTART);
    __OSHotResetForError();
}

static void __OSReturnToMenu(u8 returnTo) {
    OSStateFlags flags;
    void* view;
    u32 type;
    u32 remaining;

    __OSStopPlayRecord();
    __OSUnRegisterStateEvent();
    __DVDPrepareReset();
    __OSReadStateFlags(&flags);
    flags.discState = __OSGetDiscState(flags.discState);
    flags.shutdownType = OS_SHUTDOWN_TYPE_RETURN_TO_MENU;
    flags.returnTo = returnTo;
    __OSClearRTCFlags();
    __OSWriteStateFlags(&flags);

    OSSetArenaLo((void*)0x81280000);
    OSSetArenaHi((void*)0x812F0000);

    if (ESP_InitLib() != 0) {
        __OSReturnToMenuForError();
    }

    view = OSAllocFromMEM1ArenaLo(TICKET_VIEW_SIZE, 32);
    if (view == NULL) {
        __OSReturnToMenuForError();
    }

    memset(view, 0, TICKET_VIEW_SIZE);
    if (ESP_DiGetTicketView(NULL, view) == 0 && OSPlayTimeIsLimited()) {
        type = 0;
        remaining = 0xFFFFFFFF;
        __OSGetPlayTime(view, &type, &remaining);
        if (remaining == 0) {
            __OSWriteExpiredFlagIfSet();
        }
    }

    OSDisableScheduler();
    __OSShutdownDevices(OS_SHUTDOWN_EVENT_RETURN_TO_MENU);
    OSEnableScheduler();
    __OSLaunchMenu();
    OSDisableScheduler();
    __VISetRGBModeImm();
    __OSHotResetForError();
}

void OSReturnToMenu(void) {
    __OSReturnToMenu(OS_RETURN_TO_MENU);
    OSPanic("OSReset.c", 895, "OSReturnToMenu(): Falied to boot system menu.\n");
}

void OSReturnToDataManager(void) {
    __OSReturnToMenu(OS_RETURN_TO_DATA_MANAGER);
    OSPanic("OSReset.c", 913, "OSReturnToDataManager(): Falied to boot system menu.\n");
}

void OSReturnToSetting(int page) {
    const char* path;

    switch (page) {
    case 1:
        path = "Calendar/Calendar_index.html";
        break;
    case 2:
        path = "Display/Display_index.html";
        break;
    case 3:
        path = "Sound/Sound_index.html";
        break;
    case 4:
        path = "Parental_Control/Parental_Control_index.html";
        break;
    case 5:
        path = "Internet/Internet_index.html";
        break;
    case 6:
        path = "WiiConnect24/Wiiconnect24_index.html";
        break;
    case 7:
        path = "Update/Update_index.html";
        break;
    default:
        OSReport("OSReturnToSetting(): You can't specify %d.  \n", page);
        OSPanic("OSReset.c", 971, "");
        break;
    }

    __OSReturnToMenul(TRUE, path, NULL);
}

void __OSReturnToMenuForError(void) {
    OSStateFlags flags;

    __OSReadStateFlags(&flags);
    flags.discState = OS_DISC_STATE_CHANGED;
    flags.shutdownType = OS_SHUTDOWN_TYPE_RETURN_TO_MENU;
    __OSClearRTCFlags();
    __OSWriteStateFlags(&flags);
    __OSLaunchMenu();
    OSDisableScheduler();
    __VISetRGBModeImm();
    __OSHotResetForError();
    OSPanic("OSReset.c", 1010, "__OSReturnToMenu(): Falied to boot system menu.\n");
}

void __OSHotResetForError(void) {
    if (__OSInNandBoot || __OSInReboot) {
        __OSInitSTM();
    }
    __OSHotReset();
    OSPanic("OSReset.c", 1034, "__OSHotReset(): Falied to reset system.\n");
}

u32 OSGetResetCode(void) {
    if (__OSRebootParams.valid) {
        return 0x80000000 | __OSRebootParams.restartCode;
    }
    return (PI_REGS[9] & ~7) >> 3;
}

void OSResetSystem(int reset, u32 resetCode, BOOL forceMenu) {
    OSPanic("OSReset.c", 1185, "OSResetSystem() is obsoleted. It doesn't work any longer.\n");
}

void OSSetBootDol(u32 dolOffset) {
    OSPanic("OSReset.c", 1203, "OSSetBootDol() is obsoleted. It doesn't work any longer.\n");
}
