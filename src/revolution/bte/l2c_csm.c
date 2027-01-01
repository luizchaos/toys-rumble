#include "revolution/bte_l2cap_private.h"

void forward_peer_data(L2cChannel* channel, BT_HDR* message);

static void OnClosed(L2cChannel* channel, u16 event, void* data);
static void OnSecurityOut(L2cChannel* channel, u16 event, void* data);
static void OnSecurityIn(L2cChannel* channel, u16 event, void* data);
static void OnWaitPeerConnect(L2cChannel* channel, u16 event, void* data);
static void OnWaitUserConnect(L2cChannel* channel, u16 event, void* data);
static void OnConfig(L2cChannel* channel, u16 event, void* data);
static void OnOpen(L2cChannel* channel, u16 event, void* data);
static void OnWaitPeerDisconnect(L2cChannel* channel, u16 event, void* data);
static void OnWaitUserDisconnect(L2cChannel* channel, u16 event, void* data);

void l2c_csm_execute(L2cChannel* channel, u16 event, void* data) {
    switch (channel->state) {
    case L2C_CHANNEL_CLOSED:
        OnClosed(channel, event, data);
        break;
    case L2C_CHANNEL_SECURITY_OUT:
        OnSecurityOut(channel, event, data);
        break;
    case L2C_CHANNEL_SECURITY_IN:
        OnSecurityIn(channel, event, data);
        break;
    case L2C_CHANNEL_WAIT_PEER_CONNECT:
        OnWaitPeerConnect(channel, event, data);
        break;
    case L2C_CHANNEL_WAIT_USER_CONNECT:
        OnWaitUserConnect(channel, event, data);
        break;
    case L2C_CHANNEL_CONFIG:
        OnConfig(channel, event, data);
        break;
    case L2C_CHANNEL_OPEN:
        OnOpen(channel, event, data);
        break;
    case L2C_CHANNEL_WAIT_PEER_DISCONNECT:
        OnWaitPeerDisconnect(channel, event, data);
        break;
    case L2C_CHANNEL_WAIT_USER_DISCONNECT:
        OnWaitUserDisconnect(channel, event, data);
        break;
    default:
        break;
    }
}

static void OnClosed(L2cChannel* channel, u16 event, void* data) {
    L2cConnectInfo* info = data;
    void (*onDisconnect)(u16, u8) = channel->service->callbacks.onDisconnect;
    void (*onConnected)(u16, u16) = channel->service->callbacks.onConnected;
    u16 id = channel->localId;

    L2C_LOG(EVENT, LogMsg_1(L2C_TRACE | BT_TRACE_EVENT, "L2CAP - st: CLOSED evt: %d", event));
    switch (event) {
    case L2C_EVENT_LINK_DISCONNECTED:
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API,
            "L2CAP - Calling Disconnect_Ind_Cb(), CID: 0x%04x  No Conf Needed", channel->localId));
        l2cu_release_ccb(channel);
        (*onDisconnect)(id, FALSE);
        break;
    case L2C_EVENT_LINK_CONNECTED:
        channel->state = L2C_CHANNEL_SECURITY_OUT;
        btm_sec_l2cap_access_req(channel->link->address, channel->service->service, channel->link->handle, TRUE,
                                 &l2c_link_sec_comp);
        break;
    case L2C_EVENT_LINK_FAILED:
        L2C_LOG(API, LogMsg_2(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling ConnectCfm_Cb(), CID: 0x%04x  Status: %d",
            channel->localId, info->status));
        l2cu_release_ccb(channel);
        (*onConnected)(id, info->status);
        break;
    case L2C_EVENT_CONNECT:
        if (btm_sec_l2cap_access_req(channel->link->address, channel->service->service, channel->link->handle, TRUE,
                                     &l2c_link_sec_comp) == BTM_STARTED) {
            channel->state = L2C_CHANNEL_SECURITY_OUT;
        }
        break;
    case L2C_EVENT_SECURITY_OK:
        l2cu_send_peer_connect_req(channel);
        channel->state = L2C_CHANNEL_WAIT_PEER_CONNECT;
        btu_start_timer(&channel->timer, BTU_TIMER_CHANNEL, L2C_CONNECT_TIME);
        break;
    case L2C_EVENT_SECURITY_FAILED:
        L2C_LOG(API, LogMsg_2(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling ConnectCfm_Cb(), CID: 0x%04x  Status: %d",
            channel->localId, L2C_CONNECT_TIMEOUT));
        l2cu_release_ccb(channel);
        (*onConnected)(id, L2C_CONNECT_SECURITY);
        break;
    case L2C_EVENT_PEER_CONNECT:
        channel->state = L2C_CHANNEL_SECURITY_IN;
        btm_sec_l2cap_access_req(channel->link->address, channel->service->service, channel->link->handle, FALSE,
                                 &l2c_link_sec_comp);
        break;
    case L2C_EVENT_TIMEOUT:
        L2C_LOG(API, LogMsg_2(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling ConnectCfm_Cb(), CID: 0x%04x  Status: %d",
            channel->localId, L2C_CONNECT_TIMEOUT));
        l2cu_release_ccb(channel);
        (*onConnected)(id, L2C_CONNECT_TIMEOUT);
        break;
    case L2C_EVENT_PEER_DATA:
    case L2C_EVENT_WRITE:
        GKI_freebuf(data);
        break;
    case L2C_EVENT_DISCONNECT:
        l2cu_release_ccb(channel);
        break;
    }
}

