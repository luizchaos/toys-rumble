#include "revolution/bte_internal.h"

#define MAX_TICKS 0x7FFFFFFFl
#define TICKS_NOT_IN_LIST 0x80000000l

void gki_timers_init(void) {
    u8 task;
    gGki.control.ticksLeft = 0;
    gGki.control.firstTicks = 0;
    for (task = 0; task < GKI_TASKS; task++) {
        gGki.control.waitTimers[task] = 0;
        gGki.control.timers0[task] = 0;
        gGki.control.reloads0[task] = 0;
        gGki.control.timers1[task] = 0;
        gGki.control.reloads1[task] = 0;
    }
}

u32 GKI_get_tick_count(void) {
    return gGki.control.ticks;
}

void GKI_start_timer(u8 index, s32 ticks, u8 isPeriodic) {
    s32 reload;
    s32 wantedTicks;
    u8 task = GKI_get_taskid();
    u8 isWrong = FALSE;
    if (ticks <= 0) {
        ticks = 1;
    }
    wantedTicks = ticks;
    if (isPeriodic) {
        reload = ticks;
    } else {
        reload = 0;
    }
    GKI_disable();
    if (MAX_TICKS - (gGki.control.firstTicks - gGki.control.ticksLeft) > ticks) {
        ticks += gGki.control.firstTicks - gGki.control.ticksLeft;
    } else {
        ticks = MAX_TICKS;
    }
    switch (index) {
    case 0:
        gGki.control.reloads0[task] = reload;
        gGki.control.timers0[task] = ticks;
        break;
    case 1:
        gGki.control.reloads1[task] = reload;
        gGki.control.timers1[task] = ticks;
        break;
    default:
        isWrong = TRUE;
    }
    if (!isWrong) {
        gki_adjust_timer_count(wantedTicks);
    }
    GKI_enable();
}

void GKI_stop_timer(u8 index) {
    u8 task = GKI_get_taskid();
    switch (index) {
    case 0:
        gGki.control.reloads0[task] = 0;
        gGki.control.timers0[task] = 0;
        break;
    case 1:
        gGki.control.reloads1[task] = 0;
        gGki.control.timers1[task] = 0;
        break;
    }
}

void GKI_init_timer_list(BtTimerQueue* queue) {
    queue->first = NULL;
    queue->last = NULL;
    queue->lastTicks = 0;
}

// Gives how many timers ended. They stay in the list.
u16 GKI_update_timer_list(BtTimerQueue* queue, s32 ticks) {
    BtTimer* timer;
    u16 count = 0;
    s32 remainingTicks;
    s32 timerTicks;
    timer = queue->first;
    while (timer && timer->ticks <= 0) {
        count++;
        timer = timer->next;
    }
    remainingTicks = ticks;
    while (timer && remainingTicks > 0) {
        timerTicks = timer->ticks;
        timer->ticks -= remainingTicks;
        if (timer->ticks <= 0) {
            timer->ticks = 0;
            count++;
        }
        remainingTicks -= timerTicks;
        timer = timer->next;
    }
    if (queue->lastTicks > 0) {
        queue->lastTicks -= ticks;
        if (queue->lastTicks < 0) {
            queue->lastTicks = 0;
        }
    }
    return count;
}

void GKI_add_to_timer_list(BtTimerQueue* queue, BtTimer* timer) {
    u32 ticks;
    BtTimer* next;
    if (timer->ticks < 0) {
        return;
    }
    if (timer->ticks >= queue->lastTicks) {
        if (!queue->first) {
            queue->first = timer;
        } else {
            if (queue->last) {
                queue->last->next = timer;
            }
            timer->prev = queue->last;
        }
        timer->next = NULL;
        queue->last = timer;
        ticks = timer->ticks;
        timer->ticks -= queue->lastTicks;
        queue->lastTicks = ticks;
    } else {
        for (next = queue->first; timer->ticks > next->ticks; next = next->next) {
            if (next->ticks > 0) {
                timer->ticks -= next->ticks;
            }
        }
        if (next == queue->first) {
            timer->next = queue->first;
            queue->first->prev = timer;
            queue->first = timer;
        } else {
            next->prev->next = timer;
            timer->prev = next->prev;
            next->prev = timer;
            timer->next = next;
        }
        next->ticks -= timer->ticks;
    }
    timer->isActive = TRUE;
}

void GKI_remove_from_timer_list(BtTimerQueue* queue, BtTimer* timer) {
    if (!timer || !timer->isActive || !queue->first) {
        return;
    }
    if (timer->next) {
        timer->next->ticks += timer->ticks;
    } else {
        queue->lastTicks -= timer->ticks;
    }
    if (queue->first == timer) {
        queue->first = timer->next;
        if (queue->first) {
            queue->first->prev = NULL;
        }
        if (queue->last == timer) {
            queue->last = NULL;
        }
    } else if (queue->last == timer) {
        queue->last = timer->prev;
        if (queue->last) {
            queue->last->next = NULL;
        }
    } else {
        if (timer->next && timer->next->prev == timer) {
            timer->next->prev = timer->prev;
        } else {
            return;
        }
        if (timer->prev && timer->prev->next == timer) {
            timer->prev->next = timer->next;
        } else {
            return;
        }
    }
    timer->next = timer->prev = NULL;
    timer->ticks = TICKS_NOT_IN_LIST;
    timer->isActive = FALSE;
}

void gki_adjust_timer_count(s32 ticks) {
    if (ticks <= 0) {
        return;
    }
    if (gGki.control.firstTicks == 0 || (ticks < gGki.control.ticksLeft && gGki.control.ticksLeft > 0)) {
        gGki.control.firstTicks = gGki.control.firstTicks - gGki.control.ticksLeft + ticks;
        gGki.control.ticksLeft = ticks;
    }
}
