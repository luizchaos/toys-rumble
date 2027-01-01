#include "revolution/bte_app.h"
#include "revolution/bte_l2cap_private.h"

#include <string.h>

// What each step of a HID device does

#define CONTROL_SUSPEND 3
#define CONTROL_EXIT_SUSPEND 4

enum {
    HANDSHAKE_OK = 0,
    HANDSHAKE_NOT_READY = 1,
    HANDSHAKE_BAD_REPORT = 2,
    HANDSHAKE_NOT_SUPPORTED = 3,
    HANDSHAKE_BAD_ARGUMENT = 4,
    HANDSHAKE_UNKNOWN = 14,
    HANDSHAKE_FATAL = 15,
};

static void OnSearch(u16 result, u16 attributes, HidInfo* info);
static void OnHidEvent(u8 handle, u8 event, u32 result, BT_HDR* data);
static u8 GetHandshakeStatus(u32 result);
static const char* GetWaitedName(u16 event);
static const char* GetHidName(u16 event);

void bta_hh_api_enable(HhMessage* message) {
    u8 status = BTA_HH_ERR;
    u8 i;

    HID_HostInit();
    memset(&gHh, 0, sizeof(gHh));
    HID_HostSetSecurityLevel("", message->enable.security);
    if (HID_HostRegister(&OnHidEvent) == HID_OK) {
        gHh.callback = message->enable.callback;
        status = BTA_HH_OK;
        for (i = 0; i < HH_DEVICES; i++) {
            gHh.devices[i].state = HH_STATE_IDLE;
            gHh.devices[i].handle = HH_NO_HANDLE;
            gHh.devices[i].index = i;
            gHh.indices[i] = HH_NO_DEVICE;
        }
    }
    gHh.callback(BTA_HH_ENABLE_EVT, (tBTA_HH*)&status);
}

void bta_hh_api_disable(void) {
    u8 i;

    if (!gHh.callback) {
        return;
    }
    if (gHh.openCount == 0) {
        bta_hh_disc_cmpl();
    } else {
        // The last one to close ends it
        gHh.isDisabling = TRUE;
        for (i = 0; i < HH_DEVICES; i++) {
            if (gHh.devices[i].state == HH_STATE_CONNECTED) {
                bta_hh_sm_execute(&gHh.devices[i], HH_EVENT_CLOSE, NULL);
            }
        }
    }
}

void bta_hh_disc_cmpl(void) {
    u8 i;
    u8 status = BTA_HH_OK;

    if (HID_HostDeregister() != HID_OK) {
        status = BTA_HH_ERR;
    }
    for (i = 0; i < HH_DEVICES; i++) {
        utl_freebuf((void**)&gHh.devices[i].descriptor.data);
    }
    utl_freebuf((void**)&gHh.search);
    gHh.callback(BTA_HH_DISABLE_EVT, (tBTA_HH*)&status);
    memset(&gHh, 0, sizeof(gHh));
}

static void OnSearch(u16 result, u16 attributes, HidInfo* info) {
    HhDevice* device = gHh.current;
    u8 handle;
    u8 status = BTA_HH_ERR_BUSY;

    if (result == SDP_OK) {
        if (device->security) {
            attributes |= HID_IS_SECURE;
        }
        BTA_LOG(EVENT, LogMsg_3(BTA_TRACE | BT_TRACE_EVENT,
            "bta_hh_sdp_cback: p_cb: %d result 0x%02x,                             attr_mask 0x%02x", (u32)device,
                result, attributes));
        if (bta_hh_tod_spt(device, info->subclass)) {
            if (device->handle == HH_NO_HANDLE) {
                if ((status = HID_HostAddDev(device->address, attributes, &handle)) == HID_OK) {
                    gHh.indices[handle] = device->index;
                    bta_hh_add_device_to_list(device, handle, attributes, &info->descriptor, info->subclass,
                                              device->app);
                } else {
                    device->app = 0;
                }
            }
        } else {
            status = BTA_HH_ERR_TOD_UNSPT;
        }
    }
    utl_freebuf((void**)&gHh.search);
    bta_hh_sm_execute(device, HH_EVENT_SEARCH_DONE, (HhMessage*)&status);
}

