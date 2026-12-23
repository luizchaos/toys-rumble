#include "revolution/base/PPCArch.h"
#include "revolution/db.h"
#include "revolution/dvd.h"
#include "revolution/es.h"
#include "revolution/gx.h"
#include "revolution/hw_regs.h"
#include "revolution/os/OSArena.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSException.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSMemory.h"
#include "revolution/os/OSPlayTime.h"
#include "revolution/os/OSReset.h"
#include "revolution/os/OSThread.h"
#include "revolution/os/OSTime.h"
#include "string.h"

#define NO_INLINE __attribute__((never_inline))

#define OSPhysicalToCached(paddr) ((void*)((u32)(paddr) + 0x80000000))
#define OSPhysicalToUncached(paddr) ((void*)((u32)(paddr) + 0xC0000000))
#define OSRoundUp32B(x) (((u32)(x) + 31) & ~31)

#define LOMEM_U8(paddr) (*(u8*)OSPhysicalToCached(paddr))
#define LOMEM_U32(paddr) (*(u32*)OSPhysicalToCached(paddr))
#define LOMEM_PTR(paddr) (*(void**)OSPhysicalToCached(paddr))

#define OS_DVD_DEVICE_CODE (*(volatile u16*)OSPhysicalToCached(0x30E6))
#define OS_HOLLYWOOD_REVISION LOMEM_U32(0x3138)
#define OS_MINIMUM_IOS_VERSION LOMEM_U32(0x3188)

#define DEVICE_CODE_VALID 0x8000

#define OS_IS_RESTART() ((OSGetResetCode() >> 31) != 0)
#define IS_MEM1_REGION(addr) (((u32)(addr) & 0x30000000) == 0x00000000)
#define IS_MEM2_REGION(addr) (((u32)(addr) & 0x30000000) == 0x10000000)

#define OS_RETAIL_MEM2_SIZE 0x4000000
#define OS_CONSOLE_DEVELOPMENT 0x10000000
#define OS_CONSOLE_TDEV 0x20000000
#define OS_CONSOLE_CLASS_MASK 0xF0000000
#define OS_CONSOLE_RVA 0x100

#define FLUSH_SIZE 0x40000
#define DEBUG_MONITOR_FLAG 2
#define EXCEPTION_COUNT 15
#define NOP_INSTRUCTION 0x60000000

typedef struct OSBootInfo {
    DVDDiskID diskId;
    u32 magic;
    u32 version;
    u32 memorySize;
    u32 consoleType;
    void* arenaLo;
    void* arenaHi;
    void* fstLocation;
    u32 fstMaxLength;
} OSBootInfo;

extern u8 __ArenaLo[];
extern u8 __ArenaHi[];
extern u8 _stack_addr[];
extern u32 __PADSpec;

void __OSEVStart(void);
void __OSEVEnd(void);
void __OSEVSetNumber(void);
void __DBVECTOR(void);
void __OSDBINTSTART(void);
void __OSDBINTEND(void);
void __OSDBJUMPSTART(void);
void __OSDBJUMPEND(void);

void EnableMetroTRKInterrupts(void);
void EXIInit(void);
void SIInit(void);
s32 IPCCltInit(void);
void SCInit(void);
u32 SCCheckStatus(void);
void OSFatal(GXColor foreground, GXColor background, const char* msg);
void __OSInitAlarm(void);
void __OSInitAudioSystem(void);
void __OSContextInit(void);
void __OSInitIPCBuffer(void);
void __OSModuleInit(void);
void __OSInitNet(void);
void __OSInitSram(void);
void __OSInitSTM(void);
void __OSInitSystemCall(void);
void __OSStartPlayRecord(void);
void OSDefaultExceptionHandler(__OSException exception, OSContext* context);

static void OSExceptionInit(void);

OSExecParams __OSRebootParams;
static DVDDriveInfo DriveInfo __attribute__((aligned(32)));
static DVDCommandBlock DriveBlock;

