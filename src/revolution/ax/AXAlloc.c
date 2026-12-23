#include "revolution/ax/AXInternal.h"
#include "revolution/os/OSInterrupt.h"

#define NUM_PRIORITIES (AX_PRIORITY_MAX + 1)

// One list of voices per priority. The free ones are in the list of AX_PRIORITY_FREE, which only uses `next`.
static AXVPB* __AXStackHead[NUM_PRIORITIES];
static AXVPB* __AXStackTail[NUM_PRIORITIES];

// Voices that were dropped and whose owners still have to know about it
static AXVPB* __AXCallbackStack = NULL;

static AXVPB* PopCallbackStack(void);

AXVPB* __AXGetStackHead(u32 priority) {
    return __AXStackHead[priority];
}

void __AXServiceCallbackStack(void) {
    AXVPB* voice = PopCallbackStack();

    while (voice != NULL) {
        if (voice->priority > AX_PRIORITY_FREE) {
            if (voice->callback) {
                voice->callback(voice);
            }
            __AXRemoveFromStack(voice);
            __AXPushFreeStack(voice);
        }
        voice = PopCallbackStack();
    }
}

static void InitVoiceStacks(void) {
    u32 priority;

    __AXCallbackStack = NULL;
    for (priority = 0; priority < NUM_PRIORITIES; priority++) {
        __AXStackHead[priority] = __AXStackTail[priority] = NULL;
    }
}

void __AXAllocInit(void) {
    InitVoiceStacks();
}

void __AXPushFreeStack(AXVPB* voice) {
    voice->next = __AXStackHead[AX_PRIORITY_FREE];
    __AXStackHead[AX_PRIORITY_FREE] = voice;
    voice->priority = AX_PRIORITY_FREE;
}

static AXVPB* PopFreeStack(void) {
    AXVPB* voice = __AXStackHead[AX_PRIORITY_FREE];

    if (voice != NULL) {
        __AXStackHead[AX_PRIORITY_FREE] = voice->next;
    }
    return voice;
}

void __AXPushCallbackStack(AXVPB* voice) {
    voice->nextCallback = __AXCallbackStack;
    __AXCallbackStack = voice;
}

static AXVPB* PopCallbackStack(void) {
    AXVPB* voice = __AXCallbackStack;

    if (voice != NULL) {
        __AXCallbackStack = voice->nextCallback;
    }
    return voice;
}

void __AXRemoveFromStack(AXVPB* voice) {
    u32 priority = voice->priority;
    AXVPB* head = __AXStackHead[priority];
    AXVPB* tail = __AXStackTail[priority];

    if (head == tail) {
        __AXStackTail[priority] = NULL;
        __AXStackHead[priority] = NULL;
    } else if (voice == head) {
        __AXStackHead[priority] = voice->next;
        __AXStackHead[priority]->prev = NULL;
    } else if (voice == tail) {
        __AXStackTail[priority] = voice->prev;
        __AXStackTail[priority]->next = NULL;
    } else {
        head = voice->prev;
        tail = voice->next;
        head->next = tail;
        tail->prev = head;
    }
}

static void PushStackHead(AXVPB* voice, u32 priority) {
    voice->next = __AXStackHead[priority];
    voice->prev = NULL;

    if (voice->next != NULL) {
        __AXStackHead[priority]->prev = voice;
        __AXStackHead[priority] = voice;
    } else {
        __AXStackTail[priority] = voice;
        __AXStackHead[priority] = voice;
    }
    voice->priority = priority;
}

// Takes the oldest voice of a priority
static AXVPB* PopStackFromBottom(u32 priority) {
    AXVPB* voice = NULL;

    if (__AXStackHead[priority] != NULL) {
        if (__AXStackHead[priority] == __AXStackTail[priority]) {
            voice = __AXStackHead[priority];
            __AXStackTail[priority] = NULL;
            __AXStackHead[priority] = NULL;
        } else if (__AXStackTail[priority] != NULL) {
            voice = __AXStackTail[priority];
            __AXStackTail[priority] = voice->prev;
            __AXStackTail[priority]->next = NULL;
        }
    }
    return voice;
}

void AXFreeVoice(AXVPB* voice) {
    BOOL enabled = OSDisableInterrupts();

    __AXRemoveFromStack(voice);
    if (voice->pb.state == AX_VOICE_RUN) {
        voice->depop = TRUE;
    }
    __AXSetPBDefault(voice);
    __AXPushFreeStack(voice);

    OSRestoreInterrupts(enabled);
}

// Returns a free voice. If there is none, takes the oldest of the lowest priority below the given one.
AXVPB* AXAcquireVoice(u32 priority, AXVoiceCallback callback, u32 userContext) {
    BOOL enabled = OSDisableInterrupts();
    AXVPB* voice = PopFreeStack();

    if (voice == NULL) {
        u32 i;

        for (i = AX_PRIORITY_MIN; i < priority; i++) {
            voice = PopStackFromBottom(i);
            if (voice != NULL) {
                if (voice->pb.state == AX_VOICE_RUN) {
                    voice->depop = TRUE;
                }
                if (voice->callback) {
                    voice->callback(voice);
                }
                break;
            }
        }
    }

    if (voice != NULL) {
        PushStackHead(voice, priority);
        voice->callback = callback;
        voice->userContext = userContext;
        __AXSetPBDefault(voice);
    }

    OSRestoreInterrupts(enabled);
    return voice;
}

void AXSetVoicePriority(AXVPB* voice, u32 priority) {
    BOOL enabled = OSDisableInterrupts();

    __AXRemoveFromStack(voice);
    PushStackHead(voice, priority);

    OSRestoreInterrupts(enabled);
}
