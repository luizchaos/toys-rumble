#include "revolution/dvd.h"
#include "revolution/es.h"
#include "revolution/nand.h"
#include "revolution/os/OSArena.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSPlayTime.h"
#include "revolution/os/OSReset.h"
#include "revolution/os/OSStateFlags.h"
#include "revolution/os/OSStateTM.h"
#include "revolution/os/OSThread.h"
#include "stdarg.h"
#include "string.h"

#define OSRoundUp32B(x) (((u32)(x) + 31) & ~31)

#define TITLE_ID_LO(id) ((u32)((u64)(id) & 0xFFFFFFFF))
#define TITLE_ID_HI(id) ((u32)(((u64)(id) >> 32) & 0xFFFFFFFF))

#define TITLE_ID_SYSTEM_MENU 0x0000000100000002ULL
#define TITLE_ID_DEFAULT_IOS 0x0000000100000003ULL
#define TITLE_ID_SHOP 0x0001000248414241ULL
#define TITLE_ID_SHOP_KOREA 0x000100024841424BULL
#define TITLE_ID_SHOP_CHINA 0x0001000248414243ULL

#define LAUNCH_ARENA_LO 0x81280000
#define LAUNCH_ARENA_HI 0x812F0000

#define ARGS_SIZE 0x2000
#define ARGS_OFFSET_FIELD 8

#define NANDBOOT_RETURN_RELAUNCH 1
#define NANDBOOT_RETURN_TITLE 2
#define NANDBOOT_RETURN_MENU 4

#define SHUTDOWN_TYPE_LAUNCH 3
#define RETURN_TO_MENU_LAUNCH 2

#define SC_REGION_JAPAN 0
#define SC_REGION_AMERICA 1
#define SC_REGION_EUROPE 2
#define SC_REGION_ALL 3
#define SC_REGION_KOREA 4
#define SC_REGION_CHINA 5

#define SYSTEM_GROUP_ID 2
#define CONSOLE_CLASS_MASK 0xF0000000
#define CONSOLE_CLASS_DEVELOPMENT 0x10000000

typedef struct OSNandbootInfo {
    u32 checksum;
    u32 argsOffset;
    u8 reserved[2];
    u8 lastAppType;
    u8 returnType;
    u32 launchCode;
    u32 padding[2];
    u64 lastTitleId;
    u8 args[0x1000];
} OSNandbootInfo;

int sprintf(char* str, const char* format, ...);

DVDDiskID* DVDGetCurrentDiskID(void);
u32 __DVDGetCoverStatus(void);
void __DVDResetWithNoSpinup(void);

s8 SCGetProductGameRegion(void);
s8 SCGetProductArea(void);

BOOL __OSCreateNandbootInfo(void);
BOOL __OSWriteNandbootInfo(OSNandbootInfo* info);

BOOL OSLaunchNoReturnFlag;

static BOOL PackArgs(void* addr, s32 argc, char* argv[]) {
    s32 count;
    char* base;
    char* arg;
    char* next;
    char** list;
    u32 i;

    base = (char*)addr;
    memset(base, 0, ARGS_SIZE);

    if (argc == 0) {
        *(u32*)&base[ARGS_OFFSET_FIELD] = 0;
    } else {
        count = argc;
        next = base + ARGS_SIZE;
        while (--argc >= 0) {
            arg = argv[argc];
            next -= strlen(arg) + 1;
            strcpy(next, arg);
            argv[argc] = (char*)(next - base);
        }

        list = (char**)(base + ((next - base) & ~3));
        list -= count + 1;
        for (i = 0; i < count + 1; i++) {
            list[i] = argv[i];
        }

        *(s32*)(list - 1) = count;
        *(u32*)&base[ARGS_OFFSET_FIELD] = (u32)((char*)(list - 1) - base);
    }
    return TRUE;
}

