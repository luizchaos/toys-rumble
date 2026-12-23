#ifndef REVOLUTION_DSP_DSPINTERNAL_H
#define REVOLUTION_DSP_DSPINTERNAL_H

#include "revolution/dsp.h"
#include "revolution/os/OSContext.h"
#include "revolution/os/OSInterrupt.h"

#ifdef __cplusplus
extern "C" {
#endif

// Index in DSP_REGS and bits of the control register
#define DSP_CONTROL 5
#define DSP_CONTROL_HALT 0x004
#define DSP_CONTROL_ASSERT_INTERRUPT 0x002
#define DSP_CONTROL_AI_INTERRUPT 0x008
#define DSP_CONTROL_AR_INTERRUPT 0x020
#define DSP_CONTROL_DSP_INTERRUPT 0x080
#define DSP_CONTROL_RESET_DONE 0x800

// The interrupt flags are cleared by writing 1, so they have to go as 0 when changing something else
#define DSP_CONTROL_INTERRUPTS (DSP_CONTROL_AI_INTERRUPT | DSP_CONTROL_AR_INTERRUPT | DSP_CONTROL_DSP_INTERRUPT)

extern DSPTaskInfo* __DSP_curr_task;
extern DSPTaskInfo* __DSP_first_task;
extern DSPTaskInfo* __DSP_last_task;
extern DSPTaskInfo* __DSP_tmp_task;
extern DSPTaskInfo* __DSP_rude_task;
extern BOOL __DSP_rude_task_pending;

void __DSP_debug_printf(const char* format, ...);

void __DSPHandler(__OSInterrupt interrupt, OSContext* context);
void __DSP_exec_task(DSPTaskInfo* current, DSPTaskInfo* next);
void __DSP_boot_task(DSPTaskInfo* task);
void __DSP_add_task(DSPTaskInfo* task);
void __DSP_insert_task(DSPTaskInfo* task);
void __DSP_remove_task(DSPTaskInfo* task);

#ifdef __cplusplus
}
#endif

#endif