OSTime __OSStartTime;
static OSBootInfo* BootInfo;
static u32* BI2DebugFlag;
static u32 BI2DebugFlagHolder;
static char GameNameBuffer[5];
static f64 ZeroF;
static f32 ZeroPS[2];
static __OSExceptionHandler* OSExceptionTable;
static BOOL AreWeInitialized;
__declspec(weak) BOOL __OSIsGcam;
BOOL __OSInNandBoot;
BOOL __OSInIPL;

const char* __OSVersion = "<< RVL_SDK - OS \trelease build: Feb 27 2009 10:04:29 (0x4302_145) >>";

asm void __OSFPRInit(void) {
    nofralloc
    mfmsr r3
    ori r3, r3, 0x2000
    mtmsr r3

    mfspr r3, 0x398
    rlwinm. r3, r3, 3, 31, 31
    beq @clear_doubles

    lis r3, ZeroPS@ha
    addi r3, r3, ZeroPS@l
    psq_l f0, 0(r3), 0, 0
    ps_mr f1, f0
    ps_mr f2, f0
    ps_mr f3, f0
    ps_mr f4, f0
    ps_mr f5, f0
    ps_mr f6, f0
    ps_mr f7, f0
    ps_mr f8, f0
    ps_mr f9, f0
    ps_mr f10, f0
    ps_mr f11, f0
    ps_mr f12, f0
    ps_mr f13, f0
    ps_mr f14, f0
    ps_mr f15, f0
    ps_mr f16, f0
    ps_mr f17, f0
    ps_mr f18, f0
    ps_mr f19, f0
    ps_mr f20, f0
    ps_mr f21, f0
    ps_mr f22, f0
    ps_mr f23, f0
    ps_mr f24, f0
    ps_mr f25, f0
    ps_mr f26, f0
    ps_mr f27, f0
    ps_mr f28, f0
    ps_mr f29, f0
    ps_mr f30, f0
    ps_mr f31, f0

@clear_doubles:
    lfd f0, ZeroF
    fmr f1, f0
    fmr f2, f0
    fmr f3, f0
    fmr f4, f0
    fmr f5, f0
    fmr f6, f0
    fmr f7, f0
    fmr f8, f0
    fmr f9, f0
    fmr f10, f0
    fmr f11, f0
    fmr f12, f0
    fmr f13, f0
    fmr f14, f0
    fmr f15, f0
    fmr f16, f0
    fmr f17, f0
    fmr f18, f0
    fmr f19, f0
    fmr f20, f0
    fmr f21, f0
    fmr f22, f0
    fmr f23, f0
    fmr f24, f0
    fmr f25, f0
    fmr f26, f0
    fmr f27, f0
    fmr f28, f0
    fmr f29, f0
    fmr f30, f0
    fmr f31, f0
    mtfsf 0xFF, f0
    blr
}

void __OSGetIOSRev(OSIOSRev* rev) {
    u32 version = *(u32*)OSPhysicalToUncached(0x3140);
    u32 buildDate = *(u32*)OSPhysicalToUncached(0x3144);

    rev->reserved = version >> 24 & 0xFF;
    rev->major = version >> 16 & 0xFF;
    rev->minor = version >> 8 & 0xFF;
    rev->micro = version & 0xFF;
    rev->month = (buildDate >> 16 & 0xF) + (buildDate >> 20 & 0xF) * 10;
    rev->date = (buildDate >> 8 & 0xF) + (buildDate >> 12 & 0xF) * 10;
    rev->year = (buildDate & 0xF) + (buildDate >> 4 & 0xF) * 10 + 2000;
}