static BOOL __OSCheckTmdCountryCode(ESTmdView* tmd) {
    u32 region = 0;

    region = *(u32*)tmd->region;
    if (region == SC_REGION_ALL) {
        return TRUE;
    } else {
        return region == SCGetProductGameRegion() ? TRUE : FALSE;
    }
    return FALSE;
}

static BOOL __OSCheckTmdDriveSpinFlag(ESTmdView* tmd) {
    u8 flags = 0;

    flags = tmd->driveFlags;
    if (flags & 1) {
        return TRUE;
    } else {
        return FALSE;
    }
    return FALSE;
}

BOOL __OSCheckCompanyCode(u64 titleId, BOOL isDiscApp) {
    NANDStatus status;
    char homePath[65];
    char dataPath[65];
    u16 currentGroup;
    u16 launchedGroup;
    s32 result = 0;

    result = NANDGetHomeDir(homePath);
    if (result != NAND_RESULT_OK) {
        return FALSE;
    }

    result = NANDGetStatus(homePath, &status);
    if (result != NAND_RESULT_OK) {
        return FALSE;
    }

    currentGroup = status.groupId;
    if (currentGroup == SYSTEM_GROUP_ID) {
        if (OSGetAppType() == OS_APP_TYPE_DVD) {
            if ((OSGetConsoleType() & CONSOLE_CLASS_MASK) == CONSOLE_CLASS_DEVELOPMENT) {
                DVDDiskID* diskId = DVDGetCurrentDiskID();

                currentGroup = *(u16*)diskId->company;
            }
        }
    }

    if (isDiscApp) {
        DVDDiskID* diskId = DVDGetCurrentDiskID();

        launchedGroup = *(u16*)diskId->company;
    } else {
        sprintf(dataPath, "/title/%08x/%08x/data", TITLE_ID_HI(titleId), TITLE_ID_LO(titleId));
        result = NANDGetStatus(dataPath, &status);
        if (result != NAND_RESULT_OK) {
            return FALSE;
        }
        launchedGroup = status.groupId;
    }
    return currentGroup == launchedGroup ? TRUE : FALSE;
}

BOOL __OSCheckTmdSysVersion(ESTmdView* tmd) {
    u64 systemVersion = TITLE_ID_DEFAULT_IOS;
    char path[65] __attribute__((aligned(32)));
    s32 result = 0;
    u32 ticketCount = 0;
    u32 blockCount = 0;
    u32 inodeCount = 0;

    systemVersion = *(u64*)tmd->systemVersion;
    result = ESP_GetTicketViews(systemVersion, NULL, &ticketCount);
    if (result != ES_ERR_OK || ticketCount != 1) {
        return FALSE;
    }

    sprintf(path, "/title/%08x/%08x/content", TITLE_ID_HI(systemVersion), TITLE_ID_LO(systemVersion));
    result = NANDSecretGetUsage(path, &blockCount, &inodeCount);
    if (result != NAND_RESULT_OK || inodeCount <= 2) {
        return FALSE;
    }
    return TRUE;
}

s32 __OSGetValidTicketIndex(ESTicketView* views, u32 count) {
    s32 result = 0;
    s32 i = 0;
    s32 best = 0;
    BOOL isPermanent = FALSE;
    u32 mostAccess = 0;
    u32 mostTime = 0;

    if (views == NULL) {
        OSReport("NULL pointer detected: line %d in %s\n", 407, "OSLaunch.c");
        return ES_ERR_NO_TICKET;
    }

    for (i = 0; i < count; i++) {
        u32 remaining;
        u16 accessMask;
        OSPlayTimeType type;

        result = __OSGetPlayTime(&views[i], &type, &remaining);
        if (result > 0) {
            result = 0;
            continue;
        } else if (result != 0) {
            return result;
        }

        switch (type) {
        case LIMIT_NONE: {
            u32 bit;
            u32 access = 0;

            if (!isPermanent) {
                best = i;
                isPermanent = TRUE;
            }
            accessMask = (u16)((views[i].accessMask[1] << 8) | views[i].accessMask[0]);
            for (bit = 0; bit < 16; bit++) {
                if (accessMask & (1 << bit)) {
                    access++;
                }
            }
            if (access > mostAccess) {
                best = i;
                mostAccess = access;
            }
            break;
        }
        case LIMIT_DURATION:
            if (!isPermanent) {
                if (remaining > mostTime) {
                    best = i;
                    mostTime = remaining;
                }
            }
            break;
        case LIMIT_UNKNOWN:
            break;
        default:
            break;
        }
    }

    if (!isPermanent && mostTime == 0) {
        return -1;
    }
    return best;
}

