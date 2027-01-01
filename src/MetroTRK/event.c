#include "trk.h"

void OSReport(const char* text);

#define MAX_EVENTS 2
#define FIRST_ID 0x100

typedef struct EventQueue {
    int count;
    int next;
    TRKEvent events[MAX_EVENTS];
    u32 nextId;
} EventQueue;

EventQueue gTRKEventQueue;

int TRKInitializeEventQueue(void) {
    gTRKEventQueue.count = 0;
    gTRKEventQueue.next = 0;
    gTRKEventQueue.nextId = FIRST_ID;
    return TRK_OK;
}

BOOL TRKGetNextEvent(TRKEvent* event) {
    BOOL hasEvent = FALSE;
    if (0 < gTRKEventQueue.count) {
        TRKCopyMemory(event, &gTRKEventQueue.events[gTRKEventQueue.next], sizeof(TRKEvent));
        gTRKEventQueue.count--;
        if (++gTRKEventQueue.next == MAX_EVENTS) {
            gTRKEventQueue.next = 0;
        }
        hasEvent = TRUE;
    }
    return hasEvent;
}

int TRKPostEvent(TRKEvent* event) {
    int error = TRK_OK;
    int i;
    if (gTRKEventQueue.count == MAX_EVENTS) {
        error = TRK_ERROR_QUEUE_FULL;
        OSReport("MetroTRK - Event Queue full\n");
    } else {
        i = (gTRKEventQueue.next + gTRKEventQueue.count) % MAX_EVENTS;
        TRKCopyMemory(&gTRKEventQueue.events[i], event, sizeof(TRKEvent));
        gTRKEventQueue.events[i].id = gTRKEventQueue.nextId;
        if (++gTRKEventQueue.nextId < FIRST_ID) {
            gTRKEventQueue.nextId = FIRST_ID;
        }
        gTRKEventQueue.count++;
    }
    return error;
}

void TRKConstructEvent(TRKEvent* event, TRKEventType type) {
    event->type = type;
    event->id = 0;
    event->bufferIndex = -1;
}

void TRKDestructEvent(TRKEvent* event) {
    TRKReleaseBuffer(event->bufferIndex);
}