void bta_hh_start_sdp(HhDevice* device, HhMessage* message) {
    u8 status = BTA_HH_ERR_BUSY;
    u8 handle;

    device->security = message->open.security;
    device->mode = message->open.mode;
    if (device->app != 0) {
        status = BTA_HH_OK;
        BTA_LOG(DEBUG, LogMsg_0(BTA_TRACE | BT_TRACE_DEBUG, "bta_hh_start_sdp:: skip SDP for known devices"));
        if (device->handle == HH_NO_HANDLE) {
            if ((status = HID_HostAddDev(device->address, device->attributes, &handle)) == HID_OK) {
                bta_hh_add_device_to_list(device, handle, device->attributes, NULL, device->subclass, device->app);
                gHh.indices[handle] = device->index;
            }
        }
        bta_hh_sm_execute(device, HH_EVENT_SEARCH_DONE, (HhMessage*)&status);
        return;
    }
    if (!gHh.search) {
        gHh.search = GKI_getbuf(gHhConfig->searchSize);
        gHh.current = device;
        if ((status = HID_HostGetSDPRecord(message->open.address, gHh.search, gHhConfig->searchSize, &OnSearch)) !=
            SDP_OK) {
            BTA_LOG(DEBUG, LogMsg_1(BTA_TRACE | BT_TRACE_DEBUG,
                "bta_hh_start_sdp:  HID_HostGetSDPRecord failed:                 Status 0x%2X", status));
            status = BTA_HH_ERR_SDP;
            utl_freebuf((void**)&gHh.search);
        }
    }
    if (status != BTA_HH_OK) {
        bta_hh_sm_execute(device, HH_EVENT_SEARCH_DONE, (HhMessage*)&status);
    }
}

void bta_hh_sdp_cmpl(HhDevice* device, HhMessage* message) {
    tBTA_HH_CONN answer;
    u8 status;

    BTA_LOG(DEBUG, LogMsg_1(BTA_TRACE | BT_TRACE_DEBUG, "bta_hh_sdp_cmpl:  status 0x%2X", message->status));
    memset(&answer, 0, sizeof(answer));
    answer.handle = device->handle;
    bdcpy(answer.bda, device->address);
    status = message->status;
    if (status == BTA_HH_OK) {
        if (!device->isIncoming) {
            HID_HostSetSecurityLevel("", device->security);
            if ((status = HID_HostOpenDev(device->handle)) != HID_OK) {
                BTA_LOG(DEBUG, LogMsg_1(BTA_TRACE | BT_TRACE_DEBUG,
                    "bta_hh_sdp_cmpl:  HID_HostOpenDev failed:                     Status 0x%2X", status));
                HID_HostRemoveDev(device->handle);
            }
        } else {
            bta_hh_sm_execute(device, HH_EVENT_OPEN_DONE, NULL);
        }
    }
    if (status != BTA_HH_OK) {
        if (message->status == BTA_HH_ERR_TOD_UNSPT) {
            answer.status = BTA_HH_ERR_TOD_UNKNOWN;
        } else {
            answer.status = BTA_HH_ERR_SDP;
        }
        gHh.callback(BTA_HH_OPEN_EVT, (tBTA_HH*)&answer);
        bta_hh_sm_execute(device, HH_EVENT_CLOSE, NULL);
        if (device->app == 0 && !device->isIncoming) {
            bta_hh_clean_up_kdev(device);
        }
        bta_hh_trace_dev_db();
    }
}

void bta_hh_api_disc_act(HhDevice* device, HhMessage* message) {
    tBTA_HH_CBDATA answer;
    u8 status;

    answer.handle = message ? (u8)message->header.layer_specific : device->handle;
    answer.status = BTA_HH_ERR;
    status = HID_HostCloseDev(answer.handle);
    if (status) {
        gHh.callback(BTA_HH_CLOSE_EVT, (tBTA_HH*)&answer);
    }
}

