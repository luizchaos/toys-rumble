#include "revolution/dvd.h"
#include "revolution/os/OSInterrupt.h"

// The head of a circular list, laid out like the start of a DVDCommandBlock
typedef struct DVDQueue {
    DVDCommandBlock* next;
    DVDCommandBlock* prev;
} DVDQueue;

// One per priority, highest first
static DVDQueue WaitingQueue[DVD_QUEUE_COUNT];

void __DVDClearWaitingQueue(void) {
    u32 i;

    for (i = 0; i < DVD_QUEUE_COUNT; i++) {
        DVDCommandBlock* queue = (DVDCommandBlock*)&WaitingQueue[i];

        queue->next = queue;
        queue->prev = queue;
    }
}

BOOL __DVDPushWaitingQueue(s32 prio, DVDCommandBlock* block) {
    BOOL enabled;
    DVDCommandBlock* queue;

    enabled = OSDisableInterrupts();
    queue = (DVDCommandBlock*)&WaitingQueue[prio];
    queue->prev->next = block;
    block->prev = queue->prev;
    block->next = queue;
    queue->prev = block;
    OSRestoreInterrupts(enabled);
    return TRUE;
}

static DVDCommandBlock* PopWaitingQueuePrio(s32 prio) {
    DVDCommandBlock *first, *queue;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    queue = (DVDCommandBlock*)&WaitingQueue[prio];
    first = queue->next;
    queue->next = first->next;
    first->next->prev = queue;
    OSRestoreInterrupts(enabled);
    first->next = NULL;
    first->prev = NULL;
    return first;
}

DVDCommandBlock* __DVDPopWaitingQueue(void) {
    u32 i;
    BOOL enabled;
    DVDCommandBlock* queue;

    enabled = OSDisableInterrupts();
    for (i = 0; i < DVD_QUEUE_COUNT; i++) {
        queue = (DVDCommandBlock*)&WaitingQueue[i];
        if (queue->next != queue) {
            OSRestoreInterrupts(enabled);
            return PopWaitingQueuePrio(i);
        }
    }
    OSRestoreInterrupts(enabled);
    return NULL;
}

BOOL __DVDCheckWaitingQueue(void) {
    u32 i;
    BOOL enabled;
    DVDCommandBlock* queue;

    enabled = OSDisableInterrupts();
    for (i = 0; i < DVD_QUEUE_COUNT; i++) {
        queue = (DVDCommandBlock*)&WaitingQueue[i];
        if (queue->next != queue) {
            OSRestoreInterrupts(enabled);
            return TRUE;
        }
    }
    OSRestoreInterrupts(enabled);
    return FALSE;
}

DVDCommandBlock* __DVDGetNextWaitingQueue(void) {
    u32 i;
    BOOL enabled;
    DVDCommandBlock *queue, *next;

    enabled = OSDisableInterrupts();
    for (i = 0; i < DVD_QUEUE_COUNT; i++) {
        queue = (DVDCommandBlock*)&WaitingQueue[i];
        if (queue->next != queue) {
            next = queue->next;
            OSRestoreInterrupts(enabled);
            return next;
        }
    }
    OSRestoreInterrupts(enabled);
    return NULL;
}

BOOL __DVDDequeueWaitingQueue(DVDCommandBlock* block) {
    BOOL enabled;
    DVDCommandBlock *prev, *next;

    enabled = OSDisableInterrupts();
    prev = block->prev;
    next = block->next;
    if (prev == NULL || next == NULL) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }
    prev->next = next;
    next->prev = prev;
    OSRestoreInterrupts(enabled);
    return TRUE;
}