u32 OSGetConsoleType(void) {
    u32 revision;
    u32 mem2Size;

    if (BootInfo == NULL || BootInfo->consoleType == 0) {
        return OS_CONSOLE_DEVELOPMENT | 2;
    }

    revision = OS_HOLLYWOOD_REVISION;
    if (OS_DVD_DEVICE_CODE & DEVICE_CODE_VALID) {
        switch (OS_DVD_DEVICE_CODE & ~DEVICE_CODE_VALID) {
        case 0x002:
        case 0x003:
        case 0x203:
            switch (revision) {
            case 0x00:
                return 0x10;
            case 0x01:
                return 0x11;
            case 0x02:
                return 0x12;
            case 0x10:
                return 0x20;
            case 0x11:
                return 0x21;
            }
            if (revision > 0x11) {
                return 0x21;
            }
        case 0x201:
        case 0x202:
            switch (revision) {
            case 0x00:
                return OS_CONSOLE_DEVELOPMENT | 0x10;
            case 0x01:
                return OS_CONSOLE_DEVELOPMENT | 0x11;
            case 0x02:
                return OS_CONSOLE_DEVELOPMENT | 0x12;
            case 0x10:
                return OS_CONSOLE_DEVELOPMENT | 0x20;
            case 0x11:
                return OS_CONSOLE_DEVELOPMENT | 0x21;
            }
            if (revision > 0x11) {
                return OS_CONSOLE_DEVELOPMENT | 0x21;
            }
        case 0x300:
            return OS_CONSOLE_RVA;
        default:
            break;
        }
    }

    mem2Size = OSGetPhysicalMem2Size();
    switch (revision) {
    case 0x00:
        if (mem2Size == OS_RETAIL_MEM2_SIZE) {
            return 0x10;
        } else {
            return OS_CONSOLE_DEVELOPMENT | 0x10;
        }
    case 0x01:
        if (mem2Size == OS_RETAIL_MEM2_SIZE) {
            return 0x11;
        } else {
            return OS_CONSOLE_DEVELOPMENT | 0x11;
        }
    case 0x02:
        if (mem2Size == OS_RETAIL_MEM2_SIZE) {
            return 0x12;
        } else {
            return OS_CONSOLE_DEVELOPMENT | 0x12;
        }
    case 0x10:
        if (mem2Size == OS_RETAIL_MEM2_SIZE) {
            return 0x20;
        } else {
            return OS_CONSOLE_DEVELOPMENT | 0x20;
        }
    case 0x11:
        if (mem2Size == OS_RETAIL_MEM2_SIZE) {
            return 0x21;
        } else {
            return OS_CONSOLE_DEVELOPMENT | 0x21;
        }
    }
    if (revision > 0x11) {
        if (mem2Size == OS_RETAIL_MEM2_SIZE) {
            return 0x21;
        } else {
            return OS_CONSOLE_DEVELOPMENT | 0x21;
        }
    }
    return BootInfo->consoleType;
}

static void ClearRange(void* start, u32 size) {
    void* tail = size > FLUSH_SIZE ? (void*)((u32)start + size - FLUSH_SIZE) : start;

    DCZeroRange(start, size);
    DCFlushRange(tail, FLUSH_SIZE);
}

static void ClearArena(void) NO_INLINE {
    if (!OS_IS_RESTART()) {
        ClearRange(OSGetArenaLo(), (u32)OSGetArenaHi() - (u32)OSGetArenaLo());
        return;
    }

    if (__OSRebootParams.regionStart == NULL || !IS_MEM1_REGION(__OSRebootParams.regionStart)) {
        ClearRange(OSGetArenaLo(), (u32)OSGetArenaHi() - (u32)OSGetArenaLo());
        return;
    }

    if ((u32)OSGetArenaLo() < (u32)__OSRebootParams.regionStart) {
        if ((u32)OSGetArenaHi() <= (u32)__OSRebootParams.regionStart) {
            ClearRange(OSGetArenaLo(), (u32)OSGetArenaHi() - (u32)OSGetArenaLo());
            return;
        }

        ClearRange(OSGetArenaLo(), (u32)__OSRebootParams.regionStart - (u32)OSGetArenaLo());
        if ((u32)OSGetArenaHi() > (u32)__OSRebootParams.regionEnd) {
            ClearRange(__OSRebootParams.regionEnd, (u32)OSGetArenaHi() - (u32)__OSRebootParams.regionEnd);
        }
    }
}

