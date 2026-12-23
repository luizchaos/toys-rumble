#include "revolution/dsp/DSPInternal.h"
#include "revolution/hw_regs.h"
#include "revolution/os/OSBoot.h"

// Indexes in DSP_REGS. The highest bit of each mailbox tells that there is a message in it.
#define MAIL_TO_DSP_HIGH 0
#define MAIL_TO_DSP_LOW 1
#define MAIL_FROM_DSP_HIGH 2
#define MAIL_FROM_DSP_LOW 3

#define DSP_INTERRUPT 7
#define DSP_INTERRUPT_MASK (0x80000000u >> DSP_INTERRUPT)

const char* __DSPVersion = "<< RVL_SDK - DSP \trelease build: Feb 27 2009 10:01:57 (0x4302_145) >>";
static BOOL __DSP_init_flag = FALSE;

u32 DSPCheckMailToDSP(void) {
    return (DSP_REGS[MAIL_TO_DSP_HIGH] >> 15) & 1;
}

u32 DSPCheckMailFromDSP(void) {
    return (DSP_REGS[MAIL_FROM_DSP_HIGH] >> 15) & 1;
}

u32 DSPReadMailFromDSP(void) {
    return (DSP_REGS[MAIL_FROM_DSP_HIGH] << 16) | DSP_REGS[MAIL_FROM_DSP_LOW];
}

void DSPSendMailToDSP(u32 mail) {
    DSP_REGS[MAIL_TO_DSP_HIGH] = (u16)(mail >> 16);
    DSP_REGS[MAIL_TO_DSP_LOW] = (u16)mail;
}

static void DSPAssertInt(void) {
    BOOL enabled;
    u16 control;

    enabled = OSDisableInterrupts();
    control = DSP_REGS[DSP_CONTROL];
    control = (u16)((control & ~DSP_CONTROL_INTERRUPTS) | DSP_CONTROL_ASSERT_INTERRUPT);
    DSP_REGS[DSP_CONTROL] = control;
    OSRestoreInterrupts(enabled);
}

void DSPInit(void) {
    BOOL enabled;
    u16 control;

    __DSP_debug_printf("DSPInit(): Build Date: %s %s\n", "Feb 27 2009", "10:01:57");
    if (__DSP_init_flag == TRUE) {
        return;
    }

    OSRegisterVersion(__DSPVersion);

    enabled = OSDisableInterrupts();
    __OSSetInterruptHandler(DSP_INTERRUPT, __DSPHandler);
    __OSUnmaskInterrupts(DSP_INTERRUPT_MASK);

    control = DSP_REGS[DSP_CONTROL];
    control = (u16)((control & ~DSP_CONTROL_INTERRUPTS) | DSP_CONTROL_RESET_DONE);
    DSP_REGS[DSP_CONTROL] = control;

    control = DSP_REGS[DSP_CONTROL];
    control = (u16)(control & ~(DSP_CONTROL_INTERRUPTS | DSP_CONTROL_HALT));
    DSP_REGS[DSP_CONTROL] = control;

    __DSP_first_task = __DSP_last_task = __DSP_curr_task = __DSP_tmp_task = NULL;
    __DSP_init_flag = TRUE;
    OSRestoreInterrupts(enabled);
}

BOOL DSPCheckInit(void) {
    return __DSP_init_flag;
}

DSPTaskInfo* DSPAddTask(DSPTaskInfo* task) {
    BOOL enabled;

    enabled = OSDisableInterrupts();
    __DSP_insert_task(task);
    task->state = DSP_TASK_INIT;
    task->flags = DSP_TASK_ATTACHED;
    OSRestoreInterrupts(enabled);

    if (task == __DSP_first_task) {
        __DSP_boot_task(task);
    }
    return task;
}

// Asks for a task to run right away, as long as it does not come after the current one
DSPTaskInfo* DSPAssertTask(DSPTaskInfo* task) {
    BOOL enabled;

    enabled = OSDisableInterrupts();

    if (__DSP_curr_task == task) {
        __DSP_rude_task = task;
        __DSP_rude_task_pending = TRUE;
        OSRestoreInterrupts(enabled);
        return task;
    }

    if (task->priority < __DSP_curr_task->priority) {
        __DSP_rude_task = task;
        __DSP_rude_task_pending = TRUE;
        if (__DSP_curr_task->state == DSP_TASK_RUN) {
            DSPAssertInt();
        }
        OSRestoreInterrupts(enabled);
        return task;
    }

    OSRestoreInterrupts(enabled);
    return NULL;
}