void __OSRelaunchTitle(u32 resetCode) {
    s32 result = 0;
    u32 ticketCount = 1;
    ESTicketView* view = NULL;
    u64 titleId __attribute__((aligned(32)));
    u8* args = NULL;
    OSNandbootInfo* info = NULL;
    OSStateFlags flags;

    OSSetArenaLo((void*)LAUNCH_ARENA_LO);
    OSSetArenaHi((void*)LAUNCH_ARENA_HI);

    result = ESP_InitLib();
    if (result != ES_ERR_OK) {
        __OSReturnToMenuForError();
    }

    result = ESP_GetTitleId(&titleId);
    if (result != ES_ERR_OK) {
        __OSReturnToMenuForError();
    }

    view = (ESTicketView*)OSAllocFromMEM1ArenaLo(OSRoundUp32B(sizeof(ESTicketView)), 32);
    if (view == NULL) {
        __OSReturnToMenuForError();
    }
    memset(view, 0, OSRoundUp32B(sizeof(ESTicketView)));

    result = ESP_DiGetTicketView(NULL, view);
    if (result == ES_ERR_NO_TICKET) {
        ESTicketView* views = NULL;

        result = ESP_GetTicketViews(titleId, NULL, &ticketCount);
        if (result != ES_ERR_OK) {
            __OSReturnToMenuForError();
        }

        views = (ESTicketView*)OSAllocFromMEM1ArenaLo(OSRoundUp32B(ticketCount * sizeof(ESTicketView)), 32);
        if (views == NULL) {
            __OSReturnToMenuForError();
        }

        result = ESP_GetTicketViews(titleId, views, &ticketCount);
        if (result != ES_ERR_OK) {
            __OSReturnToMenuForError();
        }
        memcpy(view, views, sizeof(ESTicketView));
    } else if (result != ES_ERR_OK) {
        __OSReturnToMenuForError();
    } else {
        if (OSPlayTimeIsLimited()) {
            OSPlayTimeType type = LIMIT_NONE;
            u32 remaining = 0xFFFFFFFF;

            __OSGetPlayTime(view, &type, &remaining);
            if (remaining == 0) {
                __OSWriteExpiredFlag();
                __OSReturnToMenuForError();
            }
        }
    }

    args = (u8*)OSAllocFromMEM1ArenaLo(ARGS_SIZE, 64);
    info = (OSNandbootInfo*)((u32)args + (ARGS_SIZE - sizeof(OSNandbootInfo)));
    memset(args, 0, ARGS_SIZE);
    info->lastTitleId = titleId;
    info->lastAppType = OSGetAppType();
    info->returnType = NANDBOOT_RETURN_RELAUNCH;
    info->launchCode = resetCode | 0x80000000;
    __OSCreateNandbootInfo();
    __OSWriteNandbootInfo(info);

    __OSReadStateFlags(&flags);
    flags.shutdownType = SHUTDOWN_TYPE_LAUNCH;
    __OSWriteStateFlags(&flags);

    result = ESP_LaunchTitle(titleId, view);
    if (result != ES_ERR_OK) {
        __OSReturnToMenuForError();
    }

    while (TRUE) {
    }
}

