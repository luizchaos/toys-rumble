#include "revolution/dsp/DSPInternal.h"
#include "revolution/hw_regs.h"

// Messages from the DSP
#define MAIL_TASK_INIT 0xDCD10000
#define MAIL_TASK_RESUME 0xDCD10001
#define MAIL_TASK_YIELD 0xDCD10002
#define MAIL_TASK_DONE 0xDCD10003
#define MAIL_TASK_REQUEST 0xDCD10004

// Answers to a task that yielded or ended
#define MAIL_SWITCH_TASK 0xCDD10001
#define MAIL_RESET 0xCDD10002
#define MAIL_CONTINUE 0xCDD10003

// Messages for the boot program of the DSP. Each is followed by its value.
#define MAIL_BOOT_IRAM_ADDR 0x80F3A001
#define MAIL_BOOT_IRAM_LENGTH 0x80F3A002
#define MAIL_BOOT_DRAM_LENGTH 0x80F3B002
#define MAIL_BOOT_IRAM_DSP_ADDR 0x80F3C002
#define MAIL_BOOT_START_VECTOR 0x80F3D001

DSPTaskInfo* __DSP_curr_task;
DSPTaskInfo* __DSP_first_task;
DSPTaskInfo* __DSP_last_task;
DSPTaskInfo* __DSP_tmp_task;
DSPTaskInfo* __DSP_rude_task;
BOOL __DSP_rude_task_pending;

static inline void SendMail(u32 mail) {
    DSPSendMailToDSP(mail);
    while (DSPCheckMailToDSP()) {}
}

