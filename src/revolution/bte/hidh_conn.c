#include "revolution/bte_hid.h"

#include <string.h>

static void OnConnect(BD_ADDR address, u16 channel, u16 service, u8 id);
static void OnConnected(u16 channel, u16 result);
static void OnConfig(u16 channel, L2cConfig* config);
static void OnConfigured(u16 channel, L2cConfig* config);
static void OnDisconnect(u16 channel, u8 mustAnswer);
static void OnDisconnected(u16 channel, u16 result);
static void OnCongestion(u16 channel, u8 isCongested);
static void OnData(u16 channel, BT_HDR* message);
static u8 FindDevice(u16 channel);

static const L2cCallbacks sCallbacks = {
    &OnConnect,    &OnConnected,    NULL, &OnConfig, &OnConfigured,
    &OnDisconnect, &OnDisconnected, NULL, &OnData,   &OnCongestion,
};

u8 hidh_conn_reg(void) {
    int i;

    gHidHost.config.hasMtu = TRUE;
    gHidHost.config.mtu = HID_HOST_MTU;
    gHidHost.config.hasFlushTimeout = TRUE;
    gHidHost.config.flushTimeout = L2C_NO_TIMEOUT;
    if (!L2CA_Register(HID_SERVICE_CONTROL, (L2cCallbacks*)&sCallbacks)) {
        HID_LOG(ERROR, LogMsg_0(HID_TRACE | BT_TRACE_ERROR, "HID Control Registration failed"));
        return HID_CHANNEL_FAILED;
    }
    if (!L2CA_Register(HID_SERVICE_INTERRUPT, (L2cCallbacks*)&sCallbacks)) {
        L2CA_Deregister(HID_SERVICE_CONTROL);
        HID_LOG(ERROR, LogMsg_0(HID_TRACE | BT_TRACE_ERROR, "HID Interrupt Registration failed"));
        return HID_CHANNEL_FAILED;
    }

    for (i = 0; i < HID_DEVICES; i++) {
        gHidHost.devices[i].isUsed = FALSE;
        gHidHost.devices[i].connection.state = HID_STATE_IDLE;
    }
    return HID_OK;
}

u8 hidh_conn_disconnect(u8 device) {
    HidConnection* connection = &gHidHost.devices[device].connection;

    HID_LOG(EVENT, LogMsg_0(HID_TRACE | BT_TRACE_EVENT, "HID - disconnect"));
    if (connection->control || connection->interrupt) {
        connection->state = HID_STATE_DISCONNECTING;
        if (connection->interrupt) {
            L2CA_DisconnectReq(connection->interrupt);
        }
        if (connection->control) {
            L2CA_DisconnectReq(connection->control);
        }
    } else {
        connection->state = HID_STATE_IDLE;
    }
    return HID_OK;
}

// Of a connection of the device
void hidh_sec_check_complete_term(BD_ADDR address, void* data, u8 result) {
    HidDevice* owner = data;
    u8 device = owner - gHidHost.devices;

    if (result == BTM_OK && owner->connection.state == HID_STATE_SECURITY) {
        owner->connection.reason = HID_OK;
        owner->connection.state = HID_STATE_INTERRUPT;
        L2CA_ConnectRsp(owner->address, owner->connection.controlRequest, owner->connection.control, L2C_CONNECT_OK,
                        L2C_CONNECT_OK);
        L2CA_ConfigReq(owner->connection.control, &gHidHost.config);
    } else if (result != BTM_OK) {
        owner->connection.reason = HID_AUTHENTICATION_FAILED;
        hidh_conn_disconnect(device);
    }
}

