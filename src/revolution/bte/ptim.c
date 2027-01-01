#include "revolution/bte_internal.h"

#define TICK_TIME 10

void ptim_init(BtPeriodicTimers* timers, u16 period, u8 index) {
    GKI_init_timer_list(&timers->queue);
    timers->period = period;
    timers->index = index;
}

void ptim_timer_update(BtPeriodicTimers* timers) {
    BtTimer* timer;
    BT_HDR* message;
    GKI_update_timer_list(&timers->queue, timers->period);
    while (timers->queue.first && timers->queue.first->ticks <= 0) {
        timer = timers->queue.first;
        GKI_remove_from_timer_list(&timers->queue, timer);
        if (timer->callback) {
            (*timer->callback)(timer);
        } else if (timer->event && (message = GKI_getbuf(sizeof(BT_HDR))) != NULL) {
            message->event = timer->event;
            bta_sys_sendmsg(message);
        }
    }
    if (!timers->queue.first) {
        GKI_stop_timer(timers->index);
    }
}

void ptim_start_timer(BtPeriodicTimers* timers, BtTimer* timer, u16 event, s32 time) {
    if (!timers->queue.first) {
        GKI_start_timer(timers->index, timers->period / TICK_TIME, TRUE);
    }
    GKI_remove_from_timer_list(&timers->queue, timer);
    timer->event = event;
    timer->ticks = time;
    GKI_add_to_timer_list(&timers->queue, timer);
}

void ptim_stop_timer(BtPeriodicTimers* timers, BtTimer* timer) {
    GKI_remove_from_timer_list(&timers->queue, timer);
    if (!timers->queue.first) {
        GKI_stop_timer(timers->index);
    }
}
