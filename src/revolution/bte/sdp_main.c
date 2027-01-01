#include "revolution/bte_manager.h"
#include "revolution/bte_sdp.h"

#include <string.h>

static void OnConnect(BD_ADDR address, u16 channel, u16 service, u8 id);
static void OnConnected(u16 channel, u16 result);
static void OnConfig(u16 channel, L2cConfig* config);
static void OnConfigured(u16 channel, L2cConfig* config);
static void OnDisconnect(u16 channel, u8 mustAnswer);
static void OnData(u16 channel, BT_HDR* message);
static void OnDisconnected(u16 channel, u16 result);

Sdp gSdp;

void sdp_init(void) {
    memset(&gSdp, 0, sizeof(gSdp));
    gSdp.config.hasMtu = TRUE;
    gSdp.config.mtu = SDP_MTU;
    gSdp.config.hasFlushTimeout = TRUE;
    gSdp.config.flushTimeout = L2C_NO_TIMEOUT;
    gSdp.maxAnswerSize = SDP_MTU - 16;
    gSdp.maxRecords = SDP_MAX_HANDLES;

    if (!BTM_SetSecurityLevel(FALSE, "Service Discovery", 0, 0, SDP_SERVICE, 0, 0)) {
        SDP_LOG(ERROR, LogMsg_0(SDP_TRACE | BT_TRACE_ERROR, "Security Registration Server failed"));
        return;
    }
    if (!BTM_SetSecurityLevel(TRUE, "Service Discovery", 0, 0, SDP_SERVICE, 0, 0)) {
        SDP_LOG(ERROR, LogMsg_0(SDP_TRACE | BT_TRACE_ERROR, "Security Registration for Client failed"));
        return;
    }

    gSdp.traceLevel = BT_LEVEL_NONE;
    gSdp.callbacks.onConnect = OnConnect;
    gSdp.callbacks.onConnected = OnConnected;
    gSdp.callbacks.onPending = NULL;
    gSdp.callbacks.onConfig = OnConfig;
    gSdp.callbacks.onConfigured = OnConfigured;
    gSdp.callbacks.onDisconnect = OnDisconnect;
    gSdp.callbacks.onDisconnected = OnDisconnected;
    gSdp.callbacks.onQosViolation = NULL;
    gSdp.callbacks.onData = OnData;
    gSdp.callbacks.onCongestion = NULL;
    if (!L2CA_Register(SDP_SERVICE, &gSdp.callbacks)) {
        SDP_LOG(ERROR, LogMsg_0(SDP_TRACE | BT_TRACE_ERROR, "SDP Registration failed"));
    }
}

static void OnConnect(BD_ADDR address, u16 channel, u16 service, u8 id) {
    SdpConnection* connection;

    if ((connection = sdpu_allocate_ccb()) == NULL) {
        return;
    }

    connection->state = SDP_STATE_CONFIG;
    memcpy(&connection->address[0], address, sizeof(BD_ADDR));
    connection->channel = channel;
    L2CA_ConnectRsp(address, id, channel, L2C_CONNECT_OK, L2C_CONNECT_OK);
    L2CA_ConfigReq(channel, &gSdp.config);
    SDP_LOG(EVENT,
            LogMsg_1(SDP_TRACE | BT_TRACE_EVENT, "SDP - Rcvd L2CAP conn ind, sent config req, CID 0x%x",
                     connection->channel));
}

