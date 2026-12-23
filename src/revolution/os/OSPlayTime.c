#include "revolution/nand.h"
#include "revolution/os/OSAlarm.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSReset.h"
#include "revolution/os/OSStateTM.h"
#include "revolution/os/OSThread.h"
#include "revolution/os/OSTime.h"
#include "string.h"

#define OS_ACTIVE_THREADS (*(OSThreadQueue*)0x800000DC)
#define OS_MEM2_ARENA_END (*(u32*)0x80003128)
#define OSPhysicalToCached(paddr) ((void*)((u32)(paddr) + 0x80000000))

#define ES_ERR_NO_TICKET -1017

typedef enum OSPlayTimeType {
    LIMIT_NONE = 0,
    LIMIT_DURATION = 1,
    LIMIT_LAUNCH_COUNT = 4,
    LIMIT_UNKNOWN = 9
} OSPlayTimeType;

#define LIMIT_COUNT 8

#define FADE_SAMPLES 144
#define FADE_BUFFER_SIZE (FADE_SAMPLES * 4)
#define FADE_FRAMES 20
#define DIMMING_MAX 7

#define REBOOT_STACK_SIZE 0x1000
#define REBOOT_THREAD_SIZE 0x1320

typedef void (*AIDCallback)(void);
typedef void (*OSPlayTimeCallback)(void);

typedef struct AIFade {
    s16 buffers[2][FADE_SAMPLES * 2];
    u32 bufferIndex;
    s16* dmaAddress;
    u32 count;
    s16 left;
    s16 right;
    AIDCallback previousCallback;
} AIFade;

typedef struct ESLimit {
    u32 code;
    u32 value;
} ESLimit;

typedef struct ESTicketView {
    u32 version;
    u32 ticketId[2];
    u8 reserved[0x8C];
    ESLimit limits[LIMIT_COUNT];
} ESTicketView;

u32 AIGetDMAStartAddr(void);
u32 AIGetDMALength(void);
void AIInitDMA(void* address, u32 length);
AIDCallback AIRegisterDMACallback(AIDCallback callback);

s32 ESP_InitLib(void);
s32 ESP_CloseLib(void);
s32 ESP_GetTitleId(void* titleId);
s32 ESP_DiGetTicketView(const void* ticket, ESTicketView* view);
s32 ESP_GetConsumption(u64 ticketId, ESLimit* consumption, u32* count);

void VIWaitForRetrace(void);
void VISetBlack(BOOL black);
void VIFlush(void);

OSAlarm __OSExpireAlarm;

OSTime __OSExpireTime;
OSPlayTimeCallback __OSExpireCallback;
BOOL __OSExpireSetExpiredFlag;
AIFade* __OSExpireAIFade;

BOOL OSPlayTimeIsLimited(void) {
    return __OSExpireTime != 0;
}

void __OSPlayTimeFadeLastAIDCallback(void) {
    s16* buffer;
    s16* out;
    u32 length;
    s32 remaining;
    f32 decay;

    if (__OSExpireAIFade->previousCallback != NULL) {
        __OSExpireAIFade->previousCallback();
    }

    if (__OSExpireAIFade->count == 0) {
        __OSExpireAIFade->dmaAddress = OSPhysicalToCached(AIGetDMAStartAddr());
    }

    if (__OSExpireAIFade->count == 1) {
        DCInvalidateRange(__OSExpireAIFade->dmaAddress, 4);
        __OSExpireAIFade->left = *__OSExpireAIFade->dmaAddress++;
        __OSExpireAIFade->right = *__OSExpireAIFade->dmaAddress;
    }

    if (__OSExpireAIFade->count >= 1) {
        buffer = __OSExpireAIFade->buffers[__OSExpireAIFade->bufferIndex];
        out = buffer;
        length = AIGetDMALength();
        decay = 0.995f;
        for (remaining = length; remaining != 0; remaining -= 4) {
            *out++ = __OSExpireAIFade->left;
            *out++ = __OSExpireAIFade->right;
            __OSExpireAIFade->left = __OSExpireAIFade->left * decay;
            __OSExpireAIFade->right = __OSExpireAIFade->right * decay;
        }
        DCFlushRange(buffer, length);
        AIInitDMA(buffer, length);
        __OSExpireAIFade->bufferIndex++;
        __OSExpireAIFade->bufferIndex &= 1;
    }

    __OSExpireAIFade->count++;
}

BOOL __OSWriteExpiredFlag(void) {
    NANDFileInfo file __attribute__((aligned(32)));
    u8 titleId[32] __attribute__((aligned(32)));
    s32 result = NAND_RESULT_OK;
    BOOL opened = FALSE;

    result = NANDPrivateCreate("/shared2/expired", 0x3F, 0);
    if (result != NAND_RESULT_OK && result != NAND_RESULT_EXISTS) {
        goto end;
    }

    result = NANDPrivateOpen("/shared2/expired", &file, NAND_ACCESS_WRITE);
    if (result != NAND_RESULT_OK) {
        goto end;
    }
    opened = TRUE;

    result = ESP_InitLib();
    if (result != 0) {
        goto end;
    }

    memset(titleId, 0, sizeof(titleId));
    result = ESP_GetTitleId(titleId);
    if (result != 0) {
        goto end;
    }

    result = NANDWrite(&file, titleId, sizeof(titleId));
    if (result < 0) {
        goto end;
    }
    if (result != (s32)sizeof(titleId)) {
        result = NAND_RESULT_MAXFILES;
        goto end;
    }
    result = NAND_RESULT_OK;

end:
    if (opened) {
        NANDClose(&file);
    }
    if (result == NAND_RESULT_OK) {
        return TRUE;
    }
    return FALSE;
}