static void OnSecurityOut(L2cChannel* channel, u16 event, void* data) {
    void (*onDisconnect)(u16, u8) = channel->service->callbacks.onDisconnect;
    void (*onConnected)(u16, u16) = channel->service->callbacks.onConnected;
    u16 id = channel->localId;

    L2C_LOG(EVENT, LogMsg_1(L2C_TRACE | BT_TRACE_EVENT, "L2CAP - st: ORIG_W4_SEC_COMP evt: %d", event));
    switch (event) {
    case L2C_EVENT_LINK_DISCONNECTED:
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API,
            "L2CAP - Calling Disconnect_Ind_Cb(), CID: 0x%04x  No Conf Needed", channel->localId));
        l2cu_release_ccb(channel);
        (*onDisconnect)(id, FALSE);
        break;
    case L2C_EVENT_SECURITY_OK:
        channel->state = L2C_CHANNEL_WAIT_PEER_CONNECT;
        btu_start_timer(&channel->timer, BTU_TIMER_CHANNEL, L2C_CONNECT_TIME);
        l2cu_send_peer_connect_req(channel);
        channel->flags = FALSE;
        break;
    case L2C_EVENT_SECURITY_FAILED:
        L2C_LOG(API, LogMsg_2(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling ConnectCfm_Cb(), CID: 0x%04x  Status: %d",
            channel->localId, HCI_ERROR_AUTHENTICATION));
        l2cu_release_ccb(channel);
        (*onConnected)(id, HCI_ERROR_AUTHENTICATION);
        break;
    case L2C_EVENT_WRITE:
    case L2C_EVENT_PEER_DATA:
        GKI_freebuf(data);
        break;
    case L2C_EVENT_DISCONNECT:
        btm_sec_abort_access_req(channel->link->address);
        l2cu_release_ccb(channel);
        break;
    }
}

static void OnSecurityIn(L2cChannel* channel, u16 event, void* data) {
    L2C_LOG(EVENT, LogMsg_1(L2C_TRACE | BT_TRACE_EVENT, "L2CAP - st: TERM_W4_SEC_COMP evt: %d", event));
    switch (event) {
    case L2C_EVENT_LINK_DISCONNECTED:
        btm_sec_abort_access_req(channel->link->address);
        l2cu_release_ccb(channel);
        break;
    case L2C_EVENT_SECURITY_OK:
        channel->state = L2C_CHANNEL_WAIT_USER_CONNECT;
        btu_start_timer(&channel->timer, BTU_TIMER_CHANNEL, L2C_CONNECT_TIME);
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling Connect_Ind_Cb(), CID: 0x%04x",
            channel->localId));
        (*channel->service->callbacks.onConnect)(channel->link->address, channel->localId, channel->service->service,
                                                 channel->remoteRequest);
        break;
    case L2C_EVENT_SECURITY_FAILED:
        l2cu_send_peer_connect_rsp(channel, L2C_CONNECT_SECURITY, 0);
        l2cu_release_ccb(channel);
        break;
    case L2C_EVENT_WRITE:
    case L2C_EVENT_PEER_DATA:
        GKI_freebuf(data);
        break;
    case L2C_EVENT_DISCONNECT:
        l2cu_release_ccb(channel);
        break;
    case L2C_EVENT_PEER_DISCONNECT:
        l2cu_send_peer_disc_rsp(channel->link, channel->remoteRequest, channel->localId, channel->remoteId);
        btm_sec_abort_access_req(channel->link->address);
        l2cu_release_ccb(channel);
        break;
    }
}