static void ClearMEM2Arena(void) NO_INLINE {
    if (!OS_IS_RESTART()) {
        ClearRange(OSGetMEM2ArenaLo(), (u32)OSGetMEM2ArenaHi() - (u32)OSGetMEM2ArenaLo());
        return;
    }

    if (__OSRebootParams.regionStart == NULL || !IS_MEM2_REGION(__OSRebootParams.regionStart)) {
        ClearRange(OSGetMEM2ArenaLo(), (u32)OSGetMEM2ArenaHi() - (u32)OSGetMEM2ArenaLo());
        return;
    }

    if ((u32)OSGetMEM2ArenaLo() < (u32)__OSRebootParams.regionStart) {
        if ((u32)OSGetMEM2ArenaHi() <= (u32)__OSRebootParams.regionStart) {
            ClearRange(OSGetMEM2ArenaLo(), (u32)OSGetMEM2ArenaHi() - (u32)OSGetMEM2ArenaLo());
            return;
        }

        ClearRange(OSGetMEM2ArenaLo(), (u32)__OSRebootParams.regionStart - (u32)OSGetMEM2ArenaLo());
        if ((u32)OSGetMEM2ArenaHi() > (u32)__OSRebootParams.regionEnd) {
            ClearRange(__OSRebootParams.regionEnd, (u32)OSGetMEM2ArenaHi() - (u32)__OSRebootParams.regionEnd);
        }
    }
}

static void InquiryCallback(s32 result, DVDCommandBlock* block) {
    switch (block->state) {
    case DVD_STATE_END:
        OS_DVD_DEVICE_CODE = (u16)(DEVICE_CODE_VALID | DriveInfo.deviceCode);
        break;
    default:
        OS_DVD_DEVICE_CODE = 1;
        break;
    }
}

static void ReportOSInfo(void) {
    u32 consoleType;
    u32 memorySize;
    OSIOSRev rev;

    OSReport("\nRevolution OS\n");
    OSReport("Kernel built : %s %s\n", "Feb 27 2009", "10:04:29");
    OSReport("Console Type : ");

    consoleType = OSGetConsoleType();
    switch (consoleType & OS_CONSOLE_CLASS_MASK) {
    case 0:
        switch (consoleType) {
        case 0x11:
            OSReport("Pre-production board 1\n");
            break;
        case 0x12:
            OSReport("Pre-production board 2-1\n");
            break;
        case 0x20:
            OSReport("Pre-production board 2-2\n");
            break;
        case OS_CONSOLE_RVA:
            OSReport("RVA 1\n");
            break;
        default:
            OSReport("Retail %d\n", consoleType);
            break;
        }
        break;
    case OS_CONSOLE_DEVELOPMENT:
        switch (consoleType) {
        case OS_CONSOLE_DEVELOPMENT | 0x21:
            OSReport("NDEV 2.1\n");
            break;
        case OS_CONSOLE_DEVELOPMENT | 0x20:
            OSReport("NDEV 2.0\n");
            break;
        case OS_CONSOLE_DEVELOPMENT | 0x12:
            OSReport("NDEV 1.2\n");
            break;
        case OS_CONSOLE_DEVELOPMENT | 0x11:
            OSReport("NDEV 1.1\n");
            break;
        case OS_CONSOLE_DEVELOPMENT | 0x10:
            OSReport("NDEV 1.0\n");
            break;
        case OS_CONSOLE_DEVELOPMENT | 0x08:
            OSReport("Revolution Emulator\n");
            break;
        default:
            OSReport("Emulation platform (%08x)\n", consoleType);
            break;
        }
        break;
    case OS_CONSOLE_TDEV:
        OSReport("TDEV-based emulation HW%d\n", (consoleType & ~OS_CONSOLE_CLASS_MASK) - 3);
        break;
    default:
        OSReport("%08x\n", consoleType);
        break;
    }

    __OSGetIOSRev(&rev);
    OSReport("Firmware     : %d.%d.%d ", rev.major, rev.minor, rev.micro);
    OSReport("(%d/%d/%d)\n", rev.month, rev.date, rev.year);

    memorySize = OSGetConsoleSimulatedMem1Size() + OSGetConsoleSimulatedMem2Size();
    OSReport("Memory %d MB\n", memorySize / (1024 * 1024));
    OSReport("MEM1 Arena : 0x%x - 0x%x\n", OSGetMEM1ArenaLo(), OSGetMEM1ArenaHi());
    OSReport("MEM2 Arena : 0x%x - 0x%x\n", OSGetMEM2ArenaLo(), OSGetMEM2ArenaHi());
}