BOOL __OSWriteExpiredFlagIfSet(void) {
    if (__OSExpireSetExpiredFlag) {
        return __OSWriteExpiredFlag();
    }
    return FALSE;
}

void* __OSPlayTimeRebootThread(void* arg) {
    AIFade fade __attribute__((aligned(32)));
    BOOL level;
    u32 frame;
    u32 dimming;

    __OSExpireAIFade = &fade;
    memset(__OSExpireAIFade, 0, sizeof(AIFade));
    __OSExpireAIFade->previousCallback = AIRegisterDMACallback(__OSPlayTimeFadeLastAIDCallback);

    for (frame = 0; frame < FADE_FRAMES; frame++) {
        dimming = frame / 5 + 1;
        if (dimming > DIMMING_MAX) {
            dimming = DIMMING_MAX;
        }
        VIWaitForRetrace();
        __OSSetVIForceDimming(TRUE, dimming, dimming);
    }

    AIRegisterDMACallback(NULL);
    VISetBlack(TRUE);
    VIFlush();

    level = OSDisableInterrupts();
    if (__OSExpireSetExpiredFlag) {
        __OSWriteExpiredFlag();
    }
    OSRestoreInterrupts(level);

    OSReturnToMenu();
    return NULL;
}

static void __OSPlayTimeAlarmExpired(OSAlarm* alarm, OSContext* context) {
    OSThread* thread;
    u8* memory;
    u8* stack;

    if (__OSExpireCallback != NULL) {
        __OSExpireCallback();
        return;
    }

    for (thread = OS_ACTIVE_THREADS.head; thread != NULL; thread = thread->linkActive.next) {
        OSSuspendThread(thread);
    }

    memory = (u8*)(OS_MEM2_ARENA_END - REBOOT_THREAD_SIZE);
    thread = (OSThread*)memory;
    stack = memory + 0x320;
    if (!OSCreateThread(thread, __OSPlayTimeRebootThread, NULL, stack + REBOOT_STACK_SIZE, REBOOT_STACK_SIZE, 0, 0)) {
        __OSHotResetForError();
    }
    OSResumeThread(thread);
}

static s32 GetConsumption(ESTicketView* view, ESLimit* consumption, u32* count) {
    s32 result;

    result = ESP_GetConsumption(*(u64*)view->ticketId, NULL, count);
    if (result > 0) {
        goto end;
    } else if (result != 0) {
        result = result;
        goto end;
    }

    if (*count != 0) {
        result = ESP_GetConsumption(*(u64*)view->ticketId, consumption, count);
        if (result != 0) {
            result = result;
            goto end;
        }
    }

end:
    return result;
}

s32 __OSGetPlayTime(ESTicketView* view, OSPlayTimeType* type, u32* remaining) {
    ESTicketView copy __attribute__((aligned(32)));
    ESLimit consumption[LIMIT_COUNT] __attribute__((aligned(32)));
    u32 count __attribute__((aligned(32)));
    s32 result;
    u32 last;
    u32 i;

    count = 0;
    last = 0;

    if ((u32)view & 31) {
        memcpy(&copy, view, sizeof(ESTicketView));
        view = &copy;
    }

    result = GetConsumption(view, consumption, &count);
    if (result != 0) {
        goto end;
    }

    for (i = 0; i < LIMIT_COUNT; i++) {
        if (view->limits[i].code == LIMIT_DURATION) {
            *type = LIMIT_DURATION;
            if (count == 0) {
                *remaining = view->limits[i].value;
            } else if (consumption[i].value >= view->limits[i].value) {
                *remaining = 0;
            } else {
                *remaining = view->limits[i].value - consumption[i].value;
            }
            goto end;
        }
        if (view->limits[i].code != LIMIT_NONE) {
            last = i + 1;
        }
    }

    if (last == 0) {
        *type = LIMIT_NONE;
        *remaining = 0xFFFFFFFF;
        goto end;
    }

    last--;
    if (view->limits[last].code == LIMIT_LAUNCH_COUNT) {
        *type = LIMIT_LAUNCH_COUNT;
        *remaining = view->limits[last].value;
        if (count != 0) {
            *remaining -= consumption[last].value;
        }
        goto end;
    }

    *type = LIMIT_UNKNOWN;

end:
    return result;
}

static s32 GetCurrentPlayTime(OSPlayTimeType* type, u32* remaining) {
    ESTicketView view __attribute__((aligned(32)));
    s32 result;

    result = ESP_DiGetTicketView(NULL, &view);
    if (result == ES_ERR_NO_TICKET) {
        goto end;
    }
    if (result != 0) {
        result = result;
        goto end;
    }
    result = __OSGetPlayTime(&view, type, remaining);

end:
    return result;
}

void __OSInitPlayTime(void) {
    u32 remaining;
    OSPlayTimeType type;
    s32 result;

    __OSExpireTime = 0;
    __OSExpireCallback = NULL;
    __OSExpireSetExpiredFlag = TRUE;

    result = ESP_InitLib();
    if (result != 0) {
        result = result;
        goto end;
    }

    result = GetCurrentPlayTime(&type, &remaining);
    if (result != 0) {
        if (result != ES_ERR_NO_TICKET) {
            result = result;
        }
        goto end;
    }

    if (type == LIMIT_NONE) {
        goto end;
    } else if (type == LIMIT_DURATION) {
        if (remaining == 0) {
            OSPanic("OSPlayTime.c", 737, "Expired");
        }
        OSCreateAlarm(&__OSExpireAlarm);
        OSSetAlarm(&__OSExpireAlarm, OSSecondsToTicks((s64)remaining + 20), __OSPlayTimeAlarmExpired);
        __OSExpireTime = __OSExpireAlarm.fire;
        OSReport("PlayTime: %d seconds left\n", remaining);
    }

end:
    ESP_CloseLib();
}
