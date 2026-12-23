#include "revolution/os/OSAlarm.h"
#include "revolution/os/OSContext.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSException.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSMutex.h"
#include "revolution/os/OSThread.h"

#define OS_FPU_CONTEXT (*(OSContext**)0x800000D8)
#define OS_ACTIVE_THREADS (*(OSThreadQueue*)0x800000DC)
#define OS_CURRENT_THREAD (*(OSThread**)0x800000E4)

#define FPSCR_ENABLE_BITS 0xF8
#define FPSCR_VE_DEFAULT 0x4
#define MSR_FE0_FE1 0x900

#define PRIORITY_BIT(priority) (1 << (OS_PRIORITY_MAX - (priority)))

#define INIT_QUEUE(queue) ((queue)->head = (queue)->tail = NULL)

#define ADD_TAIL(queue, thread, link)                                                                                  \
    do {                                                                                                               \
        OSThread* prev = (queue)->tail;                                                                                \
        if (prev == NULL) {                                                                                            \
            (queue)->head = (thread);                                                                                  \
        } else {                                                                                                       \
            prev->link.next = (thread);                                                                                \
        }                                                                                                              \
        (thread)->link.prev = prev;                                                                                    \
        (thread)->link.next = NULL;                                                                                    \
        (queue)->tail = (thread);                                                                                      \
    } while (0)

#define ADD_BY_PRIORITY(queue, thread, link)                                                                           \
    do {                                                                                                               \
        OSThread* next;                                                                                                \
        OSThread* prev;                                                                                                \
        for (next = (queue)->head; next != NULL && next->priority <= (thread)->priority; next = next->link.next) {     \
        }                                                                                                              \
        if (next == NULL) {                                                                                            \
            ADD_TAIL(queue, thread, link);                                                                             \
        } else {                                                                                                       \
            (thread)->link.next = next;                                                                                \
            prev = next->link.prev;                                                                                    \
            next->link.prev = (thread);                                                                                \
            (thread)->link.prev = prev;                                                                                \
            if (prev == NULL) {                                                                                        \
                (queue)->head = (thread);                                                                              \
            } else {                                                                                                   \
                prev->link.next = (thread);                                                                            \
            }                                                                                                          \
        }                                                                                                              \
    } while (0)

#define REMOVE_ITEM(queue, thread, link)                                                                               \
    do {                                                                                                               \
        OSThread* next = (thread)->link.next;                                                                          \
        OSThread* prev = (thread)->link.prev;                                                                          \
        if (next == NULL) {                                                                                            \
            (queue)->tail = prev;                                                                                      \
        } else {                                                                                                       \
            next->link.prev = prev;                                                                                    \
        }                                                                                                              \
        if (prev == NULL) {                                                                                            \
            (queue)->head = next;                                                                                      \
        } else {                                                                                                       \
            prev->link.next = next;                                                                                    \
        }                                                                                                              \
    } while (0)

#define REMOVE_HEAD(queue, thread, link)                                                                               \
    do {                                                                                                               \
        OSThread* next;                                                                                                \
        (thread) = (queue)->head;                                                                                      \
        next = (thread)->link.next;                                                                                    \
        if (next == NULL) {                                                                                            \
            (queue)->tail = NULL;                                                                                      \
        } else {                                                                                                       \
            next->link.prev = NULL;                                                                                    \
        }                                                                                                              \
        (queue)->head = next;                                                                                          \
    } while (0)

extern u8 _stack_addr[];
extern u8 _stack_end[];

static void DefaultSwitchThreadCallback(OSThread* from, OSThread* to);

OSThread IdleThread;
static OSContext IdleContext;
static OSThreadQueue RunQueue[OS_PRIORITY_MAX + 1];
static OSThread DefaultThread;

static volatile u32 RunQueueBits;
static volatile BOOL RunQueueHint;
static volatile s32 Reschedule;

static OSSwitchThreadCallback SwitchThreadCallback = DefaultSwitchThreadCallback;

