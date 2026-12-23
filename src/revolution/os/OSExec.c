#include "revolution/dvd.h"
#include "revolution/es.h"
#include "revolution/hw_regs.h"
#include "revolution/os/OSArena.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSMemory.h"
#include "revolution/os/OSPlayTime.h"
#include "revolution/os/OSReset.h"
#include "string.h"

#define OSPhysicalToCached(paddr) ((void*)((u32)(paddr) + 0x80000000))
#define OSRoundUp32B(x) (((u32)(x) + 31) & ~31)

#define LOMEM_U8(paddr) (*(u8*)OSPhysicalToCached(paddr))
#define LOMEM_U32(paddr) (*(u32*)OSPhysicalToCached(paddr))

#define OS_LOCKED_FLAG (*(volatile u8*)0x80003187)
#define OS_EXEC_PARAMS (*(OSExecParams**)0x800030F0)
#define OS_CURRENT_TGC_OFFSET (*(s32*)0x800030F4)
#define OS_LAUNCH_PARTITION_TYPE (*(volatile u32*)0x80003194)

#define MEM1_CONFIG_MAGIC 0xBA2CF
#define TITLE_ID_SYSTEM_MENU 0x0000000100000002ULL
#define TITLE_ID_DEFAULT_IOS 0x0000000100000003ULL

#define PARTITION_TYPE_CHANNEL 2
#define PARTITION_TABLE_ENTRIES 4
#define PARTITION_COUNT_MAX 0x100
#define PARTITION_TABLE_OFFSET 0x40000

#define ARGS_SIZE 0x2000
#define ARGS_OFFSET_FIELD 8

#define APPLOADER_OFFSET 0x2440
#define APPLOADER_ADDR ((void*)0x81200000)
#define APPLOADER_NEW_DATE "2004/02/01"
#define REBOOT_CODE_ADDR ((void*)0x81330000)
#define REBOOT_REGION_START (*(void**)0x812FDFF0)
#define REBOOT_REGION_END (*(void**)0x812FDFEC)
#define TGC_HEADER_SIZE 0x40
#define TGC_APPLOADER_FIELD 0x38

#define RESTART_CODE_INSTALLER 0xA0000000
#define DOL_OFFSET_DEFAULT 0xFFFFFFFF

typedef struct ApploaderHeader {
    char date[16];
    u32 entry;
    u32 size;
    u32 rebootSize;
    u32 reserved;
} ApploaderHeader;

typedef void (*ApploaderInit)(void (*report)(const char* msg, ...));
typedef BOOL (*ApploaderGetNext)(void** addr, u32* length, u32* offset);
typedef void* (*ApploaderGetEntry)(void);
typedef void (*ApploaderInterface)(ApploaderInit* init, ApploaderGetNext* getNext, ApploaderGetEntry* getEntry);

int sprintf(char* str, const char* format, ...);
int snprintf(char* str, size_t size, const char* format, ...);
size_t wcslen(const u16* str);

void OSGetSaveRegion(void** start, void** end);
void __OSInitIPCBuffer(void);
void IPCReInit(void);
s32 IPCCltReInit(void);

static volatile BOOL Prepared;
BOOL __OSInReboot;
static volatile u32 DVDLowIntType;
static DVDDiskID id __attribute__((aligned(32)));

u32 __OSNextPartitionType = 0;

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

#define NIBBLE(byte) (((byte) & mask) >> shift)

static BOOL Utf16ToArg(char* arg, const u16* str) {
    const char* src;
    char* dst;
    u8 i;
    u8 mask;
    u8 shift;

    if (str != NULL) {
        src = (const char*)str;
        dst = arg;
        while (*src || *(src + 1)) {
            for (i = 0; i < 4; i++) {
                mask = (u8)((i & 1) ? 0x0F : 0xF0);
                shift = (u8)((i & 1) ? 0 : 4);
                if (0 <= NIBBLE(*src) && NIBBLE(*src) < 0xA) {
                    *dst = (char)(NIBBLE(*src) + '0');
                } else if (0xA <= NIBBLE(*src) && NIBBLE(*src) < 0x10) {
                    *dst = (char)(NIBBLE(*src) + 'a' - 0xA);
                } else {
                    return FALSE;
                }

                dst++;
                if (i & 1) {
                    src++;
                }
            }
        }
        *dst++ = '\0';
        return TRUE;
    }
    return FALSE;
}