void __DSPHandler(__OSInterrupt interrupt, OSContext* context) {
    OSContext callbackContext;
    u16 control;
    u32 mail;

    control = DSP_REGS[DSP_CONTROL];
    control = (u16)((control & ~(DSP_CONTROL_AI_INTERRUPT | DSP_CONTROL_AR_INTERRUPT)) | DSP_CONTROL_DSP_INTERRUPT);
    DSP_REGS[DSP_CONTROL] = control;

    OSClearContext(&callbackContext);
    OSSetCurrentContext(&callbackContext);

    while (!DSPCheckMailFromDSP()) {}
    mail = DSPReadMailFromDSP();

    // A canceled task ends the next time it yields
    if ((__DSP_curr_task->flags & DSP_TASK_CANCEL) && mail == MAIL_TASK_YIELD) {
        mail = MAIL_TASK_DONE;
    }

    switch (mail) {
        case MAIL_TASK_INIT:
            __DSP_curr_task->state = DSP_TASK_RUN;
            if (__DSP_curr_task->initCallback != NULL) {
                __DSP_curr_task->initCallback(__DSP_curr_task);
            }
            break;

        case MAIL_TASK_RESUME:
            __DSP_curr_task->state = DSP_TASK_RUN;
            if (__DSP_curr_task->resumeCallback != NULL) {
                __DSP_curr_task->resumeCallback(__DSP_curr_task);
            }
            break;

        case MAIL_TASK_YIELD:
            // Goes to the task asked by DSPAssertTask, or else to the next one, starting over after the last
            if (__DSP_rude_task_pending) {
                if (__DSP_curr_task == __DSP_rude_task) {
                    SendMail(MAIL_CONTINUE);
                    __DSP_rude_task = NULL;
                    __DSP_rude_task_pending = FALSE;
                    if (__DSP_curr_task->resumeCallback != NULL) {
                        __DSP_curr_task->resumeCallback(__DSP_curr_task);
                    }
                } else {
                    SendMail(MAIL_SWITCH_TASK);
                    __DSP_exec_task(__DSP_curr_task, __DSP_rude_task);
                    __DSP_curr_task->state = DSP_TASK_YIELD;
                    __DSP_curr_task = __DSP_rude_task;
                    __DSP_rude_task = NULL;
                    __DSP_rude_task_pending = FALSE;
                }
            } else if (__DSP_curr_task->next == NULL) {
                if (__DSP_curr_task == __DSP_first_task) {
                    SendMail(MAIL_CONTINUE);
                    if (__DSP_curr_task->resumeCallback != NULL) {
                        __DSP_curr_task->resumeCallback(__DSP_curr_task);
                    }
                } else {
                    SendMail(MAIL_SWITCH_TASK);
                    __DSP_exec_task(__DSP_curr_task, __DSP_first_task);
                    __DSP_curr_task->state = DSP_TASK_YIELD;
                    __DSP_curr_task = __DSP_first_task;
                }
            } else {
                SendMail(MAIL_SWITCH_TASK);
                __DSP_exec_task(__DSP_curr_task, __DSP_curr_task->next);
                __DSP_curr_task->state = DSP_TASK_YIELD;
                __DSP_curr_task = __DSP_curr_task->next;
            }
            break;

        case MAIL_TASK_DONE:
            if (__DSP_rude_task_pending) {
                if (__DSP_curr_task != __DSP_rude_task) {
                    if (__DSP_curr_task->doneCallback != NULL) {
                        __DSP_curr_task->doneCallback(__DSP_curr_task);
                    }
                    SendMail(MAIL_SWITCH_TASK);
                    __DSP_exec_task(NULL, __DSP_rude_task);
                    __DSP_remove_task(__DSP_curr_task);
                    __DSP_curr_task = __DSP_rude_task;
                    __DSP_rude_task = NULL;
                    __DSP_rude_task_pending = FALSE;
                    break;
                }
                __DSP_rude_task = NULL;
                __DSP_rude_task_pending = FALSE;
            }

            if (__DSP_curr_task->next == NULL) {
                if (__DSP_curr_task == __DSP_first_task) {
                    // It was the only one
                    if (__DSP_curr_task->doneCallback != NULL) {
                        __DSP_curr_task->doneCallback(__DSP_curr_task);
                    }
                    SendMail(MAIL_RESET);
                    __DSP_curr_task->state = DSP_TASK_DONE;
                    __DSP_remove_task(__DSP_curr_task);
                } else {
                    if (__DSP_curr_task->doneCallback != NULL) {
                        __DSP_curr_task->doneCallback(__DSP_curr_task);
                    }
                    SendMail(MAIL_SWITCH_TASK);
                    __DSP_curr_task->state = DSP_TASK_DONE;
                    __DSP_exec_task(NULL, __DSP_first_task);
                    __DSP_curr_task = __DSP_first_task;
                    __DSP_remove_task(__DSP_last_task);
                }
            } else {
                if (__DSP_curr_task->doneCallback != NULL) {
                    __DSP_curr_task->doneCallback(__DSP_curr_task);
                }
                SendMail(MAIL_SWITCH_TASK);
                __DSP_curr_task->state = DSP_TASK_DONE;
                __DSP_exec_task(NULL, __DSP_curr_task->next);
                __DSP_curr_task = __DSP_curr_task->next;
                __DSP_remove_task(__DSP_curr_task->prev);
            }
            break;

        case MAIL_TASK_REQUEST:
            if (__DSP_curr_task->requestCallback != NULL) {
                __DSP_curr_task->requestCallback(__DSP_curr_task);
            }
            break;

        default:
            break;
    }

    OSClearContext(&callbackContext);
    OSSetCurrentContext(context);
}

// Tells the DSP where to save the memory of the current task, if it goes on later, and where to load the next one from
void __DSP_exec_task(DSPTaskInfo* current, DSPTaskInfo* next) {
    if (current != NULL) {
        SendMail((u32)current->dramAddr);
        SendMail(current->dramLength);
        SendMail(current->dramDspAddr);
    } else {
        SendMail(0);
        SendMail(0);
        SendMail(0);
    }

    SendMail((u32)next->iramAddr);
    SendMail(next->iramLength);
    SendMail(next->iramDspAddr);

    if (next->state == DSP_TASK_INIT) {
        SendMail(next->initVector);
        SendMail(0);
        SendMail(0);
        SendMail(0);
    } else {
        SendMail(next->resumeVector);
        SendMail((u32)next->dramAddr);
        SendMail(next->dramLength);
        SendMail(next->dramDspAddr);
    }
}