static void DefaultSwitchThreadCallback(OSThread* from, OSThread* to) {}

static void OSClearStack(u8 val) {
    u32 sp;
    u32* word;
    u32 pattern;

    pattern = (val << 24) | (val << 16) | (val << 8) | val;
    sp = OSGetStackPointer();
    for (word = OSGetCurrentThread()->stackEnd + 1; word < (u32*)sp; word++) {
        *word = pattern;
    }
}

void __OSThreadInit(void) {
    OSThread* thread = &DefaultThread;
    int priority;

    thread->state = OS_THREAD_STATE_RUNNING;
    thread->attr = OS_THREAD_ATTR_DETACH;
    thread->priority = thread->base = 16;
    thread->suspend = 0;
    thread->val = (void*)0xFFFFFFFF;
    thread->mutex = NULL;
    OSInitThreadQueue(&thread->queueJoin);
    INIT_QUEUE(&thread->queueMutex);

    OS_FPU_CONTEXT = &thread->context;
    OSClearContext(&thread->context);
    OSSetCurrentContext(&thread->context);
    thread->stackBase = _stack_addr;
    thread->stackEnd = (u32*)_stack_end;
    *thread->stackEnd = OS_THREAD_STACK_MAGIC;

    SwitchThreadCallback(OS_CURRENT_THREAD, thread);
    OS_CURRENT_THREAD = thread;
    OSClearStack(0);

    RunQueueBits = 0;
    RunQueueHint = FALSE;
    for (priority = OS_PRIORITY_MIN; priority <= OS_PRIORITY_MAX; priority++) {
        OSInitThreadQueue(&RunQueue[priority]);
    }

    OSInitThreadQueue(&OS_ACTIVE_THREADS);
    ADD_TAIL(&OS_ACTIVE_THREADS, thread, linkActive);
    OSClearContext(&IdleContext);
    Reschedule = 0;
}

void OSInitThreadQueue(OSThreadQueue* queue) {
    INIT_QUEUE(queue);
}

OSThread* OSGetCurrentThread(void) {
    return OS_CURRENT_THREAD;
}

static BOOL IsSuspended(s32 suspend) {
    return suspend > 0 ? TRUE : FALSE;
}

BOOL OSIsThreadSuspended(OSThread* thread) {
    return IsSuspended(thread->suspend);
}

BOOL OSIsThreadTerminated(OSThread* thread) {
    return (thread->state == OS_THREAD_STATE_MORIBUND || thread->state == OS_THREAD_STATE_EXITED) ? TRUE : FALSE;
}

static BOOL IsActive(OSThread* thread) {
    OSThread* active;

    if (thread->state == OS_THREAD_STATE_EXITED) {
        return FALSE;
    }

    for (active = OS_ACTIVE_THREADS.head; active != NULL; active = active->linkActive.next) {
        if (thread == active) {
            return TRUE;
        }
    }
    return FALSE;
}

s32 OSDisableScheduler(void) {
    BOOL level;
    s32 count;

    level = OSDisableInterrupts();
    count = Reschedule++;
    OSRestoreInterrupts(level);
    return count;
}

s32 OSEnableScheduler(void) {
    BOOL level;
    s32 count;

    level = OSDisableInterrupts();
    count = Reschedule--;
    OSRestoreInterrupts(level);
    return count;
}

static void SetRun(OSThread* thread) {
    thread->queue = &RunQueue[thread->priority];
    ADD_TAIL(thread->queue, thread, link);
    RunQueueBits |= PRIORITY_BIT(thread->priority);
    RunQueueHint = TRUE;
}

#pragma dont_inline on
void UnsetRun(OSThread* thread) {
    OSThreadQueue* queue;

    queue = thread->queue;
    REMOVE_ITEM(queue, thread, link);
    if (queue->head == NULL) {
        RunQueueBits &= ~PRIORITY_BIT(thread->priority);
    }
    thread->queue = NULL;
}
#pragma dont_inline reset

