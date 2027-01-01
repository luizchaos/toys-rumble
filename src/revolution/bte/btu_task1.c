#include "revolution/bte_internal.h"
#include "revolution/os.h"
#include "revolution/os/OSTime.h"

// The task of the stack. The alarm can come again before the end: the second call does nothing.

#define MAILBOX_RADIO 0
#define MAILBOX_APPS 2
#define TIMER_CALLS 500
#define EXIT_EVENT 15

void l2c_rcv_acl_data(BT_HDR* message);
void l2c_link_segments_xmitted(BT_HDR* message);
void btm_route_sco_data(BT_HDR* message);
void btm_dev_timeout(BtTimer* timer);
void btm_acl_timeout(BtTimer* timer);
void l2c_process_timeout(BtTimer* timer);
void btm_inq_rmt_name_failed(void);
void btm_discovery_timeout(void);
void rfcomm_process_timeout(BtTimer* timer);
void hidh_proc_repage_timeout(BtTimer* timer);
void sdp_conn_timeout(void* conn);

Btu gBtu;

typedef void TimerFunc(BtTimer* timer);

static u8 sWaitingCalls = 1;
static BOOL sIsReady = TRUE;
static u32 sCalls = 0;
static u32 sLastTimerCall = 0;

void btu_task_init(void) {
    sWaitingCalls = 1;
    sIsReady = TRUE;
    sCalls = 0;
    sLastTimerCall = 0;
    btu_init_core();
    BTE_InitStack();
    bta_sys_init();
}

void btu_task_msg_handler(void) {
    u16 event;
    BT_HDR* message;
    u8 i;
    u16 kind;
    u8 isHandled;
    u8 isDone = FALSE;
    u8 calls = 1;
    OSTime time;
    time = OSGetTime();
    sCalls++;
    GKI_disable();
    if (sIsReady) {
        sIsReady = FALSE;
        calls = sWaitingCalls;
        sWaitingCalls = 1;
    } else {
        sWaitingCalls++;
        GKI_enable();
        return;
    }
    GKI_enable();
    event = GKI_MAILBOX_EVENT(MAILBOX_RADIO) | GKI_MAILBOX_EVENT(MAILBOX_APPS);
    if (sCalls > sLastTimerCall + TIMER_CALLS) {
        event |= GKI_TIMER0_EVENT | GKI_TIMER1_EVENT;
        sLastTimerCall = sCalls;
    }
    while (!isDone) {
        isDone = TRUE;
        if (event & GKI_MAILBOX_EVENT(MAILBOX_RADIO)) {
            while ((message = (BT_HDR*)GKI_read_mbox(MAILBOX_RADIO)) != NULL) {
                isDone = FALSE;
                switch (message->event & BT_EVENT_MASK) {
                case BT_EVENT_ACL_DATA:
                    l2c_rcv_acl_data(message);
                    break;
                case BT_EVENT_SEGMENTS_SENT:
                    l2c_link_segments_xmitted(message);
                    break;
                case BT_EVENT_SCO_DATA:
                    btm_route_sco_data(message);
                    break;
                case BT_EVENT_HCI:
                    btu_hcif_process_event(message);
                    GKI_freebuf(message);
                    break;
                case BT_EVENT_COMMAND:
                    btu_hcif_send_cmd(message);
                    break;
                default:
                    i = 0;
                    kind = (u16)(message->event & BT_EVENT_MASK);
                    isHandled = FALSE;
                    for (; !isHandled && i < BTU_EVENT_CALLBACKS; i++) {
                        if (gBtu.eventCallbacks[i].callback == NULL) {
                            continue;
                        }
                        if (kind == gBtu.eventCallbacks[i].event) {
                            if (gBtu.eventCallbacks[i].callback) {
                                gBtu.eventCallbacks[i].callback(message);
                                isHandled = TRUE;
                            }
                        }
                    }
                    if (isHandled == FALSE) {
                        GKI_freebuf(message);
                    }
                    break;
                }
            }
        }
        if (event & GKI_TIMER0_EVENT) {
            BtTimer* timer;
            GKI_update_timer_list(&gBtu.timers, 1);
            event &= (~GKI_TIMER0_EVENT);
            while (gBtu.timers.first && !gBtu.timers.first->ticks) {
                isDone = FALSE;
                timer = gBtu.timers.first;
                GKI_remove_from_timer_list(&gBtu.timers, timer);
                switch (timer->event) {
                case BTU_TIMER_DEVICE:
                    btm_dev_timeout(timer);
                    break;
                case BTU_TIMER_ACL:
                    btm_acl_timeout(timer);
                    break;
                case BTU_TIMER_LINK:
                case BTU_TIMER_CHANNEL:
                case BTU_TIMER_HOLD:
                    l2c_process_timeout(timer);
                    break;
                case BTU_TIMER_SDP:
                    sdp_conn_timeout((void*)timer->param);
                    break;
                case BTU_TIMER_REMOTE_NAME:
                    btm_inq_rmt_name_failed();
                    break;
                case BTU_TIMER_DISCOVERY:
                    btm_discovery_timeout();
                    break;
                case BTU_TIMER_RFC_MUX:
                case BTU_TIMER_RFC_PORT:
                    rfcomm_process_timeout(timer);
                    break;
                case BTU_TIMER_COMMAND:
                    btu_hcif_cmd_timeout();
                    break;
                case BTU_TIMER_HID_HOST:
                    hidh_proc_repage_timeout(timer);
                    break;
                case BTU_TIMER_USER: {
                    TimerFunc* func = (TimerFunc*)timer->param;
                    (*func)(timer);
                } break;
                default:
                    i = 0;
                    isHandled = FALSE;
                    for (; !isHandled && i < BTU_TIMER_CALLBACKS; i++) {
                        if (gBtu.timerCallbacks[i].callback == NULL) {
                            continue;
                        }
                        if (gBtu.timerCallbacks[i].timer == timer) {
                            gBtu.timerCallbacks[i].callback(timer);
                            isHandled = TRUE;
                        }
                    }
                    break;
                }
            }
        }
        if (event & GKI_MAILBOX_EVENT(MAILBOX_APPS)) {
            while ((message = (BT_HDR*)GKI_read_mbox(MAILBOX_APPS)) != NULL) {
                isDone = FALSE;
                bta_sys_event(message);
            }
        }
        if (event & GKI_TIMER1_EVENT) {
            event &= (~GKI_TIMER1_EVENT);
            bta_sys_timer_update();
        }
        if (event & GKI_MAILBOX_EVENT(EXIT_EVENT)) {
            break;
        }
    }
    sIsReady = TRUE;
}

void btu_start_timer(BtTimer* timer, u16 event, u32 ticks) {
    GKI_remove_from_timer_list(&gBtu.timers, timer);
    timer->event = event;
    timer->ticks = (s32)ticks;
    GKI_add_to_timer_list(&gBtu.timers, timer);
}

void btu_stop_timer(BtTimer* timer) {
    GKI_remove_from_timer_list(&gBtu.timers, timer);
}
