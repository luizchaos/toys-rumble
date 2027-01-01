#include "revolution/bte_internal.h"
#include "revolution/bte_device.h"
#include <string.h>

#define PERIOD 1000

BtaSystem gBtaSystem;
u8 appl_trace_level;

void bta_sys_init(void) {
    memset(&gBtaSystem, 0, sizeof(gBtaSystem));
    ptim_init(&gBtaSystem.timers, PERIOD, gBtaConfig->timer);
    gBtaSystem.task = GKI_get_taskid();
    appl_trace_level = gBtaConfig->traceLevel;
}

void bta_sys_event(BT_HDR* message) {
    u8 id;
    u8 isFreed = TRUE;
    BTA_LOG(EVENT, LogMsg_1(BTA_TRACE | BT_TRACE_EVENT, "BTA got event 0x%x", message->event));
    id = (u8)(message->event >> 8);
    if (gBtaSystem.hasNoEvents) {
        if (message->event == BTA_DEVICE_DISABLE) {
            bta_dm_immediate_disable();
        }
        GKI_freebuf(message);
        return;
    }
    if (id < BTA_ID_COUNT && gBtaSystem.apps[id]) {
        isFreed = (*gBtaSystem.apps[id]->onEvent)(message);
    } else {
        BTA_LOG(WARNING, LogMsg_1(BTA_TRACE | BT_TRACE_WARNING, "BTA got unregistered event id %d", id));
    }
    if (isFreed) {
        GKI_freebuf(message);
    }
}

void bta_sys_timer_update(void) {
    if (!gBtaSystem.hasNoTimers) {
        ptim_timer_update(&gBtaSystem.timers);
    }
}

void bta_sys_register(u8 id, const BtaApp* app) {
    gBtaSystem.apps[id] = (BtaApp*)app;
}

void bta_sys_sendmsg(void* message) {
    GKI_send_msg(gBtaSystem.task, gBtaConfig->mailbox, message);
}

void bta_sys_start_timer(BtTimer* timer, u16 event, s32 time) {
    ptim_start_timer(&gBtaSystem.timers, timer, event, time);
}

void bta_sys_stop_timer(BtTimer* timer) {
    ptim_stop_timer(&gBtaSystem.timers, timer);
}

void bta_sys_disable(void) {
    int i;
    for (i = 0; i < BTA_ID_COUNT; i++) {
        if (gBtaSystem.apps[i] && gBtaSystem.apps[i]->disable) {
            (*gBtaSystem.apps[i]->disable)();
        }
    }
}

void bta_sys_disable_timers(void) {
    gBtaSystem.hasNoTimers = TRUE;
}

void bta_sys_set_trace_level(u8 level) {
    appl_trace_level = level;
}