void bta_hh_open_cmpl_act(HhDevice* device, HhMessage* message) {
    tBTA_HH_CONN answer;
    u8 handle = message ? (u8)message->received.header.layer_specific : device->handle;

    memset(&answer, 0, sizeof(answer));
    answer.handle = handle;
    bdcpy(answer.bda, device->address);
    gHh.openCount++;
    bta_hh_co_open(device->handle, device->subclass, device->attributes, device->app);
    bta_sys_conn_open(BTA_ID_HID_HOST, device->app, device->address);
    if (device->mode != BTA_HH_PROTO_RPT_MODE) {
        if ((answer.status = HID_HostWriteDev(handle, HID_MESSAGE_SET_PROTOCOL, device->mode, 0, 0, NULL)) != HID_OK) {
            answer.status = BTA_HH_ERR_PROTO;
            gHh.callback(BTA_HH_OPEN_EVT, (tBTA_HH*)&answer);
        } else {
            device->waitedEvent = BTA_HH_OPEN_EVT;
        }
    } else {
        device->isOpen = TRUE;
        gHh.callback(BTA_HH_OPEN_EVT, (tBTA_HH*)&answer);
    }
    device->isIncoming = FALSE;
}

void bta_hh_open_act(HhDevice* device, HhMessage* message) {
    HhOpen request;
    u8 handle = message ? (u8)message->received.header.layer_specific : device->handle;

    BTA_LOG(EVENT, LogMsg_1(BTA_TRACE | BT_TRACE_EVENT, "bta_hh_open_act:  Device[%d] connected", handle));
    if (device->app != 0) {
        bta_hh_sm_execute(device, HH_EVENT_OPEN_DONE, message);
    } else {
        // It called us, and we do not know it yet
        device->isIncoming = TRUE;
        memset(&request, 0, sizeof(request));
        bdcpy(request.address, device->address);
        bta_hh_start_sdp(device, (HhMessage*)&request);
    }
}

void bta_hh_data_act(HhDevice* device, HhMessage* message) {
    BT_HDR* data = message->received.data;
    u8* report = BT_DATA(data);

    bta_hh_co_data(message->received.header.layer_specific, report, data->len, device->mode, device->subclass,
                   device->app);
    utl_freebuf((void**)&data);
}

void bta_hh_handsk_act(HhDevice* device, HhMessage* message) {
    tBTA_HH_CBDATA status;
    tBTA_HH_HSDATA answer;
    tBTA_HH_CONN connection;

    BTA_LOG(DEBUG, LogMsg_2(BTA_TRACE | BT_TRACE_DEBUG, "HANDSHAKE received for: event = %s data= %d",
        (u32)GetWaitedName(device->waitedEvent), message->received.result));
    switch (device->waitedEvent) {
        case BTA_HH_GET_PROTO_EVT:
        case BTA_HH_GET_RPT_EVT:
        case BTA_HH_GET_IDLE_EVT:
            memset(&answer, 0, sizeof(answer));
            answer.handle = device->handle;
            answer.status = GetHandshakeStatus(message->received.result);
            gHh.callback(device->waitedEvent, (tBTA_HH*)&answer);
            device->waitedEvent = 0;
            break;
        case BTA_HH_SET_RPT_EVT:
        case BTA_HH_SET_PROTO_EVT:
        case BTA_HH_SET_IDLE_EVT:
            status.handle = device->handle;
            status.status = GetHandshakeStatus(message->received.result);
            gHh.callback(device->waitedEvent, (tBTA_HH*)&status);
            device->waitedEvent = 0;
            break;
        case BTA_HH_OPEN_EVT:
            connection.status = message->received.result ? BTA_HH_ERR_PROTO : BTA_HH_OK;
            connection.handle = device->handle;
            bdcpy(connection.bda, device->address);
            gHh.callback(device->waitedEvent, (tBTA_HH*)&connection);
            bta_hh_trace_dev_db();
            device->waitedEvent = 0;
            if (connection.status == BTA_HH_OK) {
                device->isOpen = TRUE;
            }
            break;
        default:
            BTA_LOG(DEBUG, LogMsg_0(BTA_TRACE | BT_TRACE_DEBUG, "unknown transaction type"));
            break;
    }
    bta_sys_idle(BTA_ID_HID_HOST, device->app, device->address);
}

