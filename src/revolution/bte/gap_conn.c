#include "revolution/bte_gap.h"

#include <string.h>

static void OnConnect(BD_ADDR address, u16 channel, u16 service, u8 id);
static void OnConnected(u16 channel, u16 result);
static void OnConfig(u16 channel, L2cConfig* config);
static void OnConfigured(u16 channel, L2cConfig* config);
static void OnDisconnect(u16 channel, u8 mustAnswer);
static void OnData(u16 channel, BT_HDR* message);
static void OnCongestion(u16 channel, u8 isCongested);
static GapConnection* Find(u16 channel);
static void Release(GapConnection* connection);

void gap_conn_init(void) {
    gGap.callbacks.onConnect = &OnConnect;
    gGap.callbacks.onConnected = &OnConnected;
    gGap.callbacks.onPending = NULL;
    gGap.callbacks.onConfig = &OnConfig;
    gGap.callbacks.onConfigured = &OnConfigured;
    gGap.callbacks.onDisconnect = &OnDisconnect;
    gGap.callbacks.onDisconnected = NULL;
    gGap.callbacks.onQosViolation = NULL;
    gGap.callbacks.onData = &OnData;
    gGap.callbacks.onCongestion = &OnCongestion;
}

static void OnConnect(BD_ADDR address, u16 channel, u16 service, u8 id) {
    u16 i;
    GapConnection* connection;

    for (i = 0, connection = gGap.connections; i < GAP_CONNECTIONS; i++, connection++) {
        if (connection->state == GAP_STATE_LISTENING && connection->service == service &&
            (!connection->hasAddress || memcmp(address, connection->address, BD_ADDR_LEN) == 0)) {
            break;
        }
    }

    if (i == GAP_CONNECTIONS) {
        GAP_LOG(WARNING, LogMsg_0(GAP_TRACE | BT_TRACE_WARNING, "*******"));
        GAP_LOG(WARNING,
                LogMsg_0(GAP_TRACE | BT_TRACE_WARNING,
                         "WARNING: GAP Conn Indication for Unexpected Bd Addr...Disconnecting"));
        GAP_LOG(WARNING, LogMsg_0(GAP_TRACE | BT_TRACE_WARNING, "*******"));
        L2CA_DisconnectReq(channel);
        return;
    }

    connection->state = GAP_STATE_CONFIG;
    memcpy(connection->address, address, BD_ADDR_LEN);
    connection->channel = channel;
    L2CA_ConnectRsp(address, id, channel, L2C_CONNECT_OK, L2C_CONNECT_OK);
    GAP_LOG(EVENT,
            LogMsg_1(GAP_TRACE | BT_TRACE_EVENT, "GAP_CONN - Rcvd L2CAP conn ind, CID: 0x%x", connection->channel));
    L2CA_ConfigReq(channel, &connection->config);
}

static void OnConnected(u16 channel, u16 result) {
    GapConnection* connection = Find(channel);

    if (connection == NULL) {
        return;
    }

    if (result == L2C_CONNECT_OK && connection->state == GAP_STATE_CONNECT) {
        connection->state = GAP_STATE_CONFIG;
        L2CA_ConfigReq(channel, &connection->config);
    } else {
        if (connection->callback) {
            (*connection->callback)(connection->id, GAP_EVENT_CLOSED);
        }
        Release(connection);
    }
}

static void OnConfig(u16 channel, L2cConfig* config) {
    GapConnection* connection = Find(channel);

    if (connection == NULL) {
        return;
    }

    if (!config->hasMtu || config->mtu > GAP_MTU) {
        connection->peerMtu = GAP_MTU;
    } else {
        connection->peerMtu = config->mtu;
    }

    config->hasFlushTimeout = FALSE;
    config->hasMtu = FALSE;
    config->result = L2C_CONFIG_OK;
    L2CA_ConfigRsp(channel, config);
    connection->flags |= GAP_PEER_CONFIGURED;
    if (connection->flags & GAP_WE_CONFIGURED) {
        connection->state = GAP_STATE_CONNECTED;
        (*connection->callback)(connection->id, GAP_EVENT_OPENED);
    }
}

static void OnConfigured(u16 channel, L2cConfig* config) {
    GapConnection* connection = Find(channel);

    if (connection == NULL) {
        return;
    }

    if (config->result == L2C_CONFIG_OK) {
        connection->flags |= GAP_WE_CONFIGURED;
        if (connection->flags & GAP_PEER_CONFIGURED) {
            connection->state = GAP_STATE_CONNECTED;
            (*connection->callback)(connection->id, GAP_EVENT_OPENED);
        }
    } else {
        (*connection->callback)(connection->id, GAP_EVENT_CLOSED);
        Release(connection);
    }
}

static void OnDisconnect(u16 channel, u8 mustAnswer) {
    GapConnection* connection;

    GAP_LOG(EVENT, LogMsg_1(GAP_TRACE | BT_TRACE_EVENT, "GAP_CONN - Rcvd L2CAP disc, CID: 0x%x", channel));
    if ((connection = Find(channel)) == NULL) {
        return;
    }

    if (mustAnswer) {
        L2CA_DisconnectRsp(channel);
    }
    (*connection->callback)(connection->id, GAP_EVENT_CLOSED);
    Release(connection);
}

static void OnData(u16 channel, BT_HDR* message) {
    GapConnection* connection = Find(channel);

    if (connection == NULL) {
        GKI_freebuf(message);
        return;
    }

    if (connection->state == GAP_STATE_CONNECTED) {
        GKI_enqueue(&connection->received, message);
        (*connection->callback)(connection->id, GAP_EVENT_DATA);
    } else {
        GKI_freebuf(message);
    }
}

static void OnCongestion(u16 channel, u8 isCongested) {
    GapConnection* connection;
    u16 event;

    GAP_LOG(EVENT,
            LogMsg_2(GAP_TRACE | BT_TRACE_EVENT, "GAP_CONN - Rcvd L2CAP Is Congested (%d), CID: 0x%x", isCongested,
                     channel));
    if ((connection = Find(channel)) == NULL) {
        return;
    }

    event = isCongested ? GAP_EVENT_CONGESTED : GAP_EVENT_NOT_CONGESTED;
    (*connection->callback)(connection->id, event);
}

static GapConnection* Find(u16 channel) {
    u16 i;
    GapConnection* connection;

    for (i = 0, connection = gGap.connections; i < GAP_CONNECTIONS; i++, connection++) {
        if (connection->state != GAP_STATE_IDLE && connection->channel == channel) {
            return connection;
        }
    }
    return NULL;
}

static void Release(GapConnection* connection) {
    u16 i;
    u16 service = connection->service;

    while (connection->received.first) {
        GKI_freebuf(GKI_dequeue(&connection->received));
    }
    connection->state = GAP_STATE_IDLE;

    for (i = 0, connection = gGap.connections; i < GAP_CONNECTIONS; i++, connection++) {
        if (connection->state != GAP_STATE_IDLE && connection->service == service) {
            return;
        }
    }
    L2CA_Deregister(service);
}
