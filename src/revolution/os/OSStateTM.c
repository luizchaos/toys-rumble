#include "revolution/hw_regs.h"
#include "revolution/ios.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSStateTM.h"

#define STM_BUFFER_SIZE 32
#define STM_BUFFER_WORDS (STM_BUFFER_SIZE / sizeof(u32))

#define STM_IOCTL_EVENT_HOOK 0x1000
#define STM_IOCTL_HOT_RESET 0x2001
#define STM_IOCTL_SHUTDOWN 0x2003
#define STM_IOCTL_RELEASE_EVENT_HOOK 0x3002
#define STM_IOCTL_VI_DIMMING 0x5001

#define STM_EVENT_POWER 0x800
#define STM_EVENT_RESET 0x20000

#define PI_RESET_SWITCH 0x10000

BOOL VIResetDimmingCount(void);

static u32 StmVdOutBuf[STM_BUFFER_WORDS] __attribute__((aligned(32)));
static u32 StmVdInBuf[STM_BUFFER_WORDS] __attribute__((aligned(32)));
static u32 StmImOutBuf[STM_BUFFER_WORDS] __attribute__((aligned(32)));
static u32 StmImInBuf[STM_BUFFER_WORDS] __attribute__((aligned(32)));
static u32 StmEhOutBuf[STM_BUFFER_WORDS] __attribute__((aligned(32)));
static u32 StmEhInBuf[STM_BUFFER_WORDS] __attribute__((aligned(32)));

static OSStateCallback ResetCallback;
static OSStateCallback PowerCallback;
static BOOL StmVdInUse;
static BOOL StmEhRegistered;
static IOSFd StmEhDesc;
static IOSFd StmImDesc;
static BOOL StmReady;
static BOOL ResetDown;

static void __OSRegisterStateEvent(void);
static IOSError __OSVIDimReplyHandler(IOSError result, void* arg);
static void __OSDefaultResetCallback(void);
static void __OSDefaultPowerCallback(void);
static IOSError __OSStateEventHandler(IOSError result, void* arg);

OSStateCallback OSSetResetCallback(OSStateCallback callback) {
    BOOL level;
    OSStateCallback previous;

    level = OSDisableInterrupts();
    previous = ResetCallback;
    if (callback != NULL) {
        ResetCallback = callback;
    } else {
        ResetCallback = __OSDefaultResetCallback;
    }
    if (!StmEhRegistered) {
        __OSRegisterStateEvent();
    }
    OSRestoreInterrupts(level);

    if (previous == __OSDefaultResetCallback) {
        return NULL;
    }
    return previous;
}

OSStateCallback OSSetPowerCallback(OSStateCallback callback) {
    BOOL level;
    OSStateCallback previous;

    level = OSDisableInterrupts();
    previous = PowerCallback;
    if (callback != NULL) {
        PowerCallback = callback;
    } else {
        PowerCallback = __OSDefaultPowerCallback;
    }
    if (!StmEhRegistered) {
        __OSRegisterStateEvent();
    }
    OSRestoreInterrupts(level);

    if (previous == __OSDefaultPowerCallback) {
        return NULL;
    }
    return previous;
}

BOOL __OSInitSTM(void) {
    PowerCallback = __OSDefaultPowerCallback;
    ResetCallback = __OSDefaultResetCallback;
    ResetDown = FALSE;

    if (StmReady) {
        return TRUE;
    }

    StmVdInUse = FALSE;

    StmImDesc = IOS_Open("/dev/stm/immediate", IOS_OPEN_NONE);
    if (StmImDesc < 0) {
        StmReady = FALSE;
        return FALSE;
    }

    StmEhDesc = IOS_Open("/dev/stm/eventhook", IOS_OPEN_NONE);
    if (StmEhDesc < 0) {
        StmReady = FALSE;
        return FALSE;
    }

    __OSRegisterStateEvent();
    StmReady = TRUE;
    return TRUE;
}

void __OSShutdownToSBY(void) {
    VI_REGS[1] = 0;

    if (!StmReady) {
        OSPanic("OSStateTM.c", 348, "Error: The firmware doesn't support shutdown feature.\n");
    }

    StmImInBuf[0] = 0;
    IOS_Ioctl(StmImDesc, STM_IOCTL_SHUTDOWN, StmImInBuf, STM_BUFFER_SIZE, StmImOutBuf, STM_BUFFER_SIZE);
    OSDisableInterrupts();
    ICFlashInvalidate();
    while (TRUE) {
    }
}