void bta_hh_ctrl_dat_act(HhDevice* device, HhMessage* message) {
    BT_HDR* data = message->received.data;
    u8* bytes = BT_DATA(data);
    tBTA_HH_HSDATA answer;

    BTA_LOG(DEBUG, LogMsg_1(BTA_TRACE | BT_TRACE_DEBUG, "Ctrl DATA received w4: event[%s]",
        (u32)GetWaitedName(device->waitedEvent)));
    answer.status = BTA_HH_OK;
    answer.handle = device->handle;
    switch (device->waitedEvent) {
        case BTA_HH_GET_IDLE_EVT:
            answer.rsp_data.idle_rate = *bytes;
            break;
        case BTA_HH_GET_RPT_EVT:
            memcpy(&answer.rsp_data.rpt_data, data, sizeof(answer.rsp_data.rpt_data));
            break;
        case BTA_HH_GET_PROTO_EVT:
            answer.rsp_data.proto_mode = (u8)*bytes;
            break;
        default:
        case BTA_HH_SET_PROTO_EVT:
        case BTA_HH_SET_RPT_EVT:
        case BTA_HH_SET_IDLE_EVT:
            BTA_LOG(DEBUG, LogMsg_1(BTA_TRACE | BT_TRACE_DEBUG, "invalid  transaction type for DATA payload: 4_evt[%s]",
                (u32)GetWaitedName(device->waitedEvent)));
            break;
    }
    bta_sys_busy(BTA_ID_HID_HOST, device->app, device->address);
    bta_sys_idle(BTA_ID_HID_HOST, device->app, device->address);
    gHh.callback(device->waitedEvent, (tBTA_HH*)&answer);
    device->waitedEvent = 0;
    utl_freebuf((void**)&data);
}

void bta_hh_close_act(HhDevice* device, HhMessage* message) {
    tBTA_HH_CONN connection;
    tBTA_HH_CBDATA answer = {BTA_HH_OK, 0};
    u32 reason = message->received.result;
    u16 event = device->isUnplugged ? BTA_HH_VC_UNPLUG_EVT : BTA_HH_CLOSE_EVT;

    answer.handle = device->handle;
    answer.status = message->received.result;
    if (reason & (HID_REASON_CONNECT | HID_REASON_REQUEST | HID_REASON_CONFIG) ||
        reason == HID_AUTHENTICATION_FAILED || reason == HID_CHANNEL_FAILED || !device->isOpen) {
        // It never opened
        connection.handle = device->handle;
        connection.status = reason == HID_AUTHENTICATION_FAILED ? BTA_HH_ERR_AUTH_FAILED : BTA_HH_ERR;
        bdcpy(connection.bda, device->address);
        HID_HostCloseDev(device->handle);
        gHh.callback(BTA_HH_OPEN_EVT, (tBTA_HH*)&connection);
        bta_hh_trace_dev_db();
        return;
    }
    bta_hh_co_close(device->handle, device->app);
    bta_sys_conn_close(BTA_ID_HID_HOST, device->app, device->address);
    gHh.openCount--;
    device->isOpen = FALSE;
    if (answer.status) {
        answer.status = BTA_HH_ERR;
    }
    gHh.callback(event, (tBTA_HH*)&answer);
    if (device->isUnplugged) {
        HID_HostRemoveDev(device->handle);
        bta_hh_clean_up_kdev(device);
    }
    bta_hh_trace_dev_db();
    device->isUnplugged = FALSE;
    device->waitedEvent = 0;
    if (gHh.openCount == 0 && gHh.isDisabling) {
        bta_hh_disc_cmpl();
    }
}

void bta_hh_get_dscp_act(HhDevice* device, HhMessage* message) {
    gHh.callback(BTA_HH_GET_DSCP_EVT, (tBTA_HH*)&device->descriptor);
}

void bta_hh_maint_dev_act(HhDevice* device, HhMessage* message) {
    HhEdit* edit = &message->edit;
    tBTA_HH_CONN answer;
    u8 handle;

    answer.status = BTA_HH_ERR;
    answer.handle = HH_NO_HANDLE;
    switch (edit->action) {
        case BTA_HH_ADD_DEV_EVT:
            bdcpy(answer.bda, edit->address);
            if (device->handle == HH_NO_HANDLE) {
                if (HID_HostAddDev(edit->address, edit->attributes, &handle) == HID_OK) {
                    answer.handle = handle;
                    answer.status = BTA_HH_OK;
                    bta_hh_add_device_to_list(device, handle, edit->attributes, NULL, edit->subclass, edit->app);
                    gHh.indices[handle] = device->index;
                }
            } else {
                answer.handle = device->handle;
                answer.status = BTA_HH_OK;
            }
            bta_hh_trace_dev_db();
            break;
        case BTA_HH_RMV_DEV_EVT:
            answer.handle = edit->header.layer_specific;
            bdcpy(answer.bda, device->address);
            if (device->state != HH_STATE_CONNECTED) {
                if (HID_HostRemoveDev(answer.handle) == HID_OK) {
                    answer.status = BTA_HH_OK;
                    bta_hh_clean_up_kdev(device);
                }
            }
            break;
        default:
            BTA_LOG(DEBUG, LogMsg_0(BTA_TRACE | BT_TRACE_DEBUG, "invalid command"));
            break;
    }
    gHh.callback(edit->action, (tBTA_HH*)&answer);
}