static void CheckTargets(void) {
    switch (LOMEM_U8(0x315C)) {
    case 0x80:
        break;
    case 0x81:
        OSReport("OS ERROR: boot program is not for RVL target. Please use correct boot program.\n");
        OSPanic("OS.c", 1153, "Failed to run app");
        break;
    default:
        break;
    }

    switch (LOMEM_U8(0x315D)) {
    case 0x80:
        break;
    case 0x81:
        OSReport("OS ERROR: apploader[D].img is not for RVL target. Please use correct apploader[D].img.\n");
        OSPanic("OS.c", 1171, "Failed to run app");
        break;
    default:
        break;
    }
}

static void CheckFirmware(void) {
    OSIOSRev rev;
    u32 version;
    GXColor background = {0, 0, 255, 0};
    GXColor foreground = {255, 255, 255, 0};

    __OSGetIOSRev(&rev);
    version = rev.major << 16 | rev.minor << 8 | rev.micro;
    if (rev.major != OS_MINIMUM_IOS_VERSION >> 16 ||
        (rev.major == OS_MINIMUM_IOS_VERSION >> 16 && version < OS_MINIMUM_IOS_VERSION)) {
        OSReport("OS ERROR: This firmware is an improper version for this SDK. Please use a correct Firmware.\n");
        OSFatal(foreground, background,
                "\n\nERROR #002\nAn error has occurred.\nPress the Eject Button, remove the\nGame Disc, and turn off the "
                "power to \nthe console. \nPlease read the Wii Operations Manual \nfor further instructions.\n");
        OSPanic("OS.c", 1236, "Failed to run app");
    }
}

static void DisableWriteGatherPipe(void) {
    u32 hid2 = PPCMfhid2();

    hid2 &= ~0x40000000;
    PPCMthid2(hid2);
}

static u8 GetAppType(void) {
    if (__OSInIPL) {
        return OS_APP_TYPE_IPL;
    }
    return LOMEM_U8(0x3184);
}

static void ReportVersion(const char* version) {
    OSReport("%s\n", version);
}