static void OnWaitPeerConnect(L2cChannel* channel, u16 event, void* data) {
    L2cConnectInfo* info = data;
    void (*onDisconnect)(u16, u8) = channel->service->callbacks.onDisconnect;
    void (*onConnected)(u16, u16) = channel->service->callbacks.onConnected;
    u16 id = channel->localId;

    L2C_LOG(EVENT, LogMsg_1(L2C_TRACE | BT_TRACE_EVENT, "L2CAP - st: W4_L2CAP_CON_RSP evt: %d", event));
    switch (event) {
    case L2C_EVENT_LINK_DISCONNECTED:
        channel->state = L2C_CHANNEL_CLOSED;
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API,
            "L2CAP - Calling Disconnect_Ind_Cb(), CID: 0x%04x  No Conf Needed", channel->localId));
        l2cu_release_ccb(channel);
        (*onDisconnect)(id, FALSE);
        break;
    case L2C_EVENT_PEER_CONNECTED:
        channel->remoteId = info->remoteId;
        channel->state = L2C_CHANNEL_CONFIG;
        btu_start_timer(&channel->timer, BTU_TIMER_CHANNEL, L2C_CONFIG_TIME);
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling Connect_Cfm_Cb(), CID: 0x%04x, Success",
            channel->localId));
        (*channel->service->callbacks.onConnected)(channel->localId, L2C_CONNECT_OK);
        break;
    case L2C_EVENT_PEER_PENDING:
        btu_start_timer(&channel->timer, BTU_TIMER_CHANNEL, L2C_PENDING_TIME);
        if (channel->service->callbacks.onPending) {
            L2C_LOG(API, LogMsg_0(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling Connect_Pnd_Cb()"));
            (*channel->service->callbacks.onPending)(0);
        }
        break;
    case L2C_EVENT_PEER_REJECTED:
        L2C_LOG(API, LogMsg_2(L2C_TRACE | BT_TRACE_API,
            "L2CAP - Calling Connect_Cfm_Cb(), CID: 0x%04x, Failure Code: %d", channel->localId, info->result));
        l2cu_release_ccb(channel);
        (*onConnected)(id, info->result);
        break;
    case L2C_EVENT_TIMEOUT:
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling Connect_Cfm_Cb(), CID: 0x%04x, Timeout",
            channel->localId));
        l2cu_release_ccb(channel);
        (*onConnected)(id, L2C_CONNECT_TIMEOUT);
        break;
    case L2C_EVENT_DISCONNECT:
        l2cu_release_ccb(channel);
        break;
    case L2C_EVENT_WRITE:
    case L2C_EVENT_PEER_DATA:
        GKI_freebuf(data);
        break;
    }
}

static void OnWaitUserConnect(L2cChannel* channel, u16 event, void* data) {
    L2cConnectInfo* info;
    void (*onDisconnect)(u16, u8) = channel->service->callbacks.onDisconnect;
    u16 id = channel->localId;

    L2C_LOG(EVENT, LogMsg_1(L2C_TRACE | BT_TRACE_EVENT, "L2CAP - st: W4_L2CA_CON_RSP evt: %d", event));
    switch (event) {
    case L2C_EVENT_LINK_DISCONNECTED:
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API,
            "L2CAP - Calling Disconnect_Ind_Cb(), CID: 0x%04x  No Conf Needed", channel->localId));
        l2cu_release_ccb(channel);
        (*onDisconnect)(id, FALSE);
        break;
    case L2C_EVENT_ACCEPT:
        info = data;
        if (info == NULL || info->result == L2C_CONNECT_OK) {
            l2cu_send_peer_connect_rsp(channel, L2C_CONNECT_OK, 0);
            channel->state = L2C_CHANNEL_CONFIG;
            btu_start_timer(&channel->timer, BTU_TIMER_CHANNEL, L2C_CONFIG_TIME);
        } else {
            l2cu_send_peer_connect_rsp(channel, info->result, info->resultStatus);
            btu_start_timer(&channel->timer, BTU_TIMER_CHANNEL, L2C_PENDING_TIME);
        }
        break;
    case L2C_EVENT_REJECT:
        info = data;
        l2cu_send_peer_connect_rsp(channel, info->result, info->resultStatus);
        l2cu_release_ccb(channel);
        break;
    case L2C_EVENT_TIMEOUT:
        l2cu_send_peer_connect_rsp(channel, L2C_CONNECT_NO_SERVICE, 0);
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API,
            "L2CAP - Calling Disconnect_Ind_Cb(), CID: 0x%04x  No Conf Needed", channel->localId));
        l2cu_release_ccb(channel);
        (*onDisconnect)(id, FALSE);
        break;
    case L2C_EVENT_WRITE:
    case L2C_EVENT_PEER_DATA:
        GKI_freebuf(data);
        break;
    case L2C_EVENT_DISCONNECT:
        l2cu_send_peer_disc_req(channel);
        channel->state = L2C_CHANNEL_WAIT_PEER_DISCONNECT;
        btu_start_timer(&channel->timer, BTU_TIMER_CHANNEL, L2C_DISCONNECT_TIME);
        break;
    }
}

