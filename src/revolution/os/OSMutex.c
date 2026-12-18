#include "revolution/os/OSMutex.h"
#include "revolution/os/OSInterrupt.h"

#define HELD_PUSH_TAIL(owner, m)                  \
    do {                                          \
        OSMutex* last = (owner)->queueMutex.tail; \
        if (last == NULL) {                       \
            (owner)->queueMutex.head = (m);       \
        } else {                                  \
            last->link.next = (m);                \
        }                                         \
        (m)->link.prev = last;                    \
        (m)->link.next = NULL;                    \
        (owner)->queueMutex.tail = (m);           \
    } while (0)

#define HELD_REMOVE(owner, m)                     \
    do {                                          \
        OSMutex* after = (m)->link.next;          \
        OSMutex* before = (m)->link.prev;         \
        if (after == NULL) {                      \
            (owner)->queueMutex.tail = before;    \
        } else {                                  \
            after->link.prev = before;            \
        }                                         \
        if (before == NULL) {                     \
            (owner)->queueMutex.head = after;     \
        } else {                                  \
            before->link.next = after;            \
        }                                         \
    } while (0)

void OSInitMutex(OSMutex* mutex) {
    OSInitThreadQueue(&mutex->queue);
    mutex->thread = NULL;
    mutex->count = 0;
}

void OSLockMutex(OSMutex* mutex) {
    BOOL level = OSDisableInterrupts();
    OSThread* self = OSGetCurrentThread();
    OSThread* owner;

    for (;;) {
        owner = mutex->thread;
        if (owner == NULL) {
            mutex->thread = self;
            mutex->count++;
            HELD_PUSH_TAIL(self, mutex);
            break;
        } else if (owner == self) {
            mutex->count++;
            break;
        } else {
            self->mutex = mutex;
            __OSPromoteThread(mutex->thread, self->priority);
            OSSleepThread(&mutex->queue);
            self->mutex = NULL;
        }
    }

    OSRestoreInterrupts(level);
}

void OSUnlockMutex(OSMutex* mutex) {
    BOOL level = OSDisableInterrupts();
    OSThread* self = OSGetCurrentThread();

    if (mutex->thread == self && --mutex->count == 0) {
        HELD_REMOVE(self, mutex);
        mutex->thread = NULL;
        if (self->priority < self->base) {
            self->priority = __OSGetEffectivePriority(self);
        }
        OSWakeupThread(&mutex->queue);
    }

    OSRestoreInterrupts(level);
}

void __OSUnlockAllMutex(OSThread* thread) {
    OSMutex* mutex;

    while (thread->queueMutex.head != NULL) {
        OSMutex* after;
        mutex = thread->queueMutex.head;
        after = mutex->link.next;
        if (after == NULL) {
            thread->queueMutex.tail = NULL;
        } else {
            after->link.prev = NULL;
        }
        thread->queueMutex.head = after;
        mutex->count = 0;
        mutex->thread = NULL;
        OSWakeupThread(&mutex->queue);
    }
}

BOOL OSTryLockMutex(OSMutex* mutex) {
    BOOL level = OSDisableInterrupts();
    OSThread* self = OSGetCurrentThread();
    BOOL locked;

    if (mutex->thread == NULL) {
        mutex->thread = self;
        mutex->count++;
        HELD_PUSH_TAIL(self, mutex);
        locked = TRUE;
    } else if (mutex->thread == self) {
        mutex->count++;
        locked = TRUE;
    } else {
        locked = FALSE;
    }

    OSRestoreInterrupts(level);
    return locked;
}

void OSInitCond(OSCond* cond) {
    OSInitThreadQueue(&cond->queue);
}

void OSWaitCond(OSCond* cond, OSMutex* mutex) {
    BOOL level = OSDisableInterrupts();
    OSThread* self = OSGetCurrentThread();
    s32 count;

    if (mutex->thread == self) {
        count = mutex->count;
        mutex->count = 0;
        HELD_REMOVE(self, mutex);
        mutex->thread = NULL;
        if (self->priority < self->base) {
            self->priority = __OSGetEffectivePriority(self);
        }
        OSDisableScheduler();
        OSWakeupThread(&mutex->queue);
        OSEnableScheduler();
        OSSleepThread(&cond->queue);
        OSLockMutex(mutex);
        mutex->count = count;
    }

    OSRestoreInterrupts(level);
}

void OSSignalCond(OSCond* cond) {
    OSWakeupThread(&cond->queue);
}