void __OSLaunchTitle(u64 titleId) {
    s32 result;
    ESTicketView* view;
    ESTicketView* views;
    u32 ticketCount = 1;

    result = ESP_InitLib();
    if (result != ES_ERR_OK) {
        return;
    }

    view = (ESTicketView*)OSAllocFromMEM1ArenaLo(OSRoundUp32B(sizeof(ESTicketView)), 32);
    if (view == NULL) {
        return;
    }
    memset(view, 0, OSRoundUp32B(sizeof(ESTicketView)));

    result = ESP_GetTicketViews(titleId, NULL, &ticketCount);
    if (result != ES_ERR_OK) {
        return;
    }

    views = (ESTicketView*)OSAllocFromMEM1ArenaLo(OSRoundUp32B(sizeof(ESTicketView) * ticketCount), 32);
    if (views == NULL) {
        return;
    }

    result = ESP_GetTicketViews(titleId, views, &ticketCount);
    if (result != ES_ERR_OK) {
        return;
    }

    result = __OSGetValidTicketIndex(views, ticketCount);
    if (result < 0) {
        return;
    }
    memcpy(view, &views[result], sizeof(ESTicketView));

    result = ESP_LaunchTitle(titleId, view);
    if (result != ES_ERR_OK) {
        return;
    }

    while (TRUE) {
    }
}

void LaunchCommon(u64 titleId, u32 launchCode, char* const argv[], BOOL checkTitle) {
    OSStateFlags flags;
    OSNandbootInfo* info;
    u8* args;
    s32 argc;
    char titleIdArg[20];
    char** argList;
    s32 i;
    u64 lastTitleId __attribute__((aligned(32)));
    ESTmdView* tmd = NULL;
    u32 tmdSize = 0;
    s32 result = 0;

    result = ESP_InitLib();
    if (result != ES_ERR_OK) {
        __OSReturnToMenuForError();
    }

    result = ESP_GetTmdView(titleId, NULL, &tmdSize);
    if (result != ES_ERR_OK) {
        __OSReturnToMenuForError();
    }

    tmd = (ESTmdView*)OSAllocFromMEM1ArenaLo(OSRoundUp32B(tmdSize), 64);
    if (tmd == NULL) {
        __OSReturnToMenuForError();
    }

    result = ESP_GetTmdView(titleId, tmd, &tmdSize);
    if (result != ES_ERR_OK) {
        __OSReturnToMenuForError();
    }

    if (!__OSCheckTmdSysVersion(tmd)) {
        OSReport("OSLaunchTitle(): Firmware is not installed\n");
        __OSReturnToMenuForError();
    }

    if (checkTitle) {
        if (!__OSCheckCompanyCode(titleId, FALSE)) {
            OSReport("OSLaunchTitle(): Company code is not correct\n");
            __OSReturnToMenuForError();
        }
        if (!__OSCheckTmdCountryCode(tmd)) {
            OSReport("OSLaunchTitle(): Country code is not correct\n");
            __OSReturnToMenuForError();
        }
    }

    if (!__OSCheckTmdDriveSpinFlag(tmd)) {
        if (__DVDGetCoverStatus() == 2) {
            __DVDResetWithNoSpinup();
        }
    }

    if (argv || launchCode) {
        args = (u8*)OSAllocFromMEM1ArenaLo(ARGS_SIZE, 64);
        info = (OSNandbootInfo*)((u32)args + (ARGS_SIZE - sizeof(OSNandbootInfo)));

        sprintf(titleIdArg, "%016llx", titleId);
        argc = 0;
        if (argv) {
            while (argv[argc]) {
                argc++;
            }
        }
        argc += 1;

        argList = OSAllocFromMEM1ArenaLo((argc + 1) * sizeof(char*), 1);
        argList[0] = titleIdArg;
        for (i = 1; i < argc; i++) {
            argList[i] = argv[i - 1];
        }
        PackArgs(args, argc, argList);

        if (__OSInIPL || OSLaunchNoReturnFlag) {
            lastTitleId = TITLE_ID_SYSTEM_MENU;
        } else {
            result = ESP_InitLib();
            if (result != ES_ERR_OK) {
                OSReport("\nOSExec(): Failed to exec %d in %d\n", result, 803);
                __OSHotResetForError();
            }
            result = ESP_GetTitleId(&lastTitleId);
            if (result != ES_ERR_OK) {
                OSReport("\nOSExec(): Failed to exec %d in %d\n", result, 811);
                __OSHotResetForError();
            }
        }

        info->lastTitleId = lastTitleId;
        info->argsOffset = *(u32*)&args[ARGS_OFFSET_FIELD];
        info->lastAppType = OSGetAppType();
        if (titleId == TITLE_ID_SYSTEM_MENU) {
            info->returnType = NANDBOOT_RETURN_MENU;
        } else {
            info->returnType = NANDBOOT_RETURN_TITLE;
        }
        info->launchCode = launchCode;
        __OSCreateNandbootInfo();
        __OSWriteNandbootInfo(info);

        __OSReadStateFlags(&flags);
        flags.shutdownType = SHUTDOWN_TYPE_LAUNCH;
        if (titleId == TITLE_ID_SYSTEM_MENU) {
            flags.discState = __OSGetDiscState(flags.discState);
            flags.returnTo = RETURN_TO_MENU_LAUNCH;
        }
        __OSWriteStateFlags(&flags);
    }

    OSDisableScheduler();
    __OSShutdownDevices(OS_SHUTDOWN_EVENT_MENU_LAUNCH);
    OSEnableScheduler();
    __OSLaunchTitle(titleId);
    __OSLaunchMenu();
}