static void OnConfig(L2cChannel* channel, u16 event, void* data) {
    L2cConfig* config = data;
    void (*onDisconnect)(u16, u8) = channel->service->callbacks.onDisconnect;
    u16 id = channel->localId;

    L2C_LOG(EVENT, LogMsg_1(L2C_TRACE | BT_TRACE_EVENT, "L2CAP - st: CONFIG evt: %d", event));
    switch (event) {
    case L2C_EVENT_LINK_DISCONNECTED:
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API,
            "L2CAP - Calling Disconnect_Ind_Cb(), CID: 0x%04x  No Conf Needed", channel->localId));
        l2cu_release_ccb(channel);
        (*onDisconnect)(id, FALSE);
        break;
    case L2C_EVENT_PEER_CONFIG:
        if (l2cu_process_peer_cfg_req(channel, config)) {
            L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling Config_Req_Cb(), CID: 0x%04x",
                channel->localId));
            (*channel->service->callbacks.onConfig)(channel->localId, config);
        } else {
            l2cu_send_peer_config_rsp(channel, config);
        }
        break;
    case L2C_EVENT_PEER_CONFIGURED:
        l2cu_process_peer_cfg_rsp(channel, config);
        channel->configDone |= L2C_OUT_CONFIGURED;
        if (channel->configDone & L2C_IN_CONFIGURED) {
            channel->state = L2C_CHANNEL_OPEN;
            btu_stop_timer(&channel->timer);
            forward_peer_data(channel, NULL);
        }
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling Config_Rsp_Cb(), CID: 0x%04x",
            channel->localId));
        (*channel->service->callbacks.onConfigured)(channel->localId, config);
        break;
    case L2C_EVENT_PEER_CONFIG_REJECTED:
        btu_stop_timer(&channel->timer);
        L2C_LOG(API, LogMsg_2(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling Config_Rsp_Cb(), CID: 0x%04x, Failure: %d",
            channel->localId, config->result));
        (*channel->service->callbacks.onConfigured)(channel->localId, config);
        break;
    case L2C_EVENT_PEER_DISCONNECT:
        btu_start_timer(&channel->timer, BTU_TIMER_CHANNEL, L2C_DISCONNECT_TIME);
        channel->state = L2C_CHANNEL_WAIT_USER_DISCONNECT;
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling Disconnect_Ind_Cb(), CID: 0x%04x  Conf Needed",
            channel->localId));
        (*channel->service->callbacks.onDisconnect)(channel->localId, TRUE);
        break;
    case L2C_EVENT_CONFIG:
        l2cu_process_our_cfg_req(channel, config);
        l2cu_send_peer_config_req(channel, config);
        btu_start_timer(&channel->timer, BTU_TIMER_CHANNEL, L2C_CONFIG_TIME);
        break;
    case L2C_EVENT_CONFIG_ACCEPT:
        l2cu_process_our_cfg_rsp(channel, config);
        channel->configDone |= L2C_IN_CONFIGURED;
        if (channel->configDone & L2C_OUT_CONFIGURED) {
            channel->state = L2C_CHANNEL_OPEN;
            btu_stop_timer(&channel->timer);
            forward_peer_data(channel, NULL);
        }
        l2cu_send_peer_config_rsp(channel, config);
        break;
    case L2C_EVENT_CONFIG_REJECT:
        l2cu_send_peer_config_rsp(channel, config);
        btu_start_timer(&channel->timer, BTU_TIMER_CHANNEL, L2C_CONFIG_TIME);
        break;
    case L2C_EVENT_DISCONNECT:
        l2cu_send_peer_disc_req(channel);
        channel->state = L2C_CHANNEL_WAIT_PEER_DISCONNECT;
        btu_start_timer(&channel->timer, BTU_TIMER_CHANNEL, L2C_DISCONNECT_TIME);
        break;
    case L2C_EVENT_PEER_DATA:
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling DataInd_Cb(), CID: 0x%04x", channel->localId));
        (*channel->service->callbacks.onData)(channel->localId, data);
        break;
    case L2C_EVENT_WRITE:
        if (channel->configDone & L2C_OUT_CONFIGURED) {
            GKI_enqueue(&channel->held, data);
        } else {
            GKI_freebuf(data);
        }
        break;
    case L2C_EVENT_TIMEOUT:
        l2cu_send_peer_disc_req(channel);
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API,
            "L2CAP - Calling Disconnect_Ind_Cb(), CID: 0x%04x  No Conf Needed", channel->localId));
        l2cu_release_ccb(channel);
        (*onDisconnect)(id, FALSE);
        break;
    }
}

