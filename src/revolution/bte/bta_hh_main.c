#include "revolution/bte_app.h"

#include <string.h>

// The states of each HID device

enum {
    ACTION_DISCONNECT,
    ACTION_OPEN,
    ACTION_CLOSE,
    ACTION_DATA,
    ACTION_CONTROL_DATA,
    ACTION_HANDSHAKE,
    ACTION_SEARCH,
    ACTION_SEARCH_DONE,
    ACTION_WRITE,
    ACTION_DESCRIPTOR,
    ACTION_EDIT,
    ACTION_OPEN_DONE,
    ACTION_NONE,
};

typedef void (*HhAction)(HhDevice* device, HhMessage* message);

typedef struct HhStep {
    u8 action;
    u8 next;
} HhStep;

static const char* GetEventName(u16 event);
static const char* GetStateName(u8 state);

const HhAction gHhActions[] = {
    bta_hh_api_disc_act, bta_hh_open_act,  bta_hh_close_act, bta_hh_data_act,      bta_hh_ctrl_dat_act,
    bta_hh_handsk_act,   bta_hh_start_sdp, bta_hh_sdp_cmpl,  bta_hh_write_dev_act, bta_hh_get_dscp_act,
    bta_hh_maint_dev_act, bta_hh_open_cmpl_act,
};

// By the event, from HH_EVENT_OPEN to HH_EVENT_OPEN_DONE
const HhStep gHhIdle[] = {
    {ACTION_SEARCH, HH_STATE_CONNECTING},
    {ACTION_NONE, HH_STATE_IDLE},
    {ACTION_OPEN, HH_STATE_CONNECTING},
    {ACTION_CLOSE, HH_STATE_IDLE},
    {ACTION_NONE, HH_STATE_IDLE},
    {ACTION_NONE, HH_STATE_IDLE},
    {ACTION_NONE, HH_STATE_IDLE},
    {ACTION_NONE, HH_STATE_IDLE},
    {ACTION_NONE, HH_STATE_IDLE},
    {ACTION_NONE, HH_STATE_IDLE},
    {ACTION_EDIT, HH_STATE_IDLE},
    {ACTION_NONE, HH_STATE_IDLE},
};

const HhStep gHhConnecting[] = {
    {ACTION_NONE, HH_STATE_CONNECTING},
    {ACTION_NONE, HH_STATE_IDLE},
    {ACTION_OPEN, HH_STATE_CONNECTING},
    {ACTION_CLOSE, HH_STATE_IDLE},
    {ACTION_NONE, HH_STATE_CONNECTING},
    {ACTION_NONE, HH_STATE_CONNECTING},
    {ACTION_NONE, HH_STATE_CONNECTING},
    {ACTION_SEARCH_DONE, HH_STATE_CONNECTING},
    {ACTION_NONE, HH_STATE_CONNECTING},
    {ACTION_NONE, HH_STATE_CONNECTING},
    {ACTION_EDIT, HH_STATE_IDLE},
    {ACTION_OPEN_DONE, HH_STATE_CONNECTED},
};

const HhStep gHhConnected[] = {
    {ACTION_NONE, HH_STATE_CONNECTED},
    {ACTION_DISCONNECT, HH_STATE_CONNECTED},
    {ACTION_OPEN, HH_STATE_CONNECTED},
    {ACTION_CLOSE, HH_STATE_IDLE},
    {ACTION_DATA, HH_STATE_CONNECTED},
    {ACTION_CONTROL_DATA, HH_STATE_CONNECTED},
    {ACTION_HANDSHAKE, HH_STATE_CONNECTED},
    {ACTION_NONE, HH_STATE_CONNECTED},
    {ACTION_WRITE, HH_STATE_CONNECTED},
    {ACTION_DESCRIPTOR, HH_STATE_CONNECTED},
    {ACTION_EDIT, HH_STATE_CONNECTED},
    {ACTION_NONE, HH_STATE_CONNECTED},
};

const HhStep* const gHhStates[] = {gHhIdle, gHhConnecting, gHhConnected};

Hh gHh;