static void OnConnect(BD_ADDR address, u16 channel, u16 service, u8 id) {
    HidConnection* connection;
    u8 isAccepted = TRUE;
    int i;
    HidDevice* owner;

    HID_LOG(EVENT,
            LogMsg_2(HID_TRACE | BT_TRACE_EVENT, "HID - Rcvd L2CAP conn ind, PSM: 0x%04x  CID 0x%x", service, channel));
    for (i = 0; i < HID_DEVICES; i++) {
        if (gHidHost.devices[i].isUsed && memcmp(address, gHidHost.devices[i].address, BD_ADDR_LEN) == 0) {
            break;
        }
    }
    if (i == HID_DEVICES) {
        L2CA_ConnectRsp(address, id, channel, L2C_CONNECT_SECURITY, 0);
        return;
    }

    connection = &gHidHost.devices[i].connection;
    owner = &gHidHost.devices[i];
    if (service == HID_SERVICE_INTERRUPT) {
        if (connection->control == 0) {
            HID_LOG(WARNING,
                    LogMsg_0(HID_TRACE | BT_TRACE_WARNING, "HID - Rcvd INTR L2CAP conn ind, but no CTL channel"));
            isAccepted = FALSE;
        }
        if (connection->state != HID_STATE_INTERRUPT) {
            HID_LOG(WARNING,
                    LogMsg_1(HID_TRACE | BT_TRACE_WARNING, "HID - Rcvd INTR L2CAP conn ind, wrong state: %d",
                             connection->state));
            isAccepted = FALSE;
        }
    } else {
        if (connection->state != HID_STATE_IDLE) {
            HID_LOG(WARNING,
                    LogMsg_1(HID_TRACE | BT_TRACE_WARNING, "HID - Rcvd CTL L2CAP conn ind, wrong state: %d",
                             connection->state));
            isAccepted = FALSE;
        }
    }

    if (!isAccepted) {
        L2CA_ConnectRsp(address, id, channel, L2C_CONNECT_NO_RESOURCES, L2C_CONNECT_OK);
        return;
    }

    if (service == HID_SERVICE_CONTROL) {
        connection->flags = 0;
        connection->control = channel;
        connection->controlRequest = id;
        connection->reason = HID_REASON_CONNECT;
        connection->state = HID_STATE_SECURITY;
        btm_sec_mx_access_request(owner->address, HID_SERVICE_CONTROL, FALSE, BTM_PROTOCOL_HID,
                                  (owner->attributes & HID_IS_SECURE) ? 1U : 2U, &hidh_sec_check_complete_term, owner);
        return;
    }

    connection->state = HID_STATE_CONFIG;
    connection->interrupt = channel;
    L2CA_ConnectRsp(address, id, channel, L2C_CONNECT_OK, L2C_CONNECT_OK);
    L2CA_ConfigReq(channel, &gHidHost.config);
    HID_LOG(EVENT,
            LogMsg_2(HID_TRACE | BT_TRACE_EVENT, "HID - Rcvd L2CAP conn ind, sent config req, PSM: 0x%04x  CID 0x%x",
                     service, channel));
}

void hidh_proc_repage_timeout(BtTimer* timer) {
    hidh_conn_initiate((u32)timer->param);
    ++gHidHost.devices[(u32)timer->param].tries;
    (*gHidHost.callback)((u32)timer->param, HID_EVENT_RETRY, gHidHost.devices[(u32)timer->param].tries, NULL);
}

// Of a connection of ours
void hidh_sec_check_complete_orig(BD_ADDR address, void* data, u8 result) {
    HidDevice* owner = data;
    u8 device = owner - gHidHost.devices;
    u32 reason;

    if (result == BTM_OK && owner->connection.state == HID_STATE_SECURITY) {
        HID_LOG(EVENT, LogMsg_0(HID_TRACE | BT_TRACE_EVENT, "HID - Originator security pass."));
        owner->connection.reason = HID_OK;
        if ((owner->connection.interrupt =
                 L2CA_ConnectReq(HID_SERVICE_INTERRUPT, gHidHost.devices[device].address)) == 0) {
            HID_LOG(WARNING, LogMsg_0(HID_TRACE | BT_TRACE_WARNING, "HID - INTR Originate failed"));
            reason = HID_REASON_REQUEST;
            hidh_conn_disconnect(device);
            (*gHidHost.callback)(device, HID_EVENT_CLOSE, reason, NULL);
            return;
        } else {
            owner->connection.state = HID_STATE_INTERRUPT;
        }
    }

    if (result != BTM_OK && owner->connection.state == HID_STATE_SECURITY) {
        owner->connection.reason = HID_AUTHENTICATION_FAILED;
        hidh_conn_disconnect(device);
    }
}

