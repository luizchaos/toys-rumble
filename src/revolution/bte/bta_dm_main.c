#include "revolution/bte_app.h"

// The states of our device, and of the search of others

#define ACTIONS 2

enum {
    DEVICE_ENABLE,
    DEVICE_DISABLE,
    DEVICE_SET_NAME,
    DEVICE_SET_VISIBILITY,
    DEVICE_BOND,
    DEVICE_PIN_REPLY,
    DEVICE_AUTHORIZE_REPLY,
    DEVICE_SIGNAL,
    DEVICE_LINK_CHANGED,
    DEVICE_POWER_STATUS,
    DEVICE_POWER_TIMER,
    DEVICE_KEEP_LINKS,
    DEVICE_RESET,
    DEVICE_NONE,
};

enum {
    SEARCH_START,
    SEARCH_CANCEL,
    SEARCH_DISCOVER,
    SEARCH_INQUIRY_DONE,
    SEARCH_NAME,
    SEARCH_SERVICES,
    SEARCH_DONE,
    SEARCH_FREE,
    SEARCH_DISCOVER_RESULT,
    SEARCH_RESULT,
    SEARCH_QUEUE,
    SEARCH_QUEUE_DISCOVER,
    SEARCH_CLEAR_QUEUE,
    SEARCH_CANCEL_DONE,
    SEARCH_CANCEL_NOTIFY,
    SEARCH_CANCEL_STEP_DONE,
    SEARCH_DISCOVER_NAME,
    SEARCH_CANCEL_NAME,
    SEARCH_NONE,
};

typedef void (*DmAction)(DmMessage* message);

typedef struct DmStep {
    u8 actions[ACTIONS];
    u8 next;
} DmStep;

const DmAction gDmActions[] = {
    bta_dm_enable,     bta_dm_disable,         bta_dm_set_dev_name, bta_dm_set_visibility, bta_dm_bond,
    bta_dm_pin_reply,  bta_dm_auth_reply,      bta_dm_signal_strength, bta_dm_acl_change,
    bta_dm_pm_btm_status, bta_dm_pm_timer,     bta_dm_keep_acl,     bta_dm_send_hci_reset,
};

// By the event: there is a single state, and no second action
const DmStep gDmSteps[] = {
    {{DEVICE_ENABLE, DEVICE_NONE}},
    {{DEVICE_DISABLE, DEVICE_NONE}},
    {{DEVICE_SET_NAME, DEVICE_NONE}},
    {{DEVICE_SET_VISIBILITY, DEVICE_NONE}},
    {{DEVICE_SIGNAL, DEVICE_NONE}},
    {{DEVICE_LINK_CHANGED, DEVICE_NONE}},
    {{DEVICE_BOND, DEVICE_NONE}},
    {{DEVICE_PIN_REPLY, DEVICE_NONE}},
    {{DEVICE_AUTHORIZE_REPLY, DEVICE_NONE}},
    {{DEVICE_POWER_STATUS, DEVICE_NONE}},
    {{DEVICE_POWER_TIMER, DEVICE_NONE}},
    {{DEVICE_KEEP_LINKS, DEVICE_NONE}},
    {{DEVICE_RESET, DEVICE_NONE}},
};

const DmAction gDmSearchActions[] = {
    bta_dm_search_start,
    bta_dm_search_cancel,
    bta_dm_discover,
    bta_dm_inq_cmpl,
    bta_dm_rmt_name,
    bta_dm_sdp_result,
    bta_dm_search_cmpl,
    bta_dm_free_sdp_db,
    bta_dm_disc_result,
    bta_dm_search_result,
    bta_dm_queue_search,
    bta_dm_queue_disc,
    bta_dm_search_clear_queue,
    bta_dm_search_cancel_cmpl,
    bta_dm_search_cancel_notify,
    bta_dm_search_cancel_transac_cmpl,
    bta_dm_disc_rmt_name,
    bta_dm_cancel_rmt_name,
};

// By the event, from DM_EVENT_SEARCH to DM_EVENT_RESULT
const DmStep gDmIdle[] = {
    {{SEARCH_START, SEARCH_NONE}, DM_SEARCH_ACTIVE},
    {{SEARCH_CANCEL_NOTIFY, SEARCH_NONE}, DM_SEARCH_IDLE},
    {{SEARCH_DISCOVER, SEARCH_NONE}, DM_SEARCH_DISCOVERING},
    {{SEARCH_NONE, SEARCH_NONE}, DM_SEARCH_IDLE},
    {{SEARCH_NONE, SEARCH_NONE}, DM_SEARCH_IDLE},
    {{SEARCH_NONE, SEARCH_NONE}, DM_SEARCH_IDLE},
    {{SEARCH_FREE, SEARCH_NONE}, DM_SEARCH_IDLE},
    {{SEARCH_NONE, SEARCH_NONE}, DM_SEARCH_IDLE},
    {{SEARCH_NONE, SEARCH_NONE}, DM_SEARCH_IDLE},
};