static void OnOpen(L2cChannel* channel, u16 event, void* data) {
    void (*onDisconnect)(u16, u8) = channel->service->callbacks.onDisconnect;
    u16 id = channel->localId;
    L2cConfig* config;
    L2cChannelState oldState;
    u8 oldDone;

    L2C_LOG(EVENT, LogMsg_1(L2C_TRACE | BT_TRACE_EVENT, "L2CAP - st: OPEN evt: %d", event));
    switch (event) {
    case L2C_EVENT_LINK_DISCONNECTED:
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API,
            "L2CAP - Calling Disconnect_Ind_Cb(), CID: 0x%04x  No Conf Needed", channel->localId));
        l2cu_release_ccb(channel);
        (*onDisconnect)(id, FALSE);
        break;
    case L2C_EVENT_LINK_QOS:
        if (channel->service->callbacks.onQosViolation) {
            (*channel->service->callbacks.onQosViolation)(channel->link->address);
        }
        break;
    case L2C_EVENT_PEER_CONFIG:
        config = data;
        oldState = channel->state;
        oldDone = channel->configDone;
        channel->state = L2C_CHANNEL_CONFIG;
        channel->configDone = 0;
        btu_start_timer(&channel->timer, BTU_TIMER_CHANNEL, L2C_CONFIG_TIME);
        if (l2cu_process_peer_cfg_req(channel, config)) {
            (*channel->service->callbacks.onConfig)(channel->localId, config);
        } else {
            btu_stop_timer(&channel->timer);
            channel->state = oldState;
            channel->configDone = oldDone;
            l2cu_send_peer_config_rsp(channel, config);
        }
        break;
    case L2C_EVENT_PEER_DISCONNECT:
        channel->state = L2C_CHANNEL_WAIT_USER_DISCONNECT;
        btu_start_timer(&channel->timer, BTU_TIMER_CHANNEL, L2C_DISCONNECT_TIME);
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling Disconnect_Ind_Cb(), CID: 0x%04x  Conf Needed",
            channel->localId));
        (*channel->service->callbacks.onDisconnect)(channel->localId, TRUE);
        break;
    case L2C_EVENT_PEER_DATA:
        (*channel->service->callbacks.onData)(channel->localId, data);
        break;
    case L2C_EVENT_DISCONNECT:
        l2cu_send_peer_disc_req(channel);
        channel->state = L2C_CHANNEL_WAIT_PEER_DISCONNECT;
        btu_start_timer(&channel->timer, BTU_TIMER_CHANNEL, L2C_DISCONNECT_TIME);
        break;
    case L2C_EVENT_WRITE:
        ((BT_HDR*)data)->event = channel->localId;
        forward_peer_data(channel, data);
        break;
    case L2C_EVENT_CONFIG:
        l2cu_process_our_cfg_req(channel, data);
        l2cu_send_peer_config_req(channel, data);
        channel->state = L2C_CHANNEL_CONFIG;
        channel->configDone = 0;
        btu_start_timer(&channel->timer, BTU_TIMER_CHANNEL, L2C_CONFIG_TIME);
        break;
    }
}