static void OnConnected(u16 channel, u16 result) {
    u8 device;
    HidConnection* connection = NULL;
    u32 reason;
    HidDevice* owner = NULL;

    if ((device = FindDevice(channel)) != HID_DEVICES) {
        owner = &gHidHost.devices[device];
        connection = &gHidHost.devices[device].connection;
    }
    if (!connection || !(connection->flags & HID_FLAG_IS_OUT) ||
        (channel == connection->control && connection->state != HID_STATE_CONTROL) ||
        (channel == connection->interrupt && connection->state != HID_STATE_INTERRUPT)) {
        HID_LOG(WARNING, LogMsg_1(HID_TRACE | BT_TRACE_WARNING, "HID - Rcvd unexpected conn cnf, CID 0x%x ", channel));
        return;
    }

    if (result != L2C_CONNECT_OK) {
        if (channel == connection->control) {
            connection->control = 0;
        } else {
            connection->interrupt = 0;
        }
        hidh_conn_disconnect(device);
        reason = HID_REASON_CONNECT | result;
        (*gHidHost.callback)(device, HID_EVENT_CLOSE, reason, NULL);
        return;
    }

    if (channel == connection->control) {
        connection->state = HID_STATE_SECURITY;
        connection->reason = HID_REASON_CONNECT;
        btm_sec_mx_access_request(owner->address, HID_SERVICE_CONTROL, TRUE, BTM_PROTOCOL_HID,
                                  (owner->attributes & HID_IS_SECURE) ? 1U : 2U, &hidh_sec_check_complete_orig, owner);
    } else {
        connection->state = HID_STATE_CONFIG;
    }
    L2CA_ConfigReq(channel, &gHidHost.config);
    HID_LOG(EVENT, LogMsg_1(HID_TRACE | BT_TRACE_EVENT, "HID - got CTRL conn cnf, sent cfg req, CID: 0x%x", channel));
}

static void OnConfig(u16 channel, L2cConfig* config) {
    u8 device;
    HidConnection* connection = NULL;
    HidDevice* owner;

    if ((device = FindDevice(channel)) != HID_DEVICES) {
        owner = &gHidHost.devices[device];
        connection = &gHidHost.devices[device].connection;
    }
    if (!connection) {
        HID_LOG(WARNING,
                LogMsg_1(HID_TRACE | BT_TRACE_WARNING, "HID - Rcvd L2CAP cfg ind, unknown CID: 0x%x", channel));
        return;
    }

    HID_LOG(EVENT, LogMsg_1(HID_TRACE | BT_TRACE_EVENT, "HID - Rcvd cfg ind, sent cfg cfm, CID: 0x%x", channel));
    if (!config->hasMtu || config->mtu > HID_HOST_MTU) {
        connection->peerMtu = HID_HOST_MTU;
    } else {
        connection->peerMtu = config->mtu;
    }

    config->hasFlushTimeout = FALSE;
    config->hasMtu = FALSE;
    config->result = L2C_CONFIG_OK;
    L2CA_ConfigRsp(channel, config);
    if (channel == connection->control) {
        connection->flags |= HID_FLAG_PEER_CONTROL;
    } else {
        connection->flags |= HID_FLAG_PEER_INTERRUPT;
    }
    if ((connection->flags & HID_FLAG_ALL_CONFIGURED) == HID_FLAG_ALL_CONFIGURED &&
        connection->state == HID_STATE_CONFIG) {
        connection->state = HID_STATE_CONNECTED;
        gHidHost.devices[device].isConnected = TRUE;
        (*gHidHost.callback)(device, HID_EVENT_OPEN, 0, NULL);
    }
}