void __OSLaunchTitlevForSystem(u64 titleId, u32 launchCode, char* const argv[]) {
    __OSUnRegisterStateEvent();
    OSSetArenaLo((void*)LAUNCH_ARENA_LO);
    OSSetArenaHi((void*)LAUNCH_ARENA_HI);

    if (__OSInIPL && !__OSInNandBoot) {
        LaunchCommon(titleId, launchCode, argv, FALSE);
    } else {
        OSReport("__OSLaunchTitlevForSystem(): only system can call this function\n");
        __OSReturnToMenuForError();
    }
}

void __OSLaunchTitlelForSystem(u64 titleId, u32 launchCode, const char* arg0, ...) {
    va_list list;
    char* arg;
    s32 i;
    char** argv;

    __OSUnRegisterStateEvent();
    OSSetArenaLo((void*)LAUNCH_ARENA_LO);
    OSSetArenaHi((void*)LAUNCH_ARENA_HI);

    argv = OSAllocFromMEM1ArenaLo(sizeof(char*), 0x1000);
    va_start(list, arg0);
    i = 0;
    arg = (char*)arg0;
    while ((argv[i++] = arg) != NULL) {
        arg = va_arg(list, char*);
    }
    va_end(list);

    if (__OSInIPL && !__OSInNandBoot) {
        LaunchCommon(titleId, launchCode, argv, FALSE);
    } else {
        OSReport("__OSLaunchTitlelForSystem(): only system can call this function\n");
        __OSReturnToMenuForError();
    }
}

void __OSReturnToMenul(u32 launchCode, const char* arg0, ...) {
    va_list list;
    char* arg;
    s32 i;
    char** argv;

    __OSUnRegisterStateEvent();
    OSSetArenaLo((void*)LAUNCH_ARENA_LO);
    OSSetArenaHi((void*)LAUNCH_ARENA_HI);

    argv = OSAllocFromMEM1ArenaLo(sizeof(char*), 0x1000);
    va_start(list, arg0);
    i = 0;
    arg = (char*)arg0;
    while ((argv[i++] = arg) != NULL) {
        arg = va_arg(list, char*);
    }
    va_end(list);

    LaunchCommon(TITLE_ID_SYSTEM_MENU, launchCode, argv, FALSE);
    __OSReturnToMenuForError();
}

