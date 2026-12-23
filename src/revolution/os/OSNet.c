#include "revolution/ios.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSReset.h"
#include "revolution/os/OSThread.h"
#include "revolution/os/OSTime.h"

#define NWC24_OK 0
#define NWC24_ERR_FAILED -1
#define NWC24_ERR_INVALID -3
#define NWC24_ERR_BUSY -29
#define NWC24_ERR_IPC -42
#define NWC24_FD_NONE -1

#define IOS_ERROR_BUSY -6

#define KD_IOCTL_SUSPEND 1
#define KD_IOCTL_SET_RTC 23
#define KD_IOCTL_SHUTDOWN 40

#define KD_BUFFER_SIZE 32
#define KD_BUFFER_WORDS (KD_BUFFER_SIZE / sizeof(u32))

#define NO_INLINE __attribute__((never_inline))

#define SHUTDOWN_PRIORITY 110
#define SHUTDOWN_RETRIES 5

typedef s32 NWC24Err;

typedef struct OSIOSRev {
    u8 reserved;
    u8 major;
    u8 minor;
    u8 micro;
    u8 month;
    u8 date;
    u16 year;
} OSIOSRev;

extern BOOL __OSInIPL;

void __OSGetIOSRev(OSIOSRev* rev);
u32 SCCheckStatus(void);
u32 SCGetCounterBias(void);

NWC24Err NWC24iPrepareShutdown(void) NO_INLINE;
NWC24Err NWC24iSynchronizeRtcCounter(BOOL forceSave) NO_INLINE;
NWC24Err NWC24SuspendScheduler(void) NO_INLINE;
static NWC24Err NWC24iRequestShutdown(u32 event, NWC24Err* result) NO_INLINE;
static BOOL NWC24Shutdown_(BOOL final, u32 event);
static NWC24Err NWC24iSetRtcCounter_(u32 counter, u32 flags) NO_INLINE;
static IOSError CallbackAsyncIpc(IOSError result, void* arg);

static u32 nwc24RtcResult[KD_BUFFER_WORDS] __attribute__((aligned(32)));
static u32 nwc24RtcBuffer[KD_BUFFER_WORDS] __attribute__((aligned(32)));
static u32 nwc24ShtResult[KD_BUFFER_WORDS] __attribute__((aligned(32)));
static u32 nwc24ShtBuffer[KD_BUFFER_WORDS] __attribute__((aligned(32)));
static u32 nwc24ScdResult[KD_BUFFER_WORDS] __attribute__((aligned(32)));
static OSShutdownFunctionInfo ShutdownFuncInfo;

static NWC24Err nwc24ShutdownResult;
static BOOL nwc24ShuttingDown;
static BOOL NWC24iIsRequestPending;
static s32 nwc24ShtRetryRest;

static IOSFd nwc24ShtFd = NWC24_FD_NONE;

void __OSInitNet(void) {
    OSIOSRev rev;
    NWC24Err err;

    __OSGetIOSRev(&rev);
    if (rev.major <= 4 || rev.major == 9) {
        return;
    }

    err = NWC24iPrepareShutdown();
    if (err != NWC24_OK) {
        if (err < 0) {
            OSReport("Failed to register network shutdown function. %d\n", err);
        }
        err = NWC24SuspendScheduler();
        if (err < 0) {
            OSReport("Failed to suspend the WiiConnect24 scheduler. %d\n", err);
        }
    }

    if (!__OSInIPL) {
        err = NWC24iSynchronizeRtcCounter(FALSE);
        if (err != NWC24_OK) {
            OSReport("Failed to synchronize time with network resource managers. %d\n", err);
        }
    }
}

static NWC24Err CheckCallingStatus(const char* caller) {
    if (OSGetCurrentThread() == NULL) {
        return NWC24_ERR_FAILED;
    }
    return NWC24_OK;
}

static NWC24Err GetOpenResult(IOSFd fd) {
    if (fd < 0) {
        if (fd == IOS_ERROR_BUSY) {
            return NWC24_ERR_BUSY;
        }
        return NWC24_ERR_IPC;
    }
    return NWC24_OK;
}

static NWC24Err OpenDevice(IOSFd* fd, const char* path, u32 mode) {
    if (fd == NULL) {
        return NWC24_ERR_INVALID;
    }
    *fd = IOS_Open(path, mode);
    return GetOpenResult(*fd);
}

static NWC24Err CloseDevice(IOSFd fd) {
    if (IOS_Close(fd) < 0) {
        return NWC24_ERR_IPC;
    }
    return NWC24_OK;
}

static NWC24Err IoctlDevice(IOSFd fd, s32 command, void* in, u32 inSize, void* out, u32 outSize) {
    if (IOS_Ioctl(fd, command, in, inSize, out, outSize) < 0) {
        return NWC24_ERR_IPC;
    }
    return NWC24_OK;
}