static void OnConfigured(u16 channel, L2cConfig* config) {
    u8 device;
    HidConnection* connection = NULL;
    u32 reason;

    HID_LOG(EVENT,
            LogMsg_2(HID_TRACE | BT_TRACE_EVENT, "HID - Rcvd cfg cfm, CID: 0x%x  Result: %d", channel, config->result));
    if ((device = FindDevice(channel)) != HID_DEVICES) {
        connection = &gHidHost.devices[device].connection;
    }
    if (connection == NULL) {
        HID_LOG(WARNING,
                LogMsg_1(HID_TRACE | BT_TRACE_WARNING, "HID - Rcvd L2CAP cfg ind, unknown CID: 0x%x", channel));
        return;
    }

    if (config->result != L2C_CONFIG_OK) {
        hidh_conn_disconnect(device);
        reason = HID_REASON_CONFIG | config->result;
        (*gHidHost.callback)(device, HID_EVENT_CLOSE, reason, NULL);
        return;
    }

    if (channel == connection->control) {
        connection->flags |= HID_FLAG_OUR_CONTROL;
    } else {
        connection->flags |= HID_FLAG_OUR_INTERRUPT;
    }
    if ((connection->flags & HID_FLAG_ALL_CONFIGURED) == HID_FLAG_ALL_CONFIGURED &&
        connection->state == HID_STATE_CONFIG) {
        connection->state = HID_STATE_CONNECTED;
        gHidHost.devices[device].isConnected = TRUE;
        (*gHidHost.callback)(device, HID_EVENT_OPEN, 0, NULL);
    }
}

static void OnDisconnect(u16 channel, u8 mustAnswer) {
    u8 device;
    HidConnection* connection = NULL;
    u16 error = HCI_OK;
    u16 reason;

    if ((device = FindDevice(channel)) != HID_DEVICES) {
        connection = &gHidHost.devices[device].connection;
    }
    if (connection == NULL) {
        HID_LOG(WARNING, LogMsg_1(HID_TRACE | BT_TRACE_WARNING, "HID - Rcvd L2CAP disc, unknown CID: 0x%x", channel));
        return;
    }

    if (mustAnswer) {
        L2CA_DisconnectRsp(channel);
    }
    HID_LOG(EVENT, LogMsg_1(HID_TRACE | BT_TRACE_EVENT, "HID - Rcvd L2CAP disc, CID: 0x%x", channel));
    connection->state = HID_STATE_DISCONNECTING;
    if (channel == connection->control) {
        connection->control = 0;
    } else {
        connection->interrupt = 0;
    }

    if (!connection->control && !connection->interrupt) {
        gHidHost.devices[device].isConnected = FALSE;
        connection->state = HID_STATE_IDLE;
        if (!mustAnswer) {
            error = btm_get_acl_disc_reason_code();
        }
        reason = connection->reason;
        if (error == HCI_ERROR_AUTHENTICATION || error == HCI_ERROR_NO_KEY || error == HCI_ERROR_REJECTED_SECURITY ||
            error == HCI_ERROR_NO_PAIRING || error == HCI_ERROR_UNIT_KEY_USED || error == HCI_ERROR_NO_UNIT_KEY ||
            error == HCI_ERROR_ENCRYPTION_MODE || error == HCI_ERROR_REPEATED_ATTEMPTS) {
            reason = HID_AUTHENTICATION_FAILED;
        }
        (*gHidHost.callback)(device, HID_EVENT_CLOSE, reason, NULL);
    }
}

static void OnDisconnected(u16 channel, u16 result) {
    u8 device;
    HidConnection* connection = NULL;

    if ((device = FindDevice(channel)) != HID_DEVICES) {
        connection = &gHidHost.devices[device].connection;
    }
    if (!connection) {
        HID_LOG(WARNING,
                LogMsg_1(HID_TRACE | BT_TRACE_WARNING, "HID - Rcvd L2CAP disc cfm, unknown CID: 0x%x", channel));
        return;
    }

    HID_LOG(EVENT, LogMsg_1(HID_TRACE | BT_TRACE_EVENT, "HID - Rcvd L2CAP disc cfm, CID: 0x%x", channel));
    if (channel == connection->control) {
        connection->control = 0;
    } else {
        connection->interrupt = 0;
    }

    if (!connection->control && !connection->interrupt) {
        gHidHost.devices[device].isConnected = FALSE;
        connection->state = HID_STATE_IDLE;
        (*gHidHost.callback)(device, HID_EVENT_CLOSE, connection->reason, NULL);
    }
}

