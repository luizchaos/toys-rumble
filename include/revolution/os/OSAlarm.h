#ifndef REVOLUTION_OS_OSALARM_H
#define REVOLUTION_OS_OSALARM_H

#include "revolution/os/OSContext.h"
#include "revolution/os/OSTime.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OSAlarm OSAlarm;
typedef void (*OSAlarmHandler)(OSAlarm* alarm, OSContext* context);

struct OSAlarm {
    OSAlarmHandler handler;
    u32 tag;
    OSTime fire;
    OSAlarm* prev;
    OSAlarm* next;
    OSTime period;
    OSTime start;
    void* userData;
};

void __OSInitAlarm(void);
void OSCreateAlarm(OSAlarm* alarm);
void OSSetAlarm(OSAlarm* alarm, OSTime tick, OSAlarmHandler handler);
void OSSetPeriodicAlarm(OSAlarm* alarm, OSTime start, OSTime period, OSAlarmHandler handler);
void OSCancelAlarm(OSAlarm* alarm);
void OSSetAlarmUserData(OSAlarm* alarm, void* data);
void* OSGetAlarmUserData(const OSAlarm* alarm);
void __OSCancelAlarmsForUserData(void* data);

#ifdef __cplusplus
}
#endif

#endif