void OSLaunchManualViewer(const char* arg) {
    char** argv = NULL;
    u64 titleId;

    if (OSGetAppType() == OS_APP_TYPE_DVD) {
        OSReport("OSLaunchManualViewer(): You can't call this API from DVD application.  \n");
        OSPanic("OSLaunch.c", 1411, "");
    }

    __OSUnRegisterStateEvent();
    OSSetArenaLo((void*)LAUNCH_ARENA_LO);
    OSSetArenaHi((void*)LAUNCH_ARENA_HI);

    if (arg) {
        argv = OSAllocFromMEM1ArenaLo(sizeof(char*), 0x1000);
        argv[0] = (char*)arg;
        argv[1] = NULL;
    }

    switch (SCGetProductGameRegion()) {
    case SC_REGION_JAPAN:
    case SC_REGION_AMERICA:
    case SC_REGION_EUROPE:
        titleId = TITLE_ID_SHOP;
        break;
    case SC_REGION_KOREA:
        titleId = TITLE_ID_SHOP_KOREA;
        break;
    case SC_REGION_CHINA:
        titleId = TITLE_ID_SHOP_CHINA;
        break;
    default:
        titleId = TITLE_ID_SHOP;
        break;
    }
    LaunchCommon(titleId, 2, argv, FALSE);
}

void OSLaunchShopChannelHelp(void) {
    char** argv;
    char* url;
    u64 titleId;

    __OSUnRegisterStateEvent();
    OSSetArenaLo((void*)LAUNCH_ARENA_LO);
    OSSetArenaHi((void*)LAUNCH_ARENA_HI);

    url = OSAllocFromMEM1ArenaLo(0x40, 32);
    memset(url, 0, 0x40);
    strcpy(url, "/startup?initpage=showHelp");

    argv = OSAllocFromMEM1ArenaLo(sizeof(char*), 0x1000);
    argv[0] = url;
    argv[1] = NULL;

    switch (SCGetProductGameRegion()) {
    case SC_REGION_JAPAN:
    case SC_REGION_AMERICA:
    case SC_REGION_EUROPE:
        titleId = TITLE_ID_SHOP;
        break;
    case SC_REGION_KOREA:
        titleId = TITLE_ID_SHOP_KOREA;
        break;
    case SC_REGION_CHINA:
        titleId = TITLE_ID_SHOP_CHINA;
        break;
    default:
        titleId = TITLE_ID_SHOP;
        break;
    }
    LaunchCommon(titleId, 3, argv, FALSE);
}

void OSLaunchPDChannel(u64 titleId, u32 launchCode) {
    if (OSGetAppType() == OS_APP_TYPE_DVD) {
        OSReport("OSLaunchPDChannel(): You can't call this API from DVD application.\n");
        OSPanic("OSLaunch.c", 1535, "");
    }

    switch (SCGetProductArea()) {
    case SC_REGION_JAPAN:
        OSReport("OSLaunchPDChannel(): product area is 'JPN'\n");
        break;
    case SC_REGION_AMERICA:
        OSReport("OSLaunchPDChannel(): product area is 'USA'\n");
        break;
    case SC_REGION_EUROPE:
        OSReport("OSLaunchPDChannel(): product area is 'EUR'\n");
        break;
    }
    OSReport("OSLaunchPDChannel(): Launch PDChannel, TitleID=0x%08x LaunchCode=0x%08x.\n", TITLE_ID_LO(titleId),
             launchCode);

    __OSUnRegisterStateEvent();
    OSSetArenaLo((void*)LAUNCH_ARENA_LO);
    OSSetArenaHi((void*)LAUNCH_ARENA_HI);
    LaunchCommon(titleId, launchCode, NULL, FALSE);
}