void OSInit(void) {
    void* bi2;
    void* mem1Lo;
    void* mem1Hi;
    void* mem2Lo;
    void* mem2Hi;

    if (AreWeInitialized) {
        return;
    }
    AreWeInitialized = TRUE;

    __OSStartTime = __OSGetSystemTime();
    OSDisableInterrupts();
    __OSGetExecParams(&__OSRebootParams);

    PPCMtmmcr0(0);
    PPCMtmmcr1(0);
    PPCMtpmc1(0);
    PPCMtpmc2(0);
    PPCMtpmc3(0);
    PPCMtpmc4(0);
    PPCMthid4(0x83900000);
    PPCDisableSpeculation();
    PPCSetFpNonIEEEMode();

    BootInfo = (OSBootInfo*)OSPhysicalToCached(0);
    BI2DebugFlag = NULL;
    __DVDLongFileNameFlag = 0;

    bi2 = LOMEM_PTR(0xF4);
    if (bi2) {
        BI2DebugFlag = (u32*)((u32)bi2 + 0xC);
        __PADSpec = *(u32*)((u32)bi2 + 0x24);
        LOMEM_U8(0x30E8) = (u8)*BI2DebugFlag;
        LOMEM_U8(0x30E9) = (u8)__PADSpec;
    } else if (BootInfo->arenaHi) {
        BI2DebugFlagHolder = LOMEM_U8(0x30E8);
        BI2DebugFlag = &BI2DebugFlagHolder;
        __PADSpec = LOMEM_U8(0x30E9);
    }

    __DVDLongFileNameFlag = 1;

    mem1Lo = LOMEM_PTR(0x310C);
    if (!mem1Lo) {
        if (IS_MEM1_REGION(__ArenaLo)) {
            mem1Lo = !BootInfo->arenaLo ? (void*)__ArenaLo : BootInfo->arenaLo;
            if (!BootInfo->arenaLo && BI2DebugFlag && *BI2DebugFlag < DEBUG_MONITOR_FLAG) {
                mem1Lo = (void*)OSRoundUp32B(_stack_addr);
            }
        } else {
            mem1Lo = (void*)0x80004000;
        }
    }
    OSSetMEM1ArenaLo(mem1Lo);

    mem1Hi = LOMEM_PTR(0x3110);
    if (!mem1Hi) {
        mem1Hi = !BootInfo->arenaHi ? (void*)__ArenaHi : BootInfo->arenaHi;
    }
    OSSetMEM1ArenaHi(mem1Hi);

    mem2Lo = LOMEM_PTR(0x3124);
    if (mem2Lo) {
        if (IS_MEM2_REGION(__ArenaLo)) {
            mem2Lo = (void*)__ArenaLo;
            if (BI2DebugFlag && *BI2DebugFlag < DEBUG_MONITOR_FLAG) {
                mem2Lo = (void*)OSRoundUp32B(_stack_addr);
            }
        } else if ((u32)mem2Lo >= 0x90000000 && (u32)mem2Lo < 0x90000800) {
            mem2Lo = (void*)0x90000800;
        }
        OSSetMEM2ArenaLo(mem2Lo);
    }

    mem2Hi = LOMEM_PTR(0x3128);
    if (mem2Hi) {
        OSSetMEM2ArenaHi(mem2Hi);
    }

    __OSInitIPCBuffer();
    OSExceptionInit();
    __OSInitSystemCall();
    __OSInitAlarm();
    __OSModuleInit();
    __OSInterruptInit();
    __OSContextInit();
    __OSCacheInit();
    EXIInit();
    SIInit();
    __OSInitSram();
    __OSThreadInit();
    __OSInitAudioSystem();
    DisableWriteGatherPipe();
    if (!__OSInIPL) {
        __OSInitMemoryProtection();
    }

    ReportOSInfo();
    ReportVersion(__OSVersion);

    if (BI2DebugFlag && *BI2DebugFlag >= DEBUG_MONITOR_FLAG) {
        EnableMetroTRKInterrupts();
    }

    if (!__OSInNandBoot && !__OSInReboot) {
        ClearArena();
        ClearMEM2Arena();
    }

    OSEnableInterrupts();
    IPCCltInit();

    if (!__OSInNandBoot && !__OSInReboot) {
        __OSInitSTM();
        SCInit();
        while (SCCheckStatus() == 1) {
        }
        __OSInitNet();
    }

    if (!__OSInIPL) {
        CheckTargets();
        CheckFirmware();
        DVDInit();
        if (__OSIsGcam) {
            OS_DVD_DEVICE_CODE = (u16)(DEVICE_CODE_VALID | 0x1000);
        } else if (OS_DVD_DEVICE_CODE == 0) {
            DCInvalidateRange(&DriveInfo, sizeof(DriveInfo));
            DVDInquiryAsync(&DriveBlock, &DriveInfo, InquiryCallback);
        }

        if (GetAppType() == OS_APP_TYPE_DVD && !__OSInReboot && !__DVDCheckDevice()) {
            OSReturnToMenu();
        }
    }

    if (!__OSInIPL && !__OSInNandBoot) {
        __OSInitPlayTime();
    }

    if (!__OSInIPL && !__OSInNandBoot && !__OSInReboot) {
        __OSStartPlayRecord();
    }
}