// How many packets wait in each link
void bta_hh_get_acl_q_info(void) {
    tBTA_HH_ACL_QUEUE_INFO info;
    HhDevice* device;
    u8 count = 0;
    u8 i;
    L2cChannel* channel;
    L2cLink* link;

    memset(&info, 0, sizeof(info));
    for (i = 0; i < HH_DEVICES; i++) {
        device = &gHh.devices[i];
        if (device->isUsed && device->state == HH_STATE_CONNECTED) {
            info.queue_info[count].handle = device->handle;
            if ((channel = l2cu_find_ccb_by_cid(NULL, gHidHost.devices[device->handle].connection.interrupt)) != NULL) {
                if (((link = channel->link) != NULL) && link->isUsed) {
                    info.queue_info[count].num_queued = link->sending.count;
                    info.queue_info[count].num_not_acked = link->notAcked;
                }
            }
            count++;
        }
    }
    info.num_avail_buffs = gL2c.controllerWindow;
    info.num_buffs = gL2c.bufferCount;
    info.num_links = count;
    gHh.callback(BTA_HH_ACL_QUEUE_INFO_EVT, (tBTA_HH*)&info);
}

void bta_hh_write_dev_act(HhDevice* device, HhMessage* message) {
    tBTA_HH_CBDATA answer = {BTA_HH_OK, 0};
    u16 event = message->write.type - HID_MESSAGE_GET_REPORT + BTA_HH_GET_RPT_EVT;
    u8 status;

    answer.handle = device->handle;
    if ((status = HID_HostWriteDev(device->handle, message->write.type, message->write.param, message->write.value,
                                   message->write.report, message->write.data)) != HID_OK) {
        BTA_LOG(ERROR, LogMsg_1(BTA_TRACE | BT_TRACE_ERROR, "HID_HostWriteDev Error %d", status));
        answer.status = BTA_HH_ERR;
        if (message->write.type != HID_MESSAGE_CONTROL && message->write.type != HID_MESSAGE_DATA) {
            gHh.callback(event, (tBTA_HH*)&answer);
        } else if (message->write.param == HID_CONTROL_UNPLUG) {
            gHh.callback(BTA_HH_VC_UNPLUG_EVT, (tBTA_HH*)&answer);
        }
    } else {
        switch (message->write.type) {
            case HID_MESSAGE_SET_PROTOCOL:
            case HID_MESSAGE_GET_REPORT:
            case HID_MESSAGE_SET_REPORT:
            case HID_MESSAGE_GET_PROTOCOL:
            case HID_MESSAGE_GET_IDLE:
            case HID_MESSAGE_SET_IDLE:
                device->waitedEvent = event;
                break;
            case HID_MESSAGE_DATA:
            case HID_MESSAGE_CONTROL:
                if (message->write.param == HID_CONTROL_UNPLUG) {
                    device->isUnplugged = TRUE;
                }
                break;
            default:
            case HID_MESSAGE_MORE_DATA:
                BTA_LOG(DEBUG, LogMsg_1(BTA_TRACE | BT_TRACE_DEBUG, "bta_hh_write_dev_act:: cmd type = %d",
                    message->write.type));
                break;
        }
        if (message->write.type != HID_MESSAGE_CONTROL) {
            bta_sys_busy(BTA_ID_HID_HOST, device->app, device->address);
            bta_sys_idle(BTA_ID_HID_HOST, device->app, device->address);
        } else if (message->write.param == CONTROL_SUSPEND) {
            bta_sys_sco_close(BTA_ID_HID_HOST, device->app, device->address);
        } else if (message->write.param == CONTROL_EXIT_SUSPEND) {
            bta_sys_busy(BTA_ID_HID_HOST, device->app, device->address);
        }
    }
}