void __OSHotReset(void) {
    VI_REGS[1] = 0;

    if (!StmReady) {
        OSPanic("OSStateTM.c", 412, "Error: The firmware doesn't support reboot feature.\n");
    }

    IOS_Ioctl(StmImDesc, STM_IOCTL_HOT_RESET, StmImInBuf, STM_BUFFER_SIZE, StmImOutBuf, STM_BUFFER_SIZE);
    OSDisableInterrupts();
    ICFlashInvalidate();
    while (TRUE) {
    }
}

s32 __OSSetVIForceDimming(BOOL enable, u32 luma, u32 chroma) {
    BOOL level;
    IOSError result;

    if (!StmReady) {
        return -10;
    }

    level = OSDisableInterrupts();
    if (StmVdInUse) {
        OSRestoreInterrupts(level);
        return 0;
    }
    StmVdInUse = TRUE;
    OSRestoreInterrupts(level);

    StmVdInBuf[0] = chroma | (luma << 3) | (enable << 7);
    StmVdInBuf[1] = 0;
    StmVdInBuf[2] = 0;
    StmVdInBuf[3] = 0;
    StmVdInBuf[4] = 0;
    StmVdInBuf[5] = 0xFFFFFFFF;
    StmVdInBuf[6] = 0xFFFF0000;
    StmVdInBuf[7] = 0;

    result = IOS_IoctlAsync(StmImDesc, STM_IOCTL_VI_DIMMING, StmVdInBuf, STM_BUFFER_SIZE, StmVdOutBuf, STM_BUFFER_SIZE,
                            __OSVIDimReplyHandler, NULL);
    if (result != 0) {
        return result;
    }
    return 1;
}

s32 __OSUnRegisterStateEvent(void) {
    IOSError result;

    if (!StmEhRegistered) {
        return 0;
    }
    if (!StmReady) {
        return -6;
    }

    result = IOS_Ioctl(StmImDesc, STM_IOCTL_RELEASE_EVENT_HOOK, StmImInBuf, STM_BUFFER_SIZE, StmImOutBuf,
                       STM_BUFFER_SIZE);
    if (result == 0) {
        StmEhRegistered = FALSE;
    }
    return result;
}

static void __OSRegisterStateEvent(void) {
    BOOL level;

    level = OSDisableInterrupts();
    if (IOS_IoctlAsync(StmEhDesc, STM_IOCTL_EVENT_HOOK, StmEhInBuf, STM_BUFFER_SIZE, StmEhOutBuf, STM_BUFFER_SIZE,
                       __OSStateEventHandler, NULL) == 0) {
        StmEhRegistered = TRUE;
    } else {
        StmEhRegistered = FALSE;
    }
    OSRestoreInterrupts(level);
}

static IOSError __OSVIDimReplyHandler(IOSError result, void* arg) {
    StmVdInUse = FALSE;
    return 0;
}

static void __OSDefaultResetCallback(void) {}

static void __OSDefaultPowerCallback(void) {}

static BOOL __OSGetResetButtonStateRaw(void) {
    if (!(PI_REGS[0] & PI_RESET_SWITCH)) {
        return TRUE;
    }
    return FALSE;
}

static IOSError __OSStateEventHandler(IOSError result, void* arg) {
    OSStateCallback callback;
    BOOL level;

    if (result != 0) {
        OSPanic("OSStateTM.c", 820, "Error on STM state event handler\n");
    }

    StmEhRegistered = FALSE;

    if (StmEhOutBuf[0] == STM_EVENT_RESET) {
        if (__OSGetResetButtonStateRaw()) {
            level = OSDisableInterrupts();
            ResetDown = TRUE;
            callback = ResetCallback;
            ResetCallback = __OSDefaultResetCallback;
            callback();
            OSRestoreInterrupts(level);
            VIResetDimmingCount();
        }
        __OSRegisterStateEvent();
    }

    if (StmEhOutBuf[0] == STM_EVENT_POWER) {
        level = OSDisableInterrupts();
        callback = PowerCallback;
        PowerCallback = __OSDefaultPowerCallback;
        callback();
        OSRestoreInterrupts(level);
    }
    return 0;
}
