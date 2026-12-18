#include "revolution/os/OSAlarm.h"
#include "revolution/os/OSException.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSReset.h"
#include "revolution/os/OSThread.h"

typedef struct AlarmList {
    OSAlarm* head;
    OSAlarm* tail;
} AlarmList;

void PPCMtdec(u32 value);
void __OSReschedule(void);
BOOL __DVDTestAlarm(const OSAlarm* alarm);

BOOL OnReset(BOOL final, u32 event);
static void DecrementerExceptionHandler(__OSException exception, OSContext* context);

static OSShutdownFunctionInfo ShutdownFunctionInfo = {OnReset, 0xFFFFFFFF};
static AlarmList AlarmQueue;

static void ArmDecrementer(const OSAlarm* alarm) {
    OSTime delta = alarm->fire - __OSGetSystemTime();

    if (delta < 0) {
        PPCMtdec(0);
    } else if (delta < 0x80000000) {
        PPCMtdec((u32)delta);
    } else {
        PPCMtdec(0x7FFFFFFF);
    }
}

void __OSInitAlarm(void) {
    if (__OSGetExceptionHandler(OS_EXCEPTION_DECREMENTER) != DecrementerExceptionHandler) {
        AlarmQueue.head = AlarmQueue.tail = NULL;
        __OSSetExceptionHandler(OS_EXCEPTION_DECREMENTER, DecrementerExceptionHandler);
        OSRegisterShutdownFunction(&ShutdownFunctionInfo);
    }
}

void OSCreateAlarm(OSAlarm* alarm) {
    alarm->handler = NULL;
    alarm->tag = 0;
}

static void InsertAlarm(OSAlarm* alarm, OSTime fire, OSAlarmHandler handler) {
    OSAlarm* next;
    OSAlarm* prev;

    if (0 < alarm->period) {
        OSTime now = __OSGetSystemTime();
        fire = alarm->start;
        if (alarm->start < now) {
            fire += alarm->period * ((now - alarm->start) / alarm->period + 1);
        }
    }

    alarm->handler = handler;
    alarm->fire = fire;

    for (next = AlarmQueue.head; next != NULL; next = next->next) {
        if (next->fire <= fire) {
            continue;
        }

        alarm->prev = next->prev;
        next->prev = alarm;
        alarm->next = next;
        prev = alarm->prev;
        if (prev != NULL) {
            prev->next = alarm;
        } else {
            AlarmQueue.head = alarm;
            ArmDecrementer(alarm);
        }
        return;
    }

    alarm->next = NULL;
    prev = AlarmQueue.tail;
    AlarmQueue.tail = alarm;
    alarm->prev = prev;
    if (prev != NULL) {
        prev->next = alarm;
    } else {
        AlarmQueue.head = AlarmQueue.tail = alarm;
        ArmDecrementer(alarm);
    }
}

void OSSetAlarm(OSAlarm* alarm, OSTime tick, OSAlarmHandler handler) {
    BOOL level = OSDisableInterrupts();

    alarm->period = 0;
    InsertAlarm(alarm, __OSGetSystemTime() + tick, handler);
    OSRestoreInterrupts(level);
}

void OSSetPeriodicAlarm(OSAlarm* alarm, OSTime start, OSTime period, OSAlarmHandler handler) {
    BOOL level = OSDisableInterrupts();

    alarm->period = period;
    alarm->start = __OSTimeToSystemTime(start);
    InsertAlarm(alarm, 0, handler);
    OSRestoreInterrupts(level);
}

void OSCancelAlarm(OSAlarm* alarm) {
    OSAlarm* next;
    BOOL level = OSDisableInterrupts();

    if (alarm->handler == NULL) {
        OSRestoreInterrupts(level);
        return;
    }

    next = alarm->next;
    if (next == NULL) {
        AlarmQueue.tail = alarm->prev;
    } else {
        next->prev = alarm->prev;
    }

    if (alarm->prev != NULL) {
        alarm->prev->next = next;
    } else {
        AlarmQueue.head = next;
        if (next != NULL) {
            ArmDecrementer(next);
        }
    }

    alarm->handler = NULL;
    OSRestoreInterrupts(level);
}

static void DecrementerExceptionCallback(__OSException exception, OSContext* context) {
    OSAlarm* alarm;
    OSAlarm* next;
    OSAlarmHandler handler;
    OSTime now;
    OSContext handlerContext;

    now = __OSGetSystemTime();
    alarm = AlarmQueue.head;
    if (alarm == NULL) {
        OSLoadContext(context);
    }

    if (now < alarm->fire) {
        ArmDecrementer(alarm);
        OSLoadContext(context);
    }

    next = alarm->next;
    AlarmQueue.head = next;
    if (next == NULL) {
        AlarmQueue.tail = NULL;
    } else {
        next->prev = NULL;
    }

    handler = alarm->handler;
    alarm->handler = NULL;
    if (0 < alarm->period) {
        InsertAlarm(alarm, 0, handler);
    }

    if (AlarmQueue.head != NULL) {
        ArmDecrementer(AlarmQueue.head);
    }

    OSDisableScheduler();
    OSClearContext(&handlerContext);
    OSSetCurrentContext(&handlerContext);
    handler(alarm, context);
    OSClearContext(&handlerContext);
    OSSetCurrentContext(context);
    OSEnableScheduler();
    __OSReschedule();
    OSLoadContext(context);
}

static asm void DecrementerExceptionHandler(register __OSException exception, register OSContext* context) {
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
    stwu r1, -8(r1)
    b DecrementerExceptionCallback
}

BOOL OnReset(BOOL final, u32 event) {
    OSAlarm* alarm;
    OSAlarm* next;

    if (final) {
        for (alarm = AlarmQueue.head, next = alarm != NULL ? alarm->next : NULL; alarm != NULL;
             alarm = next, next = alarm != NULL ? alarm->next : NULL) {
            if (!__DVDTestAlarm(alarm)) {
                OSCancelAlarm(alarm);
            }
        }
    }
    return TRUE;
}

void OSSetAlarmUserData(OSAlarm* alarm, void* data) {
    alarm->userData = data;
}

void* OSGetAlarmUserData(const OSAlarm* alarm) {
    return alarm->userData;
}

void __OSCancelAlarmsForUserData(void* data) {
    BOOL level = OSDisableInterrupts();
    OSAlarm* alarm;
    OSAlarm* next;

    for (alarm = AlarmQueue.head, next = alarm != NULL ? alarm->next : NULL; alarm != NULL;
         alarm = next, next = alarm != NULL ? alarm->next : NULL) {
        if (alarm->tag == 0xFFFFFFFF && alarm->userData == data) {
            OSCancelAlarm(alarm);
        }
    }

    OSRestoreInterrupts(level);
}