static u32 ExceptionVectors[EXCEPTION_COUNT] = {
    0x0100, 0x0200, 0x0300, 0x0400, 0x0500, 0x0600, 0x0700, 0x0800,
    0x0900, 0x0C00, 0x0D00, 0x0F00, 0x1300, 0x1400, 0x1700,
};

static void OSExceptionInit(void) {
    __OSException exception;
    void* dest;
    u32* setNumber;
    u32 savedInstruction;
    u8* handlerStart;
    u32 handlerSize;

    setNumber = (u32*)__OSEVSetNumber;
    savedInstruction = *setNumber;
    handlerStart = (u8*)__OSEVStart;
    handlerSize = (u32)((u8*)__OSEVEnd - (u8*)__OSEVStart);

    dest = OSPhysicalToCached(0x60);
    if (*(u32*)dest == 0) {
        DBPrintf("Installing OSDBIntegrator\n");
        memcpy(dest, (void*)__OSDBINTSTART, (u32)__OSDBINTEND - (u32)__OSDBINTSTART);
        DCFlushRangeNoSync(dest, (u32)__OSDBINTEND - (u32)__OSDBINTSTART);
        __sync();
        ICInvalidateRange(dest, (u32)__OSDBINTEND - (u32)__OSDBINTSTART);
    }

    for (exception = 0; exception < EXCEPTION_COUNT; exception++) {
        if (BI2DebugFlag != NULL && *BI2DebugFlag >= DEBUG_MONITOR_FLAG && __DBIsExceptionMarked(exception)) {
            DBPrintf(">>> OSINIT: exception %d commandeered by TRK\n", exception);
            continue;
        }

        *setNumber = savedInstruction | exception;
        if (__DBIsExceptionMarked(exception)) {
            DBPrintf(">>> OSINIT: exception %d vectored to debugger\n", exception);
            memcpy((void*)__DBVECTOR, (void*)__OSDBJUMPSTART, (u32)__OSDBJUMPEND - (u32)__OSDBJUMPSTART);
        } else {
            u32* instruction = (u32*)__DBVECTOR;
            int i;

            for (i = 0; i < (u32)__OSDBJUMPEND - (u32)__OSDBJUMPSTART; i += sizeof(u32)) {
                *instruction++ = NOP_INSTRUCTION;
            }
        }

        dest = OSPhysicalToCached(ExceptionVectors[exception]);
        memcpy(dest, handlerStart, handlerSize);
        DCFlushRangeNoSync(dest, handlerSize);
        __sync();
        ICInvalidateRange(dest, handlerSize);
    }

    OSExceptionTable = OSPhysicalToCached(0x3000);
    for (exception = 0; exception < EXCEPTION_COUNT; exception++) {
        __OSSetExceptionHandler(exception, OSDefaultExceptionHandler);
    }

    *setNumber = savedInstruction;
    DBPrintf("Exceptions initialized...\n");
}

static asm void __OSDBIntegrator(void) {
    nofralloc
entry __OSDBINTSTART
    li r5, 0x40
    mflr r3
    stw r3, 0xC(r5)
    lwz r3, 8(r5)
    oris r3, r3, 0x8000
    mtlr r3
    li r3, 0x30
    mtmsr r3
    blr
entry __OSDBINTEND
}

static asm void __OSDBJump(void) {
    nofralloc
entry __OSDBJUMPSTART
    bla 0x60
entry __OSDBJUMPEND
}

__OSExceptionHandler __OSSetExceptionHandler(__OSException exception, __OSExceptionHandler handler) {
    __OSExceptionHandler previous = OSExceptionTable[exception];

    OSExceptionTable[exception] = handler;
    return previous;
}

__OSExceptionHandler __OSGetExceptionHandler(__OSException exception) {
    return OSExceptionTable[exception];
}