static void OnCongestion(u16 channel, u8 isCongested) {
    u8 device;
    HidConnection* connection = NULL;

    if ((device = FindDevice(channel)) != HID_DEVICES) {
        connection = &gHidHost.devices[device].connection;
    }
    if (!connection) {
        HID_LOG(WARNING,
                LogMsg_1(HID_TRACE | BT_TRACE_WARNING, "HID - Rcvd L2CAP congestion status, unknown CID: 0x%x",
                         channel));
        return;
    }

    HID_LOG(EVENT,
            LogMsg_2(HID_TRACE | BT_TRACE_EVENT, "HID - Rcvd L2CAP congestion status, CID: 0x%x  Cong: %d", channel,
                     isCongested));
    if (isCongested) {
        connection->flags |= HID_FLAG_CONGESTED;
    } else {
        connection->flags &= ~HID_FLAG_CONGESTED;
    }
}

static void OnData(u16 channel, BT_HDR* message) {
    u8* data = BT_DATA(message);
    u8 type;
    u8 param;
    u8 report;
    u8 event;
    u8 device;
    HidConnection* connection = NULL;

    if ((device = FindDevice(channel)) != HID_DEVICES) {
        connection = &gHidHost.devices[device].connection;
    }
    if (!connection) {
        HID_LOG(WARNING, LogMsg_1(HID_TRACE | BT_TRACE_WARNING, "HID - Rcvd L2CAP data, unknown CID: 0x%x", channel));
        GKI_freebuf(message);
        return;
    }

    type = HID_MESSAGE_TYPE(*data);
    param = HID_MESSAGE_PARAM(*data);
    report = param & 3;
    ++data;
    --message->len;
    ++message->offset;

    switch (type) {
    case HID_MESSAGE_HANDSHAKE:
        (*gHidHost.callback)(device, HID_EVENT_HANDSHAKE, param, NULL);
        GKI_freebuf(message);
        break;
    case HID_MESSAGE_CONTROL:
        switch (param) {
        case HID_CONTROL_UNPLUG:
            hidh_conn_disconnect(device);
            (*gHidHost.callback)(device, HID_EVENT_UNPLUG, 0, NULL);
            break;
        default:
            break;
        }
        GKI_freebuf(message);
        break;
    case HID_MESSAGE_DATA:
        event = gHidHost.devices[device].connection.interrupt == channel ? HID_EVENT_INTERRUPT_DATA
                                                                         : HID_EVENT_CONTROL_DATA;
        (*gHidHost.callback)(device, event, report, message);
        break;
    case HID_MESSAGE_MORE_DATA:
        event = gHidHost.devices[device].connection.interrupt == channel ? HID_EVENT_INTERRUPT_MORE
                                                                         : HID_EVENT_CONTROL_MORE;
        (*gHidHost.callback)(device, event, report, message);
        break;
    default:
        GKI_freebuf(message);
        break;
    }
}