static void OnConnected(u16 channel, u16 result) {
    SdpConnection* connection;

    if ((connection = sdpu_find_ccb_by_cid(channel)) == NULL) {
        SDP_LOG(WARNING, LogMsg_1(SDP_TRACE | BT_TRACE_WARNING, "SDP - Rcvd conn cnf for unknown CID 0x%x", channel));
        return;
    }

    if (result == L2C_CONNECT_OK && connection->state == SDP_STATE_CONNECT) {
        connection->state = SDP_STATE_CONFIG;
        L2CA_ConfigReq(channel, &gSdp.config);
        SDP_LOG(EVENT,
                LogMsg_1(SDP_TRACE | BT_TRACE_EVENT, "SDP - got conn cnf, sent cfg req, CID: 0x%x",
                         connection->channel));
    } else {
        SDP_LOG(WARNING,
                LogMsg_2(SDP_TRACE | BT_TRACE_WARNING, "SDP - Rcvd conn cnf with error: 0x%x  CID 0x%x", result,
                         connection->channel));
        if (connection->callback) {
            if (result == HCI_ERROR_REJECTED_SECURITY || result == HCI_ERROR_AUTHENTICATION ||
                result == HCI_ERROR_NO_PAIRING || result == HCI_ERROR_NO_UNIT_KEY || result == HCI_ERROR_NO_KEY) {
                (*connection->callback)(SDP_SECURITY_FAILED);
            } else if (result == HCI_ERROR_REJECTED_DEVICE) {
                (*connection->callback)(SDP_CONNECT_REJECTED);
            } else {
                (*connection->callback)(SDP_CONNECT_FAILED);
            }
        }
        sdpu_release_ccb(connection);
    }
}

static void OnConfig(u16 channel, L2cConfig* config) {
    SdpConnection* connection;

    if ((connection = sdpu_find_ccb_by_cid(channel)) == NULL) {
        SDP_LOG(WARNING,
                LogMsg_1(SDP_TRACE | BT_TRACE_WARNING, "SDP - Rcvd L2CAP cfg ind, unknown CID: 0x%x", channel));
        return;
    }

    if (!config->hasMtu) {
        connection->peerMtu = (L2C_DEFAULT_MTU > SDP_MTU) ? SDP_MTU : L2C_DEFAULT_MTU;
    } else {
        if (config->mtu > SDP_MTU) {
            connection->peerMtu = SDP_MTU;
        } else {
            connection->peerMtu = config->mtu;
        }
    }

    config->hasFlushTimeout = FALSE;
    config->hasMtu = FALSE;
    config->result = L2C_CONFIG_OK;
    L2CA_ConfigRsp(channel, config);
    SDP_LOG(EVENT, LogMsg_1(SDP_TRACE | BT_TRACE_EVENT, "SDP - Rcvd cfg ind, sent cfg cfm, CID: 0x%x", channel));

    connection->flags |= SDP_PEER_CONFIGURED;
    if (connection->flags & SDP_WE_CONFIGURED) {
        connection->state = SDP_STATE_CONNECTED;
        if (connection->flags & SDP_IS_CLIENT) {
            sdp_disc_connected(connection);
        } else {
            btu_start_timer(&connection->timer, BTU_TIMER_SDP, SDP_TIMEOUT);
        }
    }
}

static void OnConfigured(u16 channel, L2cConfig* config) {
    SdpConnection* connection;

    SDP_LOG(EVENT,
            LogMsg_2(SDP_TRACE | BT_TRACE_EVENT, "SDP - Rcvd cfg cfm, CID: 0x%x  Result: %d", channel, config->result));
    if ((connection = sdpu_find_ccb_by_cid(channel)) == NULL) {
        SDP_LOG(WARNING,
                LogMsg_1(SDP_TRACE | BT_TRACE_WARNING, "SDP - Rcvd L2CAP cfg ind, unknown CID: 0x%x", channel));
        return;
    }

    if (config->result == L2C_CONFIG_OK) {
        connection->flags |= SDP_WE_CONFIGURED;
        if (connection->flags & SDP_PEER_CONFIGURED) {
            connection->state = SDP_STATE_CONNECTED;
            if (connection->flags & SDP_IS_CLIENT) {
                sdp_disc_connected(connection);
            } else {
                btu_start_timer(&connection->timer, BTU_TIMER_SDP, SDP_TIMEOUT);
            }
        }
    } else {
        sdp_disconnect(connection, SDP_CONFIG_FAILED);
    }
}