static asm void OSExceptionVector(void) {
    nofralloc
entry __OSEVStart
    mtsprg 0, r4
    lwz r4, 0xC0(r0)
    stw r3, OSContext.gpr[3](r4)
    mfsprg r3, 0
    stw r3, OSContext.gpr[4](r4)
    stw r5, OSContext.gpr[5](r4)

    lhz r3, OSContext.state(r4)
    ori r3, r3, 2
    sth r3, OSContext.state(r4)

    mfcr r3
    stw r3, OSContext.cr(r4)
    mflr r3
    stw r3, OSContext.lr(r4)
    mfctr r3
    stw r3, OSContext.ctr(r4)
    mfxer r3
    stw r3, OSContext.xer(r4)
    mfsrr0 r3
    stw r3, OSContext.srr0(r4)
    mfsrr1 r3
    stw r3, OSContext.srr1(r4)
    mr r5, r3

entry __DBVECTOR
    nop
    mfmsr r3
    ori r3, r3, 0x30
    mtsrr1 r3

entry __OSEVSetNumber
    li r3, 0
    lwz r4, 0xD4(r0)
    rlwinm. r5, r5, 0, 30, 30
    bne @recoverable
    lis r5, OSDefaultExceptionHandler@ha
    addi r5, r5, OSDefaultExceptionHandler@l
    mtsrr0 r5
    rfi

@recoverable:
    rlwinm r5, r3, 2, 22, 29
    lwz r5, 0x3000(r5)
    mtsrr0 r5
    rfi
entry __OSEVEnd
    nop
}

asm void OSDefaultExceptionHandler(register __OSException exception, register OSContext* context) {
    nofralloc
    stw r0, OSContext.gpr[0](context)
    stw r1, OSContext.gpr[1](context)
    stw r2, OSContext.gpr[2](context)
    stmw r6, OSContext.gpr[6](context)
    mfspr r0, GQR1
    stw r0, OSContext.gqr[1](context)
    mfspr r0, GQR2
    stw r0, OSContext.gqr[2](context)
    mfspr r0, GQR3
    stw r0, OSContext.gqr[3](context)
    mfspr r0, GQR4
    stw r0, OSContext.gqr[4](context)
    mfspr r0, GQR5
    stw r0, OSContext.gqr[5](context)
    mfspr r0, GQR6
    stw r0, OSContext.gqr[6](context)
    mfspr r0, GQR7
    stw r0, OSContext.gqr[7](context)
    mfdsisr r5
    mfdar r6
    stwu r1, -8(r1)
    b __OSUnhandledException
}

void __OSPSInit(void) {
    PPCMthid2(PPCMfhid2() | 0xA0000000);
    ICFlashInvalidate();
    __sync();
    asm {
        li r3, 0
        mtspr GQR0, r3
        mtspr GQR1, r3
        mtspr GQR2, r3
        mtspr GQR3, r3
        mtspr GQR4, r3
        mtspr GQR5, r3
        mtspr GQR6, r3
        mtspr GQR7, r3
    }
}

u32 __OSGetDIConfig(void) {
    return DI_REGS[9] & 0xFF;
}

void OSRegisterVersion(const char* version) {
    ReportVersion(version);
}

static const char* AppGameNameForSysMenu = "HAEA";

const char* OSGetAppGamename(void) {
    const char* name = (const char*)OSPhysicalToCached(0x3194);

    if (__OSInIPL) {
        name = AppGameNameForSysMenu;
    } else if (*name < '0' || ('9' < *name && *name < 'A') || 'Z' < *name) {
        name = (const char*)OSPhysicalToCached(0x3180);
    }

    GameNameBuffer[0] = *name++;
    GameNameBuffer[1] = *name++;
    GameNameBuffer[2] = *name++;
    GameNameBuffer[3] = *name;
    GameNameBuffer[4] = '\0';
    return GameNameBuffer;
}

u8 OSGetAppType(void) {
    return GetAppType();
}
