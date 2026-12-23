#ifndef REVOLUTION_DSP_H
#define REVOLUTION_DSP_H

#include "revolution/os/OSTime.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DSP_TASK_INIT 0
#define DSP_TASK_RUN 1
#define DSP_TASK_YIELD 2
#define DSP_TASK_DONE 3

#define DSP_TASK_ATTACHED 1
#define DSP_TASK_CANCEL 2

struct DSPTaskInfo;
typedef void (*DSPCallback)(struct DSPTaskInfo* task);

// A program for the sound processor. The tasks form a list in order of priority, the lowest number first.
typedef struct DSPTaskInfo {
    volatile u32 state;
    volatile u32 priority;
    volatile u32 flags;
    u16* iramAddr;
    u32 iramLength;
    u32 iramDspAddr;
    u16* dramAddr;
    u32 dramLength;
    u32 dramDspAddr;
    u16 initVector;
    u16 resumeVector;
    DSPCallback initCallback;
    DSPCallback resumeCallback;
    DSPCallback doneCallback;
    DSPCallback requestCallback;
    struct DSPTaskInfo* next;
    struct DSPTaskInfo* prev;
    OSTime contextTime;
    OSTime taskTime;
} DSPTaskInfo;

u32 DSPCheckMailToDSP(void);
u32 DSPCheckMailFromDSP(void);
u32 DSPReadMailFromDSP(void);
void DSPSendMailToDSP(u32 mail);
void DSPInit(void);
BOOL DSPCheckInit(void);
DSPTaskInfo* DSPAddTask(DSPTaskInfo* task);
DSPTaskInfo* DSPAssertTask(DSPTaskInfo* task);

#ifdef __cplusplus
}
#endif

#endif