OSPriority __OSGetEffectivePriority(OSThread* thread) {
    OSPriority priority;
    OSMutex* mutex;
    OSThread* blocked;

    priority = thread->base;
    for (mutex = thread->queueMutex.head; mutex != NULL; mutex = mutex->link.next) {
        blocked = mutex->queue.head;
        if (blocked != NULL && blocked->priority < priority) {
            priority = blocked->priority;
        }
    }
    return priority;
}

static OSThread* SetEffectivePriority(OSThread* thread, OSPriority priority) {
    switch (thread->state) {
    case OS_THREAD_STATE_READY:
        UnsetRun(thread);
        thread->priority = priority;
        SetRun(thread);
        break;
    case OS_THREAD_STATE_WAITING:
        REMOVE_ITEM(thread->queue, thread, link);
        thread->priority = priority;
        ADD_BY_PRIORITY(thread->queue, thread, link);
        if (thread->mutex != NULL) {
            return thread->mutex->thread;
        }
        break;
    case OS_THREAD_STATE_RUNNING:
        RunQueueHint = TRUE;
        thread->priority = priority;
        break;
    }
    return NULL;
}

static void UpdatePriority(OSThread* thread) {
    OSPriority priority;

    do {
        if (thread->suspend > 0) {
            break;
        }
        priority = __OSGetEffectivePriority(thread);
        if (thread->priority == priority) {
            break;
        }
        thread = SetEffectivePriority(thread, priority);
    } while (thread != NULL);
}

void __OSPromoteThread(OSThread* thread, OSPriority priority) {
    do {
        if (thread->suspend > 0 || thread->priority <= priority) {
            break;
        }
        thread = SetEffectivePriority(thread, priority);
    } while (thread != NULL);
}

static void SetCurrentThread(OSThread* thread) {
    SwitchThreadCallback(OS_CURRENT_THREAD, thread);
    OS_CURRENT_THREAD = thread;
}

static OSThread* SelectThread(BOOL yield) {
    OSContext* currentContext;
    OSThread* currentThread;
    OSThread* nextThread;
    OSPriority priority;
    OSThreadQueue* queue;

    if (Reschedule > 0) {
        return NULL;
    }

    currentContext = OSGetCurrentContext();
    currentThread = OSGetCurrentThread();
    if (currentContext != &currentThread->context) {
        return NULL;
    }

    if (currentThread != NULL) {
        if (currentThread->state == OS_THREAD_STATE_RUNNING) {
            if (!yield) {
                priority = __cntlzw(RunQueueBits);
                if (currentThread->priority <= priority) {
                    return NULL;
                }
            }
            currentThread->state = OS_THREAD_STATE_READY;
            SetRun(currentThread);
        }

        if (!(currentThread->context.state & OS_CONTEXT_STATE_EXC) && OSSaveContext(&currentThread->context)) {
            return NULL;
        }
    }

    if (RunQueueBits == 0) {
        SetCurrentThread(NULL);
        OSSetCurrentContext(&IdleContext);
        do {
            OSEnableInterrupts();
            while (RunQueueBits == 0) {
            }
            OSDisableInterrupts();
        } while (RunQueueBits == 0);
        OSClearContext(&IdleContext);
    }

    RunQueueHint = FALSE;

    priority = __cntlzw(RunQueueBits);
    queue = &RunQueue[priority];
    REMOVE_HEAD(queue, nextThread, link);
    if (queue->head == NULL) {
        RunQueueBits &= ~PRIORITY_BIT(priority);
    }

    nextThread->queue = NULL;
    nextThread->state = OS_THREAD_STATE_RUNNING;
    SetCurrentThread(nextThread);
    OSSetCurrentContext(&nextThread->context);
    OSLoadContext(&nextThread->context);
    return nextThread;
}

void __OSReschedule(void) {
    if (!RunQueueHint) {
        return;
    }
    SelectThread(FALSE);
}

void OSYieldThread(void) {
    BOOL level;

    level = OSDisableInterrupts();
    SelectThread(TRUE);
    OSRestoreInterrupts(level);
}