static void OnDisconnect(u16 channel, u8 mustAnswer) {
    SdpConnection* connection;

    if ((connection = sdpu_find_ccb_by_cid(channel)) == NULL) {
        SDP_LOG(WARNING, LogMsg_1(SDP_TRACE | BT_TRACE_WARNING, "SDP - Rcvd L2CAP disc, unknown CID: 0x%x", channel));
        return;
    }

    if (mustAnswer) {
        L2CA_DisconnectRsp(channel);
    }
    SDP_LOG(EVENT, LogMsg_1(SDP_TRACE | BT_TRACE_EVENT, "SDP - Rcvd L2CAP disc, CID: 0x%x", channel));
    if (connection->callback) {
        (*connection->callback)(connection->state == SDP_STATE_CONNECTED ? SDP_OK : SDP_CONNECT_FAILED);
    }
    sdpu_release_ccb(connection);
}

static void OnData(u16 channel, BT_HDR* message) {
    SdpConnection* connection;

    if ((connection = sdpu_find_ccb_by_cid(channel)) != NULL) {
        if (connection->state == SDP_STATE_CONNECTED) {
            if (connection->flags & SDP_IS_CLIENT) {
                sdp_disc_server_rsp(connection, message);
            } else {
                sdp_server_handle_client_req(connection, message);
            }
        } else {
            SDP_LOG(WARNING,
                    LogMsg_2(SDP_TRACE | BT_TRACE_WARNING, "SDP - Ignored L2CAP data while in state: %d, CID: 0x%x",
                             connection->state, channel));
        }
    } else {
        SDP_LOG(WARNING, LogMsg_1(SDP_TRACE | BT_TRACE_WARNING, "SDP - Rcvd L2CAP data, unknown CID: 0x%x", channel));
    }
    GKI_freebuf(message);
}

SdpConnection* sdp_conn_originate(u8* address) {
    SdpConnection* connection;
    u16 channel;

    if ((connection = sdpu_allocate_ccb()) == NULL) {
        SDP_LOG(WARNING, LogMsg_0(SDP_TRACE | BT_TRACE_WARNING, "SDP - no spare CCB for orig"));
        return NULL;
    }

    SDP_LOG(EVENT, LogMsg_0(SDP_TRACE | BT_TRACE_EVENT, "SDP - Originate started"));
    connection->flags |= SDP_IS_CLIENT;
    memcpy(connection->address, address, sizeof(BD_ADDR));
    connection->state = SDP_STATE_CONNECT;
    channel = L2CA_ConnectReq(SDP_SERVICE, address);
    if (channel != 0) {
        connection->channel = channel;
        return connection;
    }

    SDP_LOG(WARNING, LogMsg_0(SDP_TRACE | BT_TRACE_WARNING, "SDP - Originate failed"));
    sdpu_release_ccb(connection);
    return NULL;
}

void sdp_disconnect(SdpConnection* connection, u16 reason) {
    SDP_LOG(EVENT, LogMsg_1(SDP_TRACE | BT_TRACE_EVENT, "SDP - disconnect  CID: 0x%x", connection->channel));
    if (connection->state != SDP_STATE_CONNECT) {
        L2CA_DisconnectReq(connection->channel);
        connection->reason = reason;
    } else {
        if (connection->callback) {
            (*connection->callback)(reason);
        }
        sdpu_release_ccb(connection);
    }
}

static void OnDisconnected(u16 channel, u16 result) {
    SdpConnection* connection;

    if ((connection = sdpu_find_ccb_by_cid(channel)) == NULL) {
        SDP_LOG(WARNING,
                LogMsg_1(SDP_TRACE | BT_TRACE_WARNING, "SDP - Rcvd L2CAP disc cfm, unknown CID: 0x%x", channel));
        return;
    }

    SDP_LOG(EVENT, LogMsg_1(SDP_TRACE | BT_TRACE_EVENT, "SDP - Rcvd L2CAP disc cfm, CID: 0x%x", channel));
    if (connection->callback) {
        (*connection->callback)(connection->reason);
    }
    sdpu_release_ccb(connection);
}

void sdp_conn_timeout(SdpConnection* connection) {
    SDP_LOG(EVENT,
            LogMsg_2(SDP_TRACE | BT_TRACE_EVENT, "SDP - CCB timeout in state: %d  CID: 0x%x", connection->state,
                     connection->channel));
    L2CA_DisconnectReq(connection->channel);
    if (connection->callback) {
        (*connection->callback)(SDP_CONNECT_FAILED);
    }
    sdpu_release_ccb(connection);
}
