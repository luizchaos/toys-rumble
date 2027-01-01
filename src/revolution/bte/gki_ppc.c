#include "revolution/bte_internal.h"
#include "revolution/os.h"
#include <string.h>

Gki gGki;

void* App_MEMalloc(u32 size);
int App_MEMfree(void* data);

static u8 InitTask(u8 task);

void GKI_init(void) {
    memset(&gGki, 0, sizeof(gGki));
    gki_buffer_init();
    gki_timers_init();
    InitTask(GKI_TASK);
    gGki.system.depth = 0;
    gGki.system.interrupts[gGki.system.depth] = OSEnableInterrupts();
    gGki.system.depth++;
}

void GKI_shutdown(void) {
    GKI_exit_task(GKI_TASK);
    while (gGki.system.depth > 0) {
        GKI_enable();
    }
}

static u8 InitTask(u8 task) {
    if (task >= GKI_TASKS) {
        return GKI_FAILURE;
    }
    gGki.control.isTaskReady[task] = TRUE;
    gGki.control.taskNames[task] = NULL;
    gGki.control.waitTimers[task] = 0;
    gGki.control.taskEvents[task] = 0;
    return GKI_SUCCESS;
}

void GKI_run(void* task) {
}

void GKI_exit_task(u8 task) {
    GKI_disable();
    gGki.control.isTaskReady[task] = FALSE;
    GKI_enable();
}

void GKI_sched_lock(void) {
}

void GKI_sched_unlock(void) {
}

void GKI_delay(u32 time) {
}

u8 GKI_send_event(u8 task, u16 event) {
    if (task >= GKI_TASKS) {
        return GKI_FAILURE;
    }
    GKI_disable();
    gGki.control.taskEvents[task] |= event;
    GKI_enable();
    return GKI_SUCCESS;
}

u8 GKI_get_taskid(void) {
    return GKI_TASK;
}

void GKI_enable(void) {
    gGki.system.depth--;
    OSRestoreInterrupts(gGki.system.interrupts[gGki.system.depth]);
}

void GKI_disable(void) {
    BOOL isEnabled;
    isEnabled = OSDisableInterrupts();
    gGki.system.interrupts[gGki.system.depth] = isEnabled;
    gGki.system.depth++;
}

void GKI_exception(u16 code, char* text) {
}

void* GKI_os_malloc(u32 size) {
    void* data = NULL;
    data = App_MEMalloc(size);
    if (data == NULL) {
        return NULL;
    }
    return data;
}

void GKI_os_free(void* data) {
    App_MEMfree(data);
}