void __DSP_boot_task(DSPTaskInfo* task) {
    volatile u32 mail;

    while (!DSPCheckMailFromDSP()) {}
    mail = DSPReadMailFromDSP();

    SendMail(MAIL_BOOT_IRAM_ADDR);
    SendMail((u32)task->iramAddr);
    SendMail(MAIL_BOOT_IRAM_DSP_ADDR);
    SendMail(task->iramDspAddr & 0xFFFF);
    SendMail(MAIL_BOOT_IRAM_LENGTH);
    SendMail(task->iramLength);
    SendMail(MAIL_BOOT_DRAM_LENGTH);
    SendMail(0);
    SendMail(MAIL_BOOT_START_VECTOR);
    SendMail(task->initVector);

    __DSP_debug_printf("DSP is booting task: 0x%08X\n", task);
    __DSP_debug_printf("__DSP_boot_task()  : IRAM MMEM ADDR: 0x%08X\n", task->iramAddr);
    __DSP_debug_printf("__DSP_boot_task()  : IRAM DSP ADDR : 0x%08X\n", task->iramDspAddr);
    __DSP_debug_printf("__DSP_boot_task()  : IRAM LENGTH   : 0x%08X\n", task->iramLength);
    __DSP_debug_printf("__DSP_boot_task()  : DRAM MMEM ADDR: 0x%08X\n", task->dramLength);
    __DSP_debug_printf("__DSP_boot_task()  : Start Vector  : 0x%08X\n", task->initVector);
}

// Puts a task at the end of the list, without looking at its priority. Nothing calls it.
void __DSP_add_task(DSPTaskInfo* task) {
    if (__DSP_last_task == NULL) {
        __DSP_first_task = __DSP_last_task = __DSP_curr_task = task;
        task->next = task->prev = NULL;
    } else {
        __DSP_last_task->next = task;
        task->next = NULL;
        task->prev = __DSP_last_task;
        __DSP_last_task = task;
    }
    __DSP_debug_printf("__DSP_add_task() : Added task    : 0x%08X\n", task);
}

void __DSP_insert_task(DSPTaskInfo* task) {
    DSPTaskInfo* other;

    if (__DSP_first_task == NULL) {
        __DSP_first_task = __DSP_last_task = __DSP_curr_task = task;
        task->next = task->prev = NULL;
        return;
    }

    other = __DSP_first_task;
    while (other != NULL) {
        if (task->priority < other->priority) {
            task->prev = other->prev;
            other->prev = task;
            task->next = other;
            if (task->prev == NULL) {
                __DSP_first_task = task;
            } else {
                task->prev->next = task;
            }
            break;
        }
        other = other->next;
    }

    if (other == NULL) {
        __DSP_last_task->next = task;
        task->next = NULL;
        task->prev = __DSP_last_task;
        __DSP_last_task = task;
    }
}

void __DSP_remove_task(DSPTaskInfo* task) {
    task->flags = 0;
    task->state = DSP_TASK_DONE;

    if (__DSP_first_task == task) {
        if (task->next != NULL) {
            __DSP_first_task = task->next;
            task->next->prev = NULL;
        } else {
            __DSP_first_task = __DSP_last_task = __DSP_curr_task = NULL;
        }
        return;
    }

    if (__DSP_last_task == task) {
        __DSP_last_task = task->prev;
        task->prev->next = NULL;
        __DSP_curr_task = __DSP_first_task;
        return;
    }

    __DSP_curr_task = task->next;
    task->prev->next = task->next;
    task->next->prev = task->prev;
}
