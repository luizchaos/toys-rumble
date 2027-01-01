#include "revolution/bte_serial.h"

// What comes from the channels

static void OnConnect(BD_ADDR address, u16 channel, u16 service, u8 id);
static void OnConnected(u16 channel, u16 result);
static void OnConfig(u16 channel, L2cConfig* config);
static void OnConfigured(u16 channel, L2cConfig* config);
static void OnQosViolation(BD_ADDR address);
static void OnDisconnect(u16 channel, u8 mustAnswer);
static void OnData(u16 channel, BT_HDR* message);
static void OnCongestion(u16 channel, u8 isCongested);

void rfcomm_l2cap_if_init(void) {
    L2cCallbacks* callbacks = &gRfc.callbacks;

    callbacks->onConnect = OnConnect;
    callbacks->onConnected = OnConnected;
    callbacks->onPending = NULL;
    callbacks->onConfig = OnConfig;
    callbacks->onConfigured = OnConfigured;
    callbacks->onDisconnect = OnDisconnect;
    callbacks->onDisconnected = NULL;
    callbacks->onQosViolation = OnQosViolation;
    callbacks->onData = OnData;
    callbacks->onCongestion = OnCongestion;
    L2CA_Register(RFC_SERVICE, callbacks);
}

static void OnConnect(BD_ADDR address, u16 channel, u16 service, u8 id) {
    RfcLink* link = rfc_alloc_multiplexer_channel(address, FALSE);

    rfc_save_lcid_mcb(link, channel);
    if (link == NULL) {
        L2CA_ConnectRsp(address, id, channel, L2C_CONNECT_NO_RESOURCES, 0);
        return;
    }
    link->channel = channel;
    rfc_mx_sm_execute(link, RFC_LINK_EVENT_CONNECT, &id);
}

static void OnConnected(u16 channel, u16 result) {
    RfcLink* link = rfc_find_lcid_mcb(channel);

    if (link == NULL) {
        RFC_LOG(ERROR, LogMsg_1(RFC_TRACE | BT_TRACE_ERROR, "RFCOMM_ConnectCnf LCID:0x%x", channel));
        return;
    }
    link->channel = channel;
    rfc_mx_sm_execute(link, RFC_LINK_EVENT_CONNECTED, &result);
}

static void OnConfig(u16 channel, L2cConfig* config) {
    RfcLink* link = rfc_find_lcid_mcb(channel);

    if (link == NULL) {
        RFC_LOG(ERROR, LogMsg_1(RFC_TRACE | BT_TRACE_ERROR, "RFCOMM_ConfigInd LCID:0x%x", channel));
        return;
    }
    rfc_mx_sm_execute(link, RFC_LINK_EVENT_CONFIG, config);
}

static void OnConfigured(u16 channel, L2cConfig* config) {
    RfcLink* link = rfc_find_lcid_mcb(channel);

    if (link == NULL) {
        RFC_LOG(ERROR, LogMsg_1(RFC_TRACE | BT_TRACE_ERROR, "RFCOMM_ConfigCnf LCID:0x%x", channel));
        return;
    }
    rfc_mx_sm_execute(link, RFC_LINK_EVENT_CONFIGURED, config);
}

static void OnQosViolation(BD_ADDR address) {}

static void OnDisconnect(u16 channel, u8 mustAnswer) {
    RfcLink* link = rfc_find_lcid_mcb(channel);

    if (mustAnswer) {
        L2CA_DisconnectRsp(channel);
    }
    if (link == NULL) {
        RFC_LOG(WARNING, LogMsg_1(RFC_TRACE | BT_TRACE_WARNING, "RFCOMM_DisconnectInd LCID:0x%x", channel));
        return;
    }
    rfc_mx_sm_execute(link, RFC_LINK_EVENT_LOST, NULL);
}

static void OnData(u16 channel, BT_HDR* message) {
    RfcLink* link = rfc_find_lcid_mcb(channel);
    RfcPort* port;
    u8 event;

    if (link == NULL) {
        RFC_LOG(WARNING, LogMsg_1(RFC_TRACE | BT_TRACE_WARNING, "RFCOMM_BufDataInd LCID:0x%x", channel));
        GKI_freebuf(message);
        return;
    }

    event = rfc_parse_data(link, &gRfc.frame, message);
    if (event == RFC_EVENT_BAD_FRAME) {
        GKI_freebuf(message);
        return;
    }

    if (gRfc.frame.port == RFC_MUX_PORT) {
        if (event == RFC_EVENT_DATA) {
            rfc_process_mx_message(link, message);
            return;
        }
        rfc_mx_sm_execute(link, event, NULL);
        GKI_freebuf(message);
        return;
    }

    if ((port = port_find_mcb_dlci_port(link, gRfc.frame.port)) == NULL || port->session.link == NULL) {
        if (event != RFC_EVENT_START) {
            if ((link->isStarter && !gRfc.frame.isCommand) || (!link->isStarter && gRfc.frame.isCommand)) {
                rfc_send_dm(link, gRfc.frame.port, gRfc.frame.isPoll);
            }
            GKI_freebuf(message);
            return;
        }
        // A port that waits for anybody
        if ((port = port_find_dlci_port(gRfc.frame.port)) == NULL) {
            rfc_send_dm(link, gRfc.frame.port, TRUE);
            GKI_freebuf(message);
            return;
        }
        link->ports[gRfc.frame.port] = port->index;
        port->session.link = link;
    }

    if (event == RFC_EVENT_DATA) {
        if (message->len > 0) {
            rfc_port_sm_execute(port, event, message);
        } else {
            GKI_freebuf(message);
        }
        if (gRfc.frame.credits != 0) {
            rfc_inc_credit(port, gRfc.frame.credits);
        }
        return;
    }
    rfc_port_sm_execute(port, event, NULL);
    GKI_freebuf(message);
}

static void OnCongestion(u16 channel, u8 isCongested) {
    RfcLink* link = rfc_find_lcid_mcb(channel);

    if (link == NULL) {
        RFC_LOG(ERROR, LogMsg_1(RFC_TRACE | BT_TRACE_ERROR, "RFCOMM_CongestionStatusInd dropped LCID:0x%x", channel));
        return;
    } else {
        RFC_LOG(EVENT, LogMsg_1(RFC_TRACE | BT_TRACE_EVENT, "RFCOMM_CongestionStatusInd LCID:0x%x", channel));
    }
    rfc_process_l2cap_congestion(link, isCongested);
}

RfcLink* rfc_find_lcid_mcb(u16 channel) {
    RfcLink* link;

    if (channel - L2C_FIRST_CHANNEL >= L2C_CHANNELS) {
        RFC_LOG(ERROR, LogMsg_1(RFC_TRACE | BT_TRACE_ERROR, "rfc_find_lcid_mcb LCID:0x%x", channel));
        return NULL;
    }
    if ((link = gRfc.channelLinks[channel - L2C_FIRST_CHANNEL]) != NULL) {
        if (link->channel != channel) {
            RFC_LOG(WARNING, LogMsg_2(RFC_TRACE | BT_TRACE_WARNING,
                "rfc_find_lcid_mcb LCID reused LCID:0x%x current:0x%x", channel, link->channel));
            return NULL;
        }
    }
    return link;
}

void rfc_save_lcid_mcb(RfcLink* link, u16 channel) {
    gRfc.channelLinks[channel - L2C_FIRST_CHANNEL] = link;
}