BOOL OSCreateThread(OSThread* thread, OSThreadFunc func, void* arg, void* stackBase, u32 stackSize, OSPriority priority,
                    u16 attr) {
    BOOL level;
    u32 sp;
    int i;

    if (!(OS_PRIORITY_MIN <= priority && priority <= OS_PRIORITY_MAX)) {
        return FALSE;
    }

    thread->state = OS_THREAD_STATE_READY;
    thread->attr = attr & OS_THREAD_ATTR_DETACH;
    thread->priority = thread->base = priority;
    thread->suspend = 1;
    thread->val = (void*)0xFFFFFFFF;
    thread->mutex = NULL;
    OSInitThreadQueue(&thread->queueJoin);
    INIT_QUEUE(&thread->queueMutex);

    sp = (u32)stackBase & ~7;
    sp -= 8;
    ((u32*)sp)[0] = 0;
    ((u32*)sp)[1] = 0;
    OSInitContext(&thread->context, (u32)func, sp);
    thread->context.lr = (u32)OSExitThread;
    thread->context.gpr[3] = (u32)arg;

    thread->stackBase = stackBase;
    thread->stackEnd = (u32*)((u32)stackBase - stackSize);
    *thread->stackEnd = OS_THREAD_STACK_MAGIC;
    thread->error = 0;
    thread->specific[0] = NULL;
    thread->specific[1] = NULL;

    level = OSDisableInterrupts();
    if (__OSErrorTable[OS_ERROR_FLOATING_POINT] != NULL) {
        thread->context.srr1 |= MSR_FE0_FE1;
        thread->context.state |= OS_CONTEXT_STATE_FPSAVED;
        thread->context.fpscr = (__OSFpscrEnableBits & FPSCR_ENABLE_BITS) | FPSCR_VE_DEFAULT;
        for (i = 0; i < 32; i++) {
            *(u64*)&thread->context.fpr[i] = 0xFFFFFFFFFFFFFFFFLL;
            *(u64*)&thread->context.psf[i] = 0xFFFFFFFFFFFFFFFFLL;
        }
    }
    ADD_TAIL(&OS_ACTIVE_THREADS, thread, linkActive);
    OSRestoreInterrupts(level);
    return TRUE;
}

void OSExitThread(void* val) {
    BOOL level;
    OSThread* thread;

    level = OSDisableInterrupts();
    thread = OSGetCurrentThread();
    OSClearContext(&thread->context);

    if (thread->attr & OS_THREAD_ATTR_DETACH) {
        REMOVE_ITEM(&OS_ACTIVE_THREADS, thread, linkActive);
        thread->state = OS_THREAD_STATE_EXITED;
    } else {
        thread->state = OS_THREAD_STATE_MORIBUND;
        thread->val = val;
    }

    __OSUnlockAllMutex(thread);
    OSWakeupThread(&thread->queueJoin);
    RunQueueHint = TRUE;
    __OSReschedule();
    OSRestoreInterrupts(level);
}

void OSCancelThread(OSThread* thread) {
    BOOL level;

    level = OSDisableInterrupts();
    __OSCancelAlarmsForUserData(thread);

    switch (thread->state) {
    case OS_THREAD_STATE_READY:
        if (!(thread->suspend > 0)) {
            UnsetRun(thread);
        }
        break;
    case OS_THREAD_STATE_RUNNING:
        RunQueueHint = TRUE;
        break;
    case OS_THREAD_STATE_WAITING:
        REMOVE_ITEM(thread->queue, thread, link);
        thread->queue = NULL;
        if (!(thread->suspend > 0) && thread->mutex != NULL) {
            UpdatePriority(thread->mutex->thread);
        }
        break;
    default:
        OSRestoreInterrupts(level);
        return;
    }

    OSClearContext(&thread->context);
    if (thread->attr & OS_THREAD_ATTR_DETACH) {
        REMOVE_ITEM(&OS_ACTIVE_THREADS, thread, linkActive);
        thread->state = OS_THREAD_STATE_EXITED;
    } else {
        thread->state = OS_THREAD_STATE_MORIBUND;
    }

    __OSUnlockAllMutex(thread);
    OSWakeupThread(&thread->queueJoin);
    __OSReschedule();
    OSRestoreInterrupts(level);
}