static void OnWaitPeerDisconnect(L2cChannel* channel, u16 event, void* data) {
    void (*onDisconnected)(u16, u16) = channel->service->callbacks.onDisconnected;
    void (*onDisconnect)(u16, u8) = channel->service->callbacks.onDisconnect;
    u16 id = channel->localId;

    L2C_LOG(EVENT, LogMsg_1(L2C_TRACE | BT_TRACE_EVENT, "L2CAP - st: W4_L2CAP_DISC_RSP evt: %d", event));
    switch (event) {
    case L2C_EVENT_LINK_DISCONNECTED:
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API,
            "L2CAP - Calling Disconnect_Ind_Cb(), CID: 0x%04x  No Conf Needed", channel->localId));
        l2cu_release_ccb(channel);
        (*onDisconnect)(id, FALSE);
        break;
    case L2C_EVENT_PEER_DISCONNECTED:
        l2cu_release_ccb(channel);
        if (onDisconnected) {
            L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling DisconnectCfm_Cb(), CID: 0x%04x", id));
            (*onDisconnected)(id, L2C_DISCONNECT_OK);
        }
        break;
    case L2C_EVENT_PEER_DISCONNECT:
        l2cu_send_peer_disc_rsp(channel->link, channel->remoteRequest, channel->localId, channel->remoteId);
        l2cu_release_ccb(channel);
        if (onDisconnected) {
            L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling DisconnectCfm_Cb(), CID: 0x%04x", id));
            (*onDisconnected)(id, L2C_DISCONNECT_OK);
        }
        break;
    case L2C_EVENT_TIMEOUT:
        l2cu_release_ccb(channel);
        if (onDisconnected) {
            L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CAP - Calling DisconnectCfm_Cb(), CID: 0x%04x", id));
            (*onDisconnected)(id, L2C_DISCONNECT_TIMEOUT);
        }
        break;
    case L2C_EVENT_PEER_DATA:
    case L2C_EVENT_WRITE:
        GKI_freebuf(data);
        break;
    }
}

static void OnWaitUserDisconnect(L2cChannel* channel, u16 event, void* data) {
    void (*onDisconnect)(u16, u8) = channel->service->callbacks.onDisconnect;
    u16 id = channel->localId;

    L2C_LOG(EVENT, LogMsg_1(L2C_TRACE | BT_TRACE_EVENT, "L2CAP - st: W4_L2CA_DISC_RSP evt: %d", event));
    switch (event) {
    case L2C_EVENT_LINK_DISCONNECTED:
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API,
            "L2CAP - Calling Disconnect_Ind_Cb(), CID: 0x%04x  No Conf Needed", channel->localId));
        l2cu_release_ccb(channel);
        (*onDisconnect)(id, FALSE);
        break;
    case L2C_EVENT_TIMEOUT:
        l2cu_send_peer_disc_rsp(channel->link, channel->remoteRequest, channel->localId, channel->remoteId);
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API,
            "L2CAP - Calling Disconnect_Ind_Cb(), CID: 0x%04x  No Conf Needed", channel->localId));
        l2cu_release_ccb(channel);
        (*onDisconnect)(id, FALSE);
        break;
    case L2C_EVENT_DISCONNECT_ACCEPT:
        l2cu_send_peer_disc_rsp(channel->link, channel->remoteRequest, channel->localId, channel->remoteId);
        l2cu_release_ccb(channel);
        break;
    case L2C_EVENT_PEER_DATA:
    case L2C_EVENT_WRITE:
        GKI_freebuf(data);
        break;
    }
}

// Puts the headers and sends. What waited goes first
void forward_peer_data(L2cChannel* channel, BT_HDR* message) {
    u8* data;

    if (message && channel->held.count) {
        GKI_enqueue(&channel->held, message);
        message = GKI_dequeue(&channel->held);
    } else if (message == NULL) {
        message = GKI_dequeue(&channel->held);
    }

    while (message) {
        if (message->offset < L2C_OFFSET) {
            L2C_LOG(ERROR, LogMsg_1(L2C_TRACE | BT_TRACE_ERROR, "L2CAP - cannot send buffer, offset: %d",
                message->offset));
            GKI_freebuf(message);
            message = GKI_dequeue(&channel->held);
        } else {
            message->offset -= 8;
            message->len += 4;
            data = BT_DATA(message);
            BT_PUT16(data, (L2C_PACKET_START << 12) | channel->link->handle);
            if (message->len > gBtu.aclDataSize) {
                BT_PUT16(data, gBtu.aclDataSize);
            } else {
                BT_PUT16(data, message->len);
            }
            BT_PUT16(data, message->len - 4);
            BT_PUT16(data, channel->remoteId);
            message->len += 4;
            l2c_link_check_send_pkts(channel->link, NULL, message);
            message = GKI_dequeue(&channel->held);
        }
    }
}