const DmStep gDmActive[] = {
    {{SEARCH_NONE, SEARCH_NONE}, DM_SEARCH_ACTIVE},
    {{SEARCH_CANCEL, SEARCH_NONE}, DM_SEARCH_CANCELLING},
    {{SEARCH_NONE, SEARCH_NONE}, DM_SEARCH_ACTIVE},
    {{SEARCH_INQUIRY_DONE, SEARCH_NONE}, DM_SEARCH_ACTIVE},
    {{SEARCH_NAME, SEARCH_NONE}, DM_SEARCH_ACTIVE},
    {{SEARCH_CANCEL_NAME, SEARCH_NONE}, DM_SEARCH_ACTIVE},
    {{SEARCH_SERVICES, SEARCH_NONE}, DM_SEARCH_ACTIVE},
    {{SEARCH_DONE, SEARCH_NONE}, DM_SEARCH_IDLE},
    {{SEARCH_RESULT, SEARCH_NONE}, DM_SEARCH_ACTIVE},
};

const DmStep gDmCancelling[] = {
    {{SEARCH_QUEUE, SEARCH_NONE}, DM_SEARCH_CANCELLING},
    {{SEARCH_CLEAR_QUEUE, SEARCH_CANCEL_NOTIFY}, DM_SEARCH_CANCELLING},
    {{SEARCH_QUEUE_DISCOVER, SEARCH_NONE}, DM_SEARCH_CANCELLING},
    {{SEARCH_CANCEL_DONE, SEARCH_NONE}, DM_SEARCH_IDLE},
    {{SEARCH_CANCEL_STEP_DONE, SEARCH_CANCEL_DONE}, DM_SEARCH_IDLE},
    {{SEARCH_NONE, SEARCH_NONE}, DM_SEARCH_CANCELLING},
    {{SEARCH_CANCEL_STEP_DONE, SEARCH_CANCEL_DONE}, DM_SEARCH_IDLE},
    {{SEARCH_CANCEL_DONE, SEARCH_NONE}, DM_SEARCH_IDLE},
    {{SEARCH_CANCEL_DONE, SEARCH_NONE}, DM_SEARCH_IDLE},
};

const DmStep gDmDiscovering[] = {
    {{SEARCH_NONE, SEARCH_NONE}, DM_SEARCH_DISCOVERING},
    {{SEARCH_CANCEL_NOTIFY, SEARCH_NONE}, DM_SEARCH_DISCOVERING},
    {{SEARCH_NONE, SEARCH_NONE}, DM_SEARCH_DISCOVERING},
    {{SEARCH_NONE, SEARCH_NONE}, DM_SEARCH_DISCOVERING},
    {{SEARCH_DISCOVER_NAME, SEARCH_NONE}, DM_SEARCH_DISCOVERING},
    {{SEARCH_CANCEL_NAME, SEARCH_NONE}, DM_SEARCH_DISCOVERING},
    {{SEARCH_SERVICES, SEARCH_NONE}, DM_SEARCH_DISCOVERING},
    {{SEARCH_NONE, SEARCH_NONE}, DM_SEARCH_IDLE},
    {{SEARCH_DISCOVER_RESULT, SEARCH_NONE}, DM_SEARCH_DISCOVERING},
};

const DmStep* const gDmSearchStates[] = {gDmIdle, gDmActive, gDmCancelling, gDmDiscovering};

Dm gDm;
DmSearch gDmSearch;

u8 bta_dm_sm_execute(BT_HDR* message) {
    const DmStep* steps = gDmSteps;
    u8 action;
    int i;

    for (i = 0; i < ACTIONS; i++) {
        if ((action = steps[message->event & 0xFF].actions[i]) == DEVICE_NONE) {
            break;
        }
        gDmActions[action]((DmMessage*)message);
    }
    return TRUE;
}

u8 bta_dm_search_sm_execute(BT_HDR* message) {
    const DmStep* steps = gDmSearchStates[gDmSearch.state];
    u8 action;
    int i;

    gDmSearch.state = steps[message->event & 0xFF].next;
    for (i = 0; i < ACTIONS; i++) {
        if ((action = steps[message->event & 0xFF].actions[i]) == SEARCH_NONE) {
            break;
        }
        gDmSearchActions[action]((DmMessage*)message);
    }
    return TRUE;
}