BOOL OSJoinThread(OSThread* thread, void** val) {
    BOOL level;

    level = OSDisableInterrupts();

    if (!(thread->attr & OS_THREAD_ATTR_DETACH) && thread->state != OS_THREAD_STATE_MORIBUND &&
        thread->queueJoin.head == NULL) {
        OSSleepThread(&thread->queueJoin);
        if (!IsActive(thread)) {
            OSRestoreInterrupts(level);
            return FALSE;
        }
    }

    if (thread->state == OS_THREAD_STATE_MORIBUND) {
        if (val != NULL) {
            *val = thread->val;
        }
        REMOVE_ITEM(&OS_ACTIVE_THREADS, thread, linkActive);
        thread->state = OS_THREAD_STATE_EXITED;
        OSRestoreInterrupts(level);
        return TRUE;
    }

    OSRestoreInterrupts(level);
    return FALSE;
}

s32 OSResumeThread(OSThread* thread) {
    BOOL level;
    s32 suspendCount;

    level = OSDisableInterrupts();
    suspendCount = thread->suspend--;

    if (thread->suspend < 0) {
        thread->suspend = 0;
    } else if (thread->suspend == 0) {
        switch (thread->state) {
        case OS_THREAD_STATE_READY:
            thread->priority = __OSGetEffectivePriority(thread);
            SetRun(thread);
            break;
        case OS_THREAD_STATE_WAITING:
            REMOVE_ITEM(thread->queue, thread, link);
            thread->priority = __OSGetEffectivePriority(thread);
            ADD_BY_PRIORITY(thread->queue, thread, link);
            if (thread->mutex != NULL) {
                UpdatePriority(thread->mutex->thread);
            }
            break;
        }
        __OSReschedule();
    }

    OSRestoreInterrupts(level);
    return suspendCount;
}

s32 OSSuspendThread(OSThread* thread) {
    BOOL level;
    s32 suspendCount;

    level = OSDisableInterrupts();
    suspendCount = thread->suspend++;

    if (suspendCount == 0) {
        switch (thread->state) {
        case OS_THREAD_STATE_RUNNING:
            RunQueueHint = TRUE;
            thread->state = OS_THREAD_STATE_READY;
            break;
        case OS_THREAD_STATE_READY:
            UnsetRun(thread);
            break;
        case OS_THREAD_STATE_WAITING:
            REMOVE_ITEM(thread->queue, thread, link);
            thread->priority = OS_PRIORITY_IDLE;
            ADD_TAIL(thread->queue, thread, link);
            if (thread->mutex != NULL) {
                UpdatePriority(thread->mutex->thread);
            }
            break;
        }
        __OSReschedule();
    }

    OSRestoreInterrupts(level);
    return suspendCount;
}

void OSSleepThread(OSThreadQueue* queue) {
    BOOL level;
    OSThread* thread;

    level = OSDisableInterrupts();
    thread = OSGetCurrentThread();
    thread->state = OS_THREAD_STATE_WAITING;
    thread->queue = queue;
    ADD_BY_PRIORITY(queue, thread, link);
    RunQueueHint = TRUE;
    __OSReschedule();
    OSRestoreInterrupts(level);
}

void OSWakeupThread(OSThreadQueue* queue) {
    BOOL level;
    OSThread* thread;

    level = OSDisableInterrupts();
    while (queue->head != NULL) {
        REMOVE_HEAD(queue, thread, link);
        thread->state = OS_THREAD_STATE_READY;
        if (!(thread->suspend > 0)) {
            SetRun(thread);
        }
    }
    __OSReschedule();
    OSRestoreInterrupts(level);
}