NWC24Err NWC24iPrepareShutdown(void) {
    static char functionName[] = "NWC24iPrepareShutdown";
    NWC24Err err = NWC24_OK;

    ShutdownFuncInfo.func = NWC24Shutdown_;
    ShutdownFuncInfo.priority = SHUTDOWN_PRIORITY;
    OSRegisterShutdownFunction(&ShutdownFuncInfo);

    if (nwc24ShtFd < 0) {
        err = OpenDevice(&nwc24ShtFd, "/dev/net/kd/request", IOS_OPEN_READ);
    }
    nwc24ShtRetryRest = SHUTDOWN_RETRIES;

    if (err == NWC24_OK) {
        err = TRUE;
    }
    return err;
}

static NWC24Err GetRtcCounter(u32* counter) {
    u32 bias;
    u32 status;

    do {
        status = SCCheckStatus();
        if (status == 2) {
            return NWC24_ERR_FAILED;
        }
    } while (status != 0);

    bias = SCGetCounterBias();
    *counter = OSTicksToSeconds(OSGetTime()) - bias;
    return NWC24_OK;
}

NWC24Err NWC24iSynchronizeRtcCounter(BOOL forceSave) {
    u32 counter;
    NWC24Err err;

    err = GetRtcCounter(&counter);
    if (err != NWC24_OK) {
        return err;
    }
    return NWC24iSetRtcCounter_(counter, forceSave ? 1 : 0);
}

NWC24Err NWC24SuspendScheduler(void) {
    static char functionName[] = "NWC24SuspendScheduler";
    static char resumeFunctionName[] = "NWC24ResumeScheduler";
    NWC24Err err;
    IOSFd fd;
    NWC24Err closeErr;

    err = CheckCallingStatus(functionName);
    if (err < 0) {
        return err;
    }

    fd = IOS_Open("/dev/net/kd/request", IOS_OPEN_NONE);
    err = GetOpenResult(fd);
    if (err >= 0) {
        err = IoctlDevice(fd, KD_IOCTL_SUSPEND, NULL, 0, nwc24ScdResult, KD_BUFFER_SIZE);
        if (err >= 0) {
            err = nwc24ScdResult[0];
        }
        closeErr = CloseDevice(fd);
        if (closeErr < 0) {
            err = closeErr;
        }
    }
    return err;
}

static NWC24Err NWC24iRequestShutdown(u32 event, NWC24Err* result) {
    static char functionName[] = "NWC24iRequestShutdown";

    nwc24ShtBuffer[0] = event;
    if (IOS_IoctlAsync(nwc24ShtFd, KD_IOCTL_SHUTDOWN, nwc24ShtBuffer, KD_BUFFER_SIZE, nwc24ShtResult, KD_BUFFER_SIZE,
                       CallbackAsyncIpc, result) < 0) {
        return NWC24_ERR_IPC;
    }
    NWC24iIsRequestPending = TRUE;
    return NWC24_OK;
}

static BOOL NWC24Shutdown_(BOOL final, u32 event) {
    if (final) {
        return TRUE;
    }

    if (nwc24ShuttingDown) {
        if (NWC24iIsRequestPending) {
            return FALSE;
        }
        if (nwc24ShutdownResult >= 0) {
            return TRUE;
        }
        if (nwc24ShtRetryRest > 0) {
            nwc24ShuttingDown = FALSE;
            nwc24ShtRetryRest--;
        } else {
            OSReport("NWC24Shutdown_: Give up!\n");
            return TRUE;
        }
    } else if (NWC24iRequestShutdown(event, &nwc24ShutdownResult) >= 0) {
        nwc24ShuttingDown = TRUE;
    }
    return FALSE;
}

static NWC24Err NWC24iSetRtcCounter_(u32 counter, u32 flags) {
    static char functionName[] = "NWC24iSetRtcCounter_";
    NWC24Err err;
    IOSFd fd;
    NWC24Err closeErr;

    err = CheckCallingStatus(functionName);
    if (err < 0) {
        return err;
    }

    fd = IOS_Open("/dev/net/kd/time", IOS_OPEN_NONE);
    err = GetOpenResult(fd);
    if (err >= 0) {
        nwc24RtcBuffer[0] = counter;
        nwc24RtcBuffer[1] = flags;
        err = IoctlDevice(fd, KD_IOCTL_SET_RTC, nwc24RtcBuffer, KD_BUFFER_SIZE, nwc24RtcResult, KD_BUFFER_SIZE);
        if (err >= 0) {
            err = nwc24RtcResult[0];
        }
        closeErr = CloseDevice(fd);
        if (err >= 0) {
            err = closeErr;
        }
    }
    return err;
}

static IOSError CallbackAsyncIpc(IOSError result, void* arg) {
    if (arg != NULL) {
        *(NWC24Err*)arg = result;
    }
    NWC24iIsRequestPending = FALSE;
    return 0;
}