void bta_hh_sm_execute(HhDevice* device, u16 event, HhMessage* message) {
    const HhStep* steps;
    u8 action;
    tBTA_HH answer;
    u16 answerEvent = 0;
    u8 state;

    memset(&answer, 0, sizeof(answer));
    if (!device) {
        // Nobody to do it: only the answer
        if (gHh.callback) {
            switch (event) {
                case HH_EVENT_OPEN:
                    answerEvent = BTA_HH_OPEN_EVT;
                    bdcpy(answer.conn.bda, message->open.address);
                    answer.conn.status = BTA_HH_ERR_DB_FULL;
                    answer.conn.handle = HH_NO_HANDLE;
                    break;
                case HH_EVENT_EDIT:
                    answerEvent = message->edit.action;
                    if (message->edit.action == BTA_HH_ADD_DEV_EVT) {
                        bdcpy(answer.dev_info.bda, message->edit.address);
                        answer.dev_info.status = BTA_HH_ERR_DB_FULL;
                        answer.dev_info.handle = HH_NO_HANDLE;
                    } else {
                        answer.dev_info.status = BTA_HH_ERR_HDL;
                        answer.dev_info.handle = message->edit.header.layer_specific;
                    }
                    break;
                case HH_EVENT_WRITE:
                    answerEvent = (message->write.type - HID_MESSAGE_GET_REPORT) + BTA_HH_GET_RPT_EVT;
                    if (message->write.type == HID_MESSAGE_SET_PROTOCOL ||
                        message->write.type == HID_MESSAGE_SET_REPORT || message->write.type == HID_MESSAGE_SET_IDLE) {
                        answer.dev_status.status = BTA_HH_ERR_HDL;
                        answer.dev_status.handle = message->write.header.layer_specific;
                    } else if (message->write.type != HID_MESSAGE_DATA && message->write.type != HID_MESSAGE_CONTROL) {
                        answer.hs_data.handle = message->write.header.layer_specific;
                        answer.hs_data.status = BTA_HH_ERR_HDL;
                    }
                    break;
                case HH_EVENT_CLOSE:
                    answerEvent = BTA_HH_CLOSE_EVT;
                    answer.dev_status.status = BTA_HH_ERR_HDL;
                    answer.dev_status.handle = message->write.header.layer_specific;
                    break;
                default:
                    BTA_LOG(ERROR, LogMsg_1(BTA_TRACE | BT_TRACE_ERROR, "wrong device handle: [%d]",
                        message->header.layer_specific));
                    break;
            }
            if (answerEvent) {
                gHh.callback(answerEvent, &answer);
            }
        }
    } else {
        state = device->state;
        BTA_LOG(EVENT, LogMsg_3(BTA_TRACE | BT_TRACE_EVENT, "bta_hh_sm_execute: State 0x%02x [%s], Event [%s]",
            state, (u32)GetStateName(state), (u32)GetEventName(event)));
        steps = gHhStates[device->state - 1];
        event &= 0xFF;
        device->state = steps[event].next;
        if ((action = steps[event].action) != ACTION_NONE) {
            gHhActions[action](device, message);
        }
        if (state != device->state) {
            BTA_LOG(DEBUG, LogMsg_3(BTA_TRACE | BT_TRACE_DEBUG, "HH State Change: [%s] -> [%s] after Event [%s]",
                (u32)GetStateName(state), (u32)GetStateName(device->state), (u32)GetEventName(event)));
        }
    }
}

u8 bta_hh_hdl_event(BT_HDR* message) {
    u8 index = HH_NO_DEVICE;
    HhDevice* device = NULL;

    switch (message->event) {
        case HH_EVENT_ENABLE:
            bta_hh_api_enable((HhMessage*)message);
            break;
        case HH_EVENT_DISABLE:
            bta_hh_api_disable();
            break;
        case HH_EVENT_DISABLE_DONE:
            bta_hh_disc_cmpl();
            break;
        case HH_EVENT_QUEUE:
            bta_hh_get_acl_q_info();
            break;
        default:
            if (message->event == HH_EVENT_OPEN) {
                index = bta_hh_find_cb(((HhOpen*)message)->address);
            } else if (message->event == HH_EVENT_EDIT) {
                if (((HhEdit*)message)->action == BTA_HH_ADD_DEV_EVT) {
                    index = bta_hh_find_cb(((HhEdit*)message)->address);
                } else {
                    index = gHh.indices[message->layer_specific];
                }
            } else if (message->layer_specific < HH_DEVICES) {
                index = gHh.indices[message->layer_specific];
            }
            if (index != HH_NO_DEVICE) {
                device = &gHh.devices[index];
            }
            BTA_LOG(DEBUG, LogMsg_2(BTA_TRACE | BT_TRACE_DEBUG, "bta_hh_hdl_event:: handle = %d dev_cb[%d] ",
                message->layer_specific, index));
            bta_hh_sm_execute(device, message->event, (HhMessage*)message);
    }
    return TRUE;
}

static const char* GetEventName(u16 event) {
    switch (event) {
        case HH_EVENT_DISABLE:
            return "BTA_HH_API_DISABLE_EVT";
        case HH_EVENT_ENABLE:
            return "BTA_HH_API_ENABLE_EVT";
        case HH_EVENT_OPEN:
            return "BTA_HH_API_OPEN_EVT";
        case HH_EVENT_CLOSE:
            return "BTA_HH_API_CLOSE_EVT";
        case HH_EVENT_OPENED:
            return "BTA_HH_INT_OPEN_EVT";
        case HH_EVENT_CLOSED:
            return "BTA_HH_INT_CLOSE_EVT";
        case HH_EVENT_HANDSHAKE:
            return "BTA_HH_INT_HANDSK_EVT";
        case HH_EVENT_DATA:
            return "BTA_HH_INT_DATA_EVT";
        case HH_EVENT_CONTROL_DATA:
            return "BTA_HH_INT_CTRL_DATA";
        case HH_EVENT_WRITE:
            return "BTA_HH_API_WRITE_DEV_EVT";
        case HH_EVENT_SEARCH_DONE:
            return "BTA_HH_SDP_CMPL_EVT";
        case HH_EVENT_DISABLE_DONE:
            return "BTA_HH_DISC_CMPL_EVT";
        case HH_EVENT_EDIT:
            return "BTA_HH_API_MAINT_DEV_EVT";
        case HH_EVENT_DESCRIPTOR:
            return "BTA_HH_API_GET_DSCP_EVT";
        case HH_EVENT_OPEN_DONE:
            return "BTA_HH_OPEN_CMPL_EVT";
        case HH_EVENT_QUEUE:
            return "BTA_HH_API_GET_ACL_Q_EVT";
        default:
            return "unknown HID Host event code";
    }
}

static const char* GetStateName(u8 state) {
    switch (state) {
        case HH_STATE_NONE:
            return "BTA_HH_NULL_ST";
        case HH_STATE_IDLE:
            return "BTA_HH_IDLE_ST";
        case HH_STATE_CONNECTING:
            return "BTA_HH_W4_CONN_ST";
        case HH_STATE_CONNECTED:
            return "BTA_HH_CONN_ST";
        default:
            return "unknown HID Host state";
    }
}