// What does not fit in a message goes in more of them, the last one shorter than the others
u8 hidh_conn_snd_data(u8 device, u8 type, u8 param, u16 value, u8 report, BT_HDR* message) {
    HidConnection* connection = &gHidHost.devices[device].connection;
    BT_HDR* part;
    u8* data;
    u16 copied;
    u8 isSplit = FALSE;
    u16 size;
    u16 channel;
    u8 pool;
    u8 valueSize = 0;
    u8 isLastEmpty = FALSE;

    if (connection->flags & HID_FLAG_CONGESTED) {
        if (message) {
            GKI_freebuf(message);
        }
        return HID_CONGESTED;
    }

    switch (type) {
    case HID_MESSAGE_CONTROL:
    case HID_MESSAGE_GET_REPORT:
    case HID_MESSAGE_SET_REPORT:
    case HID_MESSAGE_GET_PROTOCOL:
    case HID_MESSAGE_SET_PROTOCOL:
    case HID_MESSAGE_GET_IDLE:
    case HID_MESSAGE_SET_IDLE:
        channel = connection->control;
        pool = GKI_POOL_COMMAND;
        break;
    case HID_MESSAGE_DATA:
        channel = connection->interrupt;
        pool = GKI_POOL_COMMAND;
        break;
    default:
        return HID_BAD_ARGUMENT;
    }

    if (type == HID_MESSAGE_SET_IDLE) {
        valueSize = 1;
    } else if (type == HID_MESSAGE_GET_REPORT && (param & 8) != 0) {
        valueSize = 2;
    }

    do {
        if (message == NULL || isLastEmpty) {
            if ((part = GKI_getpoolbuf(pool)) == NULL) {
                return HID_NO_RESOURCES;
            }
            part->offset = L2C_OFFSET;
            isSplit = FALSE;
            size = 0;
            copied = 0;
            isLastEmpty = FALSE;
        } else if (message->len > connection->peerMtu - 1) {
            if ((part = GKI_getpoolbuf(pool)) == NULL) {
                return HID_NO_RESOURCES;
            }
            part->offset = L2C_OFFSET;
            isSplit = TRUE;
            size = message->len;
            copied = connection->peerMtu - 1;
        } else {
            part = message;
            part->offset -= 1;
            isSplit = FALSE;
            size = message->len;
            copied = message->len;
        }

        data = BT_DATA(part);
        *data++ = HID_HEADER(type, param);
        if (type == HID_MESSAGE_GET_REPORT && report != 0) {
            *data = report;
            size = copied = 1;
        }

        if (isSplit) {
            memcpy(data, BT_DATA(message), copied);
            message->offset += copied;
            message->len -= copied;
        } else if (valueSize == 1) {
            data[copied] = value & 0xFF;
        } else if (valueSize == 2) {
            data[copied] = value & 0xFF;
            (data + copied)[1] = (value >> 8) & 0xFF;
        }

        part->len = copied + 1 + valueSize;
        size -= copied;
        if (connection->flags & HID_FLAG_CONGESTED || !L2CA_DataWrite(channel, part)) {
            return HID_CONGESTED;
        }

        if (size) {
            type = HID_MESSAGE_MORE_DATA;
        } else if (copied == connection->peerMtu - 1) {
            type = HID_MESSAGE_MORE_DATA;
            isLastEmpty = TRUE;
        }
    } while (size || isLastEmpty);
    return HID_OK;
}

u8 hidh_conn_initiate(u8 device) {
    HidDevice* owner = &gHidHost.devices[device];

    if (owner->connection.state != HID_STATE_IDLE) {
        return HID_CONNECTING;
    }

    owner->connection.control = 0;
    owner->connection.interrupt = 0;
    owner->connection.reason = HID_REASON_CONNECT;
    owner->connection.flags = HID_FLAG_IS_OUT;
    if ((owner->connection.control = L2CA_ConnectReq(HID_SERVICE_CONTROL, owner->address)) == 0) {
        HID_LOG(WARNING, LogMsg_0(HID_TRACE | BT_TRACE_WARNING, "HID - Originate failed"));
        device = (owner - gHidHost.devices) / sizeof(*owner); // Divides twice
        (*gHidHost.callback)(device, HID_EVENT_CLOSE, HID_CHANNEL_FAILED, NULL);
    } else {
        owner->connection.state = HID_STATE_CONTROL;
    }
    return HID_OK;
}

static u8 FindDevice(u16 channel) {
    u8 i;

    for (i = 0; i < HID_DEVICES; i++) {
        if (gHidHost.devices[i].isUsed && gHidHost.devices[i].connection.state != HID_STATE_IDLE &&
            (gHidHost.devices[i].connection.control == channel ||
             gHidHost.devices[i].connection.interrupt == channel)) {
            break;
        }
    }
    return i;
}

void hidh_conn_dereg(void) {
    L2CA_Deregister(HID_SERVICE_CONTROL);
    L2CA_Deregister(HID_SERVICE_INTERRUPT);
}