// Each event of the layer below becomes a message
static void OnHidEvent(u8 handle, u8 event, u32 result, BT_HDR* data) {
    HhReceived* message = NULL;
    u16 ownEvent = HH_EVENT_NONE;
    u8 i = 0;

    BTA_LOG(DEBUG, LogMsg_1(BTA_TRACE | BT_TRACE_DEBUG, "bta_hh_cback::HID_event [%s]", (u32)GetHidName(event)));
    switch (event) {
        case HID_EVENT_OPEN:
            ownEvent = HH_EVENT_OPENED;
            break;
        case HID_EVENT_CLOSE:
            ownEvent = HH_EVENT_CLOSED;
            break;
        case HID_EVENT_INTERRUPT_DATA:
            ownEvent = HH_EVENT_DATA;
            break;
        case HID_EVENT_HANDSHAKE:
            ownEvent = HH_EVENT_HANDSHAKE;
            break;
        case HID_EVENT_CONTROL_DATA:
            ownEvent = HH_EVENT_CONTROL_DATA;
            break;
        case HID_EVENT_RETRY:
            break;
        case HID_EVENT_INTERRUPT_MORE:
        case HID_EVENT_CONTROL_MORE:
            utl_freebuf((void**)&data);
            break;
        case HID_EVENT_UNPLUG:
            for (i = 0; i < HH_DEVICES; i++) {
                if (gHh.devices[i].handle == handle) {
                    gHh.devices[i].isUnplugged = TRUE;
                    break;
                }
            }
            break;
    }
    if (ownEvent != HH_EVENT_NONE && (message = GKI_getbuf(sizeof(*message) + sizeof(BT_HDR))) != NULL) {
        message->header.event = ownEvent;
        message->header.layer_specific = handle;
        message->result = result;
        message->data = data;
        bta_sys_sendmsg(message);
    }
}

static u8 GetHandshakeStatus(u32 result) {
    switch (result) {
        case HANDSHAKE_OK:
            return BTA_HH_OK;
        case HANDSHAKE_NOT_READY:
        case HANDSHAKE_BAD_REPORT:
        case HANDSHAKE_NOT_SUPPORTED:
        case HANDSHAKE_BAD_ARGUMENT:
            return result;
        default:
        case HANDSHAKE_UNKNOWN:
        case HANDSHAKE_FATAL:
            return BTA_HH_HS_ERROR;
    }
}

static const char* GetWaitedName(u16 event) {
    switch (event) {
        case BTA_HH_GET_RPT_EVT:
            return "BTA_HH_GET_RPT_EVT";
        case BTA_HH_SET_RPT_EVT:
            return "BTA_HH_SET_RPT_EVT";
        case BTA_HH_GET_PROTO_EVT:
            return "BTA_HH_GET_PROTO_EVT";
        case BTA_HH_SET_PROTO_EVT:
            return "BTA_HH_SET_PROTO_EVT";
        case BTA_HH_GET_IDLE_EVT:
            return "BTA_HH_GET_IDLE_EVT";
        case BTA_HH_SET_IDLE_EVT:
            return "BTA_HH_SET_IDLE_EVT";
        case BTA_HH_OPEN_EVT:
            return "BTA_HH_OPEN_EVT";
        default:
            return "Unknown event";
    }
}

static const char* GetHidName(u16 event) {
    switch (event) {
        case HID_EVENT_OPEN:
            return "HID_HDEV_EVT_OPEN";
        case HID_EVENT_CLOSE:
            return "HID_HDEV_EVT_CLOSE";
        case HID_EVENT_RETRY:
            return "HID_HDEV_EVT_RETRYING";
        case HID_EVENT_INTERRUPT_DATA:
            return "HID_HDEV_EVT_INTR_DATA";
        case HID_EVENT_INTERRUPT_MORE:
            return "HID_HDEV_EVT_INTR_DATC";
        case HID_EVENT_CONTROL_DATA:
            return "HID_HDEV_EVT_CTRL_DATA";
        case HID_EVENT_CONTROL_MORE:
            return "HID_HDEV_EVT_CTRL_DATC";
        case HID_EVENT_HANDSHAKE:
            return "HID_HDEV_EVT_HANDSHAKE";
        case HID_EVENT_UNPLUG:
            return "HID_HDEV_EVT_VC_UNPLUG";
        default:
            return "Unknown HID event";
    }
}