static BOOL PackInstallerArgs(void* addr, s32 argc, char* argv[]) {
    s32 count;
    char* base;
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
            if (argc < 2 || argc % 2) {
                char* arg = argv[argc];

                next -= strlen(argv[argc]) + 1;
                strcpy(next, arg);
                argv[argc] = (char*)(next - base);
            } else {
                u16* arg = (u16*)argv[argc];

                next -= wcslen(arg) * 4 + 1;
                Utf16ToArg(next, arg);
                argv[argc] = (char*)(next - base);
            }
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

static asm void Run(register void* entry) {
    fralloc
    bl ICFlashInvalidate
    sync
    isync
    mtctr entry
    bctr
    frfree
    blr
}

static void Callback(s32 result, DVDCommandBlock* block) {
    Prepared = TRUE;
}

void __OSGetExecParams(OSExecParams* params) {
    if (0x80000000 <= (u32)OS_EXEC_PARAMS) {
        memcpy(params, OS_EXEC_PARAMS, sizeof(OSExecParams));
    } else {
        params->valid = FALSE;
    }
}

static void SetExecParams(const OSExecParams* params, OSExecParams* dest) {
    memcpy(dest, params, sizeof(OSExecParams));
    OS_EXEC_PARAMS = dest;
}

static void callback(u32 intType) {
    DVDLowIntType = intType;
}

#define WAIT_FOR_DVD(line)                                                                                             \
    do {                                                                                                               \
        while (!DVDLowIntType) {                                                                                       \
        }                                                                                                              \
        if (DVDLowIntType != DVD_LOW_INT_TC) {                                                                         \
            OSReport("\nOSExec(): Failed to exec %d in %d\n", DVDLowIntType, line);                                    \
            __OSReturnToMenuForError();                                                                                \
        }                                                                                                              \
    } while (0)

#define REPORT_ES_ERROR(err, line)                                                                                     \
    do {                                                                                                               \
        OSReport("\nOSExec(): Failed to exec %d in %d\n", err, line);                                                  \
        __OSHotResetForError();                                                                                        \
    } while (0)

#define REBASE_MEM2_END(paddr)                                                                                         \
    LOMEM_U32(paddr) = simulatedMem2Size - (LOMEM_U32(0x311C) - LOMEM_U32(paddr))

void __OSLaunchNextFirmware(void) {
    u8 i;
    s32 result = -1;
    u32 viewCount = 1;
    ESTicketView* views;
    ESTicketView* discView;
    u64 systemVersion = TITLE_ID_DEFAULT_IOS;
    u32 simulatedMem2Size;
    u32 protectedAddr;
    DVDPartitionTable* table;
    DVDPartition* partitions;
    DVDPartition* bootPartition;
    ESTitleMeta* tmd;
    u32 tmdSize = 0;
    DVDPartition* partition;

    table = (DVDPartitionTable*)OSAllocFromMEM1ArenaLo(
        OSRoundUp32B(sizeof(DVDPartitionTable) * PARTITION_TABLE_ENTRIES), 32);
    partitions = (DVDPartition*)OSAllocFromMEM1ArenaLo(OSRoundUp32B(sizeof(DVDPartition) * PARTITION_COUNT_MAX), 32);
    tmd = (ESTitleMeta*)OSAllocFromMEM1ArenaLo(OSRoundUp32B(sizeof(ESTitleMeta)), 64);
    discView = (ESTicketView*)OSAllocFromMEM1ArenaLo(OSRoundUp32B(sizeof(ESTicketView)), 32);

    if (__OSNextPartitionType == OS_LAUNCH_PARTITION_TYPE && LOMEM_U32(0x3198)) {
        result = ESP_InitLib();
        if (result == ES_ERR_OK) {
            result = ESP_DiGetTicketView(NULL, discView);
        }
        if (result == ES_ERR_OK) {
            result = ESP_DiGetTmd(NULL, &tmdSize);
        }
        if (result == ES_ERR_OK) {
            result = ESP_DiGetTmd(tmd, &tmdSize);
        }
        ESP_CloseLib();

        if (OSPlayTimeIsLimited()) {
            OSPlayTimeType type = LIMIT_NONE;
            u32 remaining = 0xFFFFFFFF;

            __OSGetPlayTime(discView, &type, &remaining);
            if (remaining == 0) {
                __OSWriteExpiredFlag();
                __OSReturnToMenuForError();
            }
        }
    }

    if (result == ES_ERR_OK) {
        bootPartition = partitions;
        bootPartition->type = LOMEM_U32(0x3194);
        bootPartition->offset = LOMEM_U32(0x3198);
    } else {
        DVDLowIntType = 0;
        DVDLowClosePartition(callback);
        WAIT_FOR_DVD(0x398);

        DVDLowIntType = 0;
        DVDLowUnencryptedRead(table, OSRoundUp32B(sizeof(DVDPartitionTable) * PARTITION_TABLE_ENTRIES),
                              PARTITION_TABLE_OFFSET >> 2, callback);
        WAIT_FOR_DVD(0x3A2);

        DVDLowIntType = 0;
        DVDLowUnencryptedRead(partitions, OSRoundUp32B(sizeof(DVDPartition) * PARTITION_COUNT_MAX), table->offset,
                              callback);
        WAIT_FOR_DVD(0x3AE);

        bootPartition = NULL;
        partition = partitions;
        for (i = 0; i < table->count; i++) {
            if (partition->type == __OSNextPartitionType) {
                bootPartition = partition;
            }
            partition++;
        }

        if (!bootPartition) {
            table++;
            partition = partitions + PARTITION_TABLE_ENTRIES;
            for (i = 0; i < table->count; i++) {
                if (partition->type == __OSNextPartitionType) {
                    bootPartition = partition;
                }
                partition++;
            }
        }

        if (!bootPartition) {
            OSReport("\nOSExec(): The specified game doesn't exist in the disc\n");
            __OSReturnToMenuForError();
        }

        LOMEM_U32(0x3194) = bootPartition->type;
        LOMEM_U32(0x3198) = bootPartition->offset;

        DVDLowIntType = 0;
        if (OS_LOCKED_FLAG == 0x80) {
            DVDLowOpenPartitionWithTmdAndTicketView(bootPartition->offset, discView, tmdSize, tmd, 0, NULL, callback);
        } else {
            DVDLowOpenPartition(bootPartition->offset, NULL, 0, NULL, tmd, callback);
        }
        WAIT_FOR_DVD(0x3EB);

        DVDLowIntType = 0;
        DVDLowClosePartition(callback);
        WAIT_FOR_DVD(0x3F5);
    }

    systemVersion = *(u64*)tmd->systemVersion;
    result = ESP_InitLib();
    if (result != ES_ERR_OK) {
        REPORT_ES_ERROR(result, 0x400);
    }

    result = ESP_GetTicketViews(systemVersion, NULL, &viewCount);
    if (viewCount != 1 || result != ES_ERR_OK) {
        REPORT_ES_ERROR(result, 0x409);
    }

    views = (ESTicketView*)OSAllocFromMEM1ArenaLo(OSRoundUp32B(sizeof(ESTicketView) * viewCount), 32);
    result = ESP_GetTicketViews(systemVersion, views, &viewCount);
    if (result != ES_ERR_OK) {
        REPORT_ES_ERROR(result, 0x412);
    }

    DVDLowFinalize();
    simulatedMem2Size = LOMEM_U32(0x311C);
    protectedAddr = LOMEM_U32(0x3120);
    DCStoreRange(OSPhysicalToCached(0x3100), 0x100);

    result = ESP_LaunchTitle(systemVersion, views);
    if (result != ES_ERR_OK) {
        REPORT_ES_ERROR(result, 0x422);
    }
    ESP_CloseLib();

    DCInvalidateRange(OSPhysicalToCached(0x3100), 0x100);
    if (simulatedMem2Size < LOMEM_U32(0x311C)) {
        REBASE_MEM2_END(0x3120);
        REBASE_MEM2_END(0x3128);
        REBASE_MEM2_END(0x3130);
        REBASE_MEM2_END(0x3134);
        LOMEM_U32(0x311C) = simulatedMem2Size;
    }
    if (protectedAddr < LOMEM_U32(0x3120)) {
        __OSInitMemoryProtection();
    }

    __OSInitIPCBuffer();
    IPCReInit();
    IPCCltReInit();
    DVDLowInit();

    DVDLowIntType = 0;
    DVDLowReadDiskID(&id, callback);
    WAIT_FOR_DVD(0x44E);

    DVDLowIntType = 0;
    if (OS_LOCKED_FLAG == 0x80) {
        DVDLowOpenPartitionWithTmdAndTicketView(bootPartition->offset, discView, tmdSize, tmd, 0, NULL, callback);
    } else {
        DVDLowOpenPartition(bootPartition->offset, NULL, 0, NULL, tmd, callback);
    }
    WAIT_FOR_DVD(0x465);
}

void __OSLaunchMenu(void) {
    s32 result;
    u32 viewCount = 1;
    ESTicketView* views;

    OSSetArenaLo((void*)0x81280000);
    OSSetArenaHi((void*)0x812F0000);

    result = ESP_InitLib();
    if (result != ES_ERR_OK) {
        return;
    }

    result = ESP_GetTicketViews(TITLE_ID_SYSTEM_MENU, NULL, &viewCount);
    if (viewCount != 1 || result != ES_ERR_OK) {
        return;
    }

    views = (ESTicketView*)OSAllocFromMEM1ArenaLo(OSRoundUp32B(sizeof(ESTicketView) * viewCount), 32);
    result = ESP_GetTicketViews(TITLE_ID_SYSTEM_MENU, views, &viewCount);
    if (result != ES_ERR_OK) {
        return;
    }

    result = ESP_LaunchTitle(TITLE_ID_SYSTEM_MENU, views);
    if (result != ES_ERR_OK) {
        return;
    }

    while (TRUE) {
    }
}

static inline void ReadDisc(void* addr, s32 length, u32 offset) {
    DVDCommandBlock block;

    DVDReadAbsAsyncPrio(&block, addr, length, offset, NULL, 0);
    while (DVDGetCommandBlockStatus(&block) != DVD_STATE_END) {
        if (DVDGetCommandBlockStatus(&block) > DVD_STATE_WAITING || DVDGetCommandBlockStatus(&block) < DVD_STATE_END) {
            __OSReturnToMenuForError();
        }
    }
}

static u32 GetApploaderPosition(void) {
    static u32 apploaderPosition = 0;

    if (apploaderPosition) {
        return apploaderPosition;
    }

    if (OS_CURRENT_TGC_OFFSET) {
        u32* header;
        s32 offset;

        header = OSAllocFromMEM1ArenaLo(TGC_HEADER_SIZE, 32);
        ReadDisc(header, TGC_HEADER_SIZE, (u32)(OS_CURRENT_TGC_OFFSET >> 2));
        offset = *(s32*)((u32)header + TGC_APPLOADER_FIELD);
        apploaderPosition = (u32)((OS_CURRENT_TGC_OFFSET + offset) >> 2);
    } else {
        apploaderPosition = APPLOADER_OFFSET >> 2;
    }
    return apploaderPosition;
}

static ApploaderHeader* LoadApploader(void) {
    ApploaderHeader* header;

    header = OSAllocFromMEM1ArenaLo(sizeof(ApploaderHeader), 32);
    ReadDisc(header, sizeof(ApploaderHeader), GetApploaderPosition());
    ReadDisc(APPLOADER_ADDR, (s32)OSRoundUp32B(header->size),
             GetApploaderPosition() + (u32)(sizeof(ApploaderHeader) >> 2));
    ICInvalidateRange(APPLOADER_ADDR, OSRoundUp32B(header->size));
    return header;
}

static BOOL IsNewApploader(ApploaderHeader* header) {
    if (strncmp(header->date, APPLOADER_NEW_DATE, 10) > 0) {
        return TRUE;
    } else {
        return FALSE;
    }
}

static void* LoadDol(const OSExecParams* params, ApploaderInterface getInterface) {
    ApploaderInit init;
    ApploaderGetNext getNext;
    ApploaderGetEntry getEntry;
    void* addr;
    u32 length;
    u32 offset;
    OSExecParams* copy;

    getInterface(&init, &getNext, &getEntry);

    copy = OSAllocFromMEM1ArenaLo(sizeof(OSExecParams), 1);
    SetExecParams(params, copy);
    init((void (*)(const char*, ...))OSReport);
    OSSetArenaLo(copy);

    while (getNext(&addr, &length, &offset)) {
        ReadDisc(addr, (s32)length, (u32)(offset >> __DVDLayoutFormat));
    }
    return getEntry();
}

static void StartDol(const OSExecParams* params, void* entry) {
    OSExecParams* copy;

    copy = OSAllocFromMEM1ArenaLo(sizeof(OSExecParams), 1);
    SetExecParams(params, copy);
    PI_REGS[9] = 7;
    OSDisableInterrupts();
    Run(entry);
}

void __OSBootDolSimple(u32 dolOffset, u32 restartCode, void* regionStart, void* regionEnd, BOOL argsUseDefault,
                       s32 argc, char* argv[]) {
    OSExecParams* params;
    void* entry;
    ApploaderHeader* header;
    DVDDiskID* diskId;

    OSDisableInterrupts();
    if (__OSInReboot) {
        __OSNextPartitionType = OS_LAUNCH_PARTITION_TYPE;
    }
    __OSRestoreMEM1Config(MEM1_CONFIG_MAGIC);

    params = OSAllocFromMEM1ArenaLo(sizeof(OSExecParams), 1);
    params->valid = TRUE;
    params->restartCode = restartCode;
    params->regionStart = regionStart;
    params->regionEnd = regionEnd;
    params->argsUseDefault = argsUseDefault;
    if (!argsUseDefault) {
        params->argsAddr = OSAllocFromMEM1ArenaLo(ARGS_SIZE, 1);
        if (__OSNextPartitionType == PARTITION_TYPE_CHANNEL && !__OSInReboot) {
            PackInstallerArgs(params->argsAddr, argc, argv);
        } else {
            PackArgs(params->argsAddr, argc, argv);
        }
    }

    DVDInit();
    DVDSetAutoInvalidation(TRUE);
    DVDResume();
    Prepared = FALSE;
    __DVDPrepareResetAsync(Callback);
    __OSMaskInterrupts(0xFFFFFFF0);
    __OSUnmaskInterrupts(0x10);
    OSEnableInterrupts();
    while (Prepared != TRUE) {
    }

    __OSLaunchNextFirmware();

    if (RESTART_CODE_INSTALLER == restartCode && !__OSInReboot) {
        u64 titleId __attribute__((aligned(32)));
        s32 result;
        char* arg;

        result = ESP_InitLib();
        if (result != ES_ERR_OK) {
            return;
        }
        result = ESP_GetTitleId(&titleId);
        if (result != ES_ERR_OK) {
            return;
        }
        result = ESP_CloseLib();
        if (result != ES_ERR_OK) {
            return;
        }

        arg = (char*)params->argsAddr + (u32)argv[1];
        snprintf(arg, 16 + 1, "%016llx", titleId);
    }

    header = LoadApploader();
    if (IsNewApploader(header)) {
        if (dolOffset == DOL_OFFSET_DEFAULT) {
            dolOffset = GetApploaderPosition() + ((sizeof(ApploaderHeader) + header->size) >> 2);
        }
        params->bootDol = dolOffset;
        entry = LoadDol(params, (ApploaderInterface)header->entry);

        diskId = (DVDDiskID*)OSPhysicalToCached(0);
        LOMEM_U32(0x3180) = *(u32*)diskId->gameName;
        LOMEM_U8(0x3184) = OS_APP_TYPE_DVD;
        StartDol(params, entry);
    } else {
        REBOOT_REGION_START = regionStart;
        REBOOT_REGION_END = regionEnd;
        LOMEM_U8(0x30E2) = 1;

        ReadDisc(REBOOT_CODE_ADDR, (s32)OSRoundUp32B(header->rebootSize),
                 (u32)(GetApploaderPosition() + ((sizeof(ApploaderHeader) + header->size) >> 2)));
        ICInvalidateRange(REBOOT_CODE_ADDR, OSRoundUp32B(header->rebootSize));
        OSDisableInterrupts();
        ICFlashInvalidate();
        Run(REBOOT_CODE_ADDR);
    }
}

void __OSBootDol(u32 dolOffset, u32 restartCode, char* const argv[]) {
    char dolOffsetArg[20];
    s32 count;
    char** args;
    s32 i;
    void* regionStart;
    void* regionEnd;

    OSGetSaveRegion(&regionStart, &regionEnd);
    sprintf(dolOffsetArg, "%d", dolOffset);

    count = 0;
    if (argv) {
        while (argv[count]) {
            count++;
        }
    }
    count += 1;

    args = OSAllocFromMEM1ArenaLo((count + 1) * sizeof(char*), 1);
    args[0] = dolOffsetArg;
    for (i = 1; i < count; i++) {
        args[i] = argv[i - 1];
    }
    __OSBootDolSimple(DOL_OFFSET_DEFAULT, restartCode, regionStart, regionEnd, FALSE, count, args);
}
