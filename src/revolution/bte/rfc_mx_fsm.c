#include "revolution/bte_serial.h"

#include <string.h>

// The states of the multiplexer

static void RunIdle(RfcLink* link, u16 event, void* data);
static void RunWaitConnect(RfcLink* link, u16 event, void* data);
static void RunConfig(RfcLink* link, u16 event, void* data);
static void RunWaitAccept(RfcLink* link, u16 event, void* data);
static void RunWaitStart(RfcLink* link, u16 event, void* data);
static void RunConnected(RfcLink* link, u16 event, void* data);
static void RunWaitDisconnect(RfcLink* link, u16 event, void* data);
static void SendConfig(RfcLink* link);
static void HandleConfigured(RfcLink* link, L2cConfig* config);
static void HandleConfig(RfcLink* link, L2cConfig* config);

void rfc_mx_sm_execute(RfcLink* link, u16 event, void* data) {
    switch (link->state) {
        case RFC_LINK_IDLE:
            RunIdle(link, event, data);
            break;
        case RFC_LINK_WAIT_CONNECT:
            RunWaitConnect(link, event, data);
            break;
        case RFC_LINK_CONFIG:
            RunConfig(link, event, data);
            break;
        case RFC_LINK_WAIT_ACCEPT:
            RunWaitAccept(link, event, data);
            break;
        case RFC_LINK_WAIT_START:
            RunWaitStart(link, event, data);
            break;
        case RFC_LINK_CONNECTED:
            RunConnected(link, event, data);
            break;
        case RFC_LINK_WAIT_DISCONNECT:
            RunWaitDisconnect(link, event, data);
            break;
    }
}

static void RunIdle(RfcLink* link, u16 event, void* data) {
    RFC_LOG(EVENT, LogMsg_1(RFC_TRACE | BT_TRACE_EVENT, "rfc_mx_sm_state_idle - evt:%d", event));

    switch (event) {
        case RFC_LINK_EVENT_START:
            link->peerMtu = L2C_DEFAULT_MTU - RFC_HEADER_SIZE - 1;
            if ((link->channel = L2CA_ConnectReq(RFC_SERVICE, link->address)) == 0) {
                PORT_StartCnf(link, RFC_ERROR);
                return;
            }
            rfc_save_lcid_mcb(link, link->channel);
            link->state = RFC_LINK_WAIT_CONNECT;
            return;
        case RFC_LINK_EVENT_ANSWER:
        case RFC_LINK_EVENT_CONNECTED:
        case RFC_LINK_EVENT_CONFIG:
        case RFC_LINK_EVENT_CONFIGURED:
            RFC_LOG(ERROR, LogMsg_2(RFC_TRACE | BT_TRACE_ERROR, "Mx error state %d event %d", link->state, event));
            return;
        case RFC_LINK_EVENT_CONNECT:
            if (link->isStarter) {
                L2CA_ConnectRsp(link->address, *(u8*)data, link->channel, L2C_CONNECT_PENDING, 0);
                return;
            }
            rfc_timer_start(link, RFC_CONNECT_TIME);
            L2CA_ConnectRsp(link->address, *(u8*)data, link->channel, L2C_CONNECT_OK, 0);
            SendConfig(link);
            link->state = RFC_LINK_CONFIG;
            return;
        case RFC_EVENT_START:
            break;
        case RFC_EVENT_ACCEPT:
        case RFC_EVENT_REJECT:
            return;
        case RFC_EVENT_DISCONNECT:
            rfc_send_dm(link, RFC_MUX_PORT, TRUE);
            return;
        case RFC_EVENT_DATA:
            rfc_send_dm(link, RFC_MUX_PORT, FALSE);
            return;
    }
    RFC_LOG(EVENT, LogMsg_2(RFC_TRACE | BT_TRACE_EVENT, "RFCOMM MX ignored - evt:%d in state:%d", event, link->state));
}

static void RunWaitConnect(RfcLink* link, u16 event, void* data) {
    RFC_LOG(EVENT, LogMsg_1(RFC_TRACE | BT_TRACE_EVENT, "rfc_mx_sm_state_wait_conn_cnf - evt:%d", event));

    switch (event) {
        case RFC_LINK_EVENT_START:
            RFC_LOG(ERROR, LogMsg_2(RFC_TRACE | BT_TRACE_ERROR, "Mx error state %d event %d", link->state, event));
            return;
        case RFC_LINK_EVENT_CONNECTED:
            if (*(u16*)data != L2C_CONNECT_OK) {
                link->state = RFC_LINK_IDLE;
                PORT_StartCnf(link, *(u16*)data);
                return;
            }
            link->state = RFC_LINK_CONFIG;
            SendConfig(link);
            return;
        case RFC_LINK_EVENT_LOST:
            link->state = RFC_LINK_IDLE;
            PORT_CloseInd(link);
            return;
        case RFC_EVENT_TIMEOUT:
            link->state = RFC_LINK_IDLE;
            L2CA_DisconnectReq(link->channel);
            PORT_CloseInd(link);
            return;
    }
    RFC_LOG(EVENT, LogMsg_2(RFC_TRACE | BT_TRACE_EVENT, "RFCOMM MX ignored - evt:%d in state:%d", event, link->state));
}

static void RunConfig(RfcLink* link, u16 event, void* data) {
    RFC_LOG(EVENT, LogMsg_1(RFC_TRACE | BT_TRACE_EVENT, "rfc_mx_sm_state_configure - evt:%d", event));

    switch (event) {
        case RFC_LINK_EVENT_START:
        case RFC_LINK_EVENT_CONNECTED:
            RFC_LOG(ERROR, LogMsg_2(RFC_TRACE | BT_TRACE_ERROR, "Mx error state %d event %d", link->state, event));
            return;
        case RFC_LINK_EVENT_CONFIG:
            HandleConfig(link, (L2cConfig*)data);
            return;
        case RFC_LINK_EVENT_CONFIGURED:
            HandleConfigured(link, (L2cConfig*)data);
            return;
        case RFC_LINK_EVENT_LOST:
            link->state = RFC_LINK_IDLE;
            PORT_CloseInd(link);
            return;
    }
    RFC_LOG(EVENT, LogMsg_2(RFC_TRACE | BT_TRACE_EVENT, "RFCOMM MX ignored - evt:%d in state:%d", event, link->state));
}

static void RunWaitAccept(RfcLink* link, u16 event, void* data) {
    RFC_LOG(EVENT, LogMsg_1(RFC_TRACE | BT_TRACE_EVENT, "rfc_mx_sm_sabme_wait_ua - evt:%d", event));

    switch (event) {
        case RFC_LINK_EVENT_START:
        case RFC_LINK_EVENT_CONNECTED:
            RFC_LOG(ERROR, LogMsg_2(RFC_TRACE | BT_TRACE_ERROR, "Mx error state %d event %d", link->state, event));
            return;
        case RFC_LINK_EVENT_CONFIG:
            HandleConfig(link, (L2cConfig*)data);
            return;
        case RFC_LINK_EVENT_CONFIGURED:
            HandleConfigured(link, (L2cConfig*)data);
            return;
        case RFC_LINK_EVENT_LOST:
            link->state = RFC_LINK_IDLE;
            PORT_CloseInd(link);
            return;
        case RFC_EVENT_ACCEPT:
            rfc_timer_stop(link);
            link->state = RFC_LINK_CONNECTED;
            link->isPeerReady = TRUE;
            PORT_StartCnf(link, RFC_OK);
            return;
        case RFC_EVENT_REJECT:
            rfc_timer_stop(link);
        case RFC_EVENT_TIMEOUT:
            link->state = RFC_LINK_IDLE;
            L2CA_DisconnectReq(link->channel);
            PORT_StartCnf(link, RFC_ERROR);
            return;
    }
    RFC_LOG(EVENT, LogMsg_2(RFC_TRACE | BT_TRACE_EVENT, "RFCOMM MX ignored - evt:%d in state:%d", event, link->state));
}

static void RunWaitStart(RfcLink* link, u16 event, void* data) {
    RFC_LOG(EVENT, LogMsg_1(RFC_TRACE | BT_TRACE_EVENT, "rfc_mx_sm_state_wait_sabme - evt:%d", event));

    switch (event) {
        case RFC_LINK_EVENT_LOST:
            link->state = RFC_LINK_IDLE;
            PORT_CloseInd(link);
            return;
        case RFC_EVENT_START:
            PORT_StartInd(link);
            return;
        case RFC_LINK_EVENT_ANSWER:
            if (*(u16*)data != RFC_OK) {
                rfc_send_dm(link, RFC_MUX_PORT, TRUE);
            } else {
                rfc_send_ua(link, RFC_MUX_PORT);
                link->state = RFC_LINK_CONNECTED;
                link->isPeerReady = TRUE;
            }
            return;
    }
    RFC_LOG(EVENT, LogMsg_2(RFC_TRACE | BT_TRACE_EVENT, "RFCOMM MX ignored - evt:%d in state:%d", event, link->state));
}

static void RunConnected(RfcLink* link, u16 event, void* data) {
    RFC_LOG(EVENT, LogMsg_1(RFC_TRACE | BT_TRACE_EVENT, "rfc_mx_sm_state_connected - evt:%d", event));

    switch (event) {
        case RFC_EVENT_TIMEOUT:
        case RFC_LINK_EVENT_CLOSE:
            rfc_timer_start(link, RFC_DISCONNECT_TIME);
            link->state = RFC_LINK_WAIT_DISCONNECT;
            rfc_send_disc(link, RFC_MUX_PORT);
            return;
        case RFC_LINK_EVENT_LOST:
            link->state = RFC_LINK_IDLE;
            PORT_CloseInd(link);
            return;
        case RFC_EVENT_DISCONNECT:
            rfc_send_ua(link, RFC_MUX_PORT);
            if (link->isStarter) {
                L2CA_DisconnectReq(link->channel);
            }
            PORT_CloseInd(link);
            return;
    }
    RFC_LOG(EVENT, LogMsg_2(RFC_TRACE | BT_TRACE_EVENT, "RFCOMM MX ignored - evt:%d in state:%d", event, link->state));
}

static void RunWaitDisconnect(RfcLink* link, u16 event, void* data) {
    RFC_LOG(EVENT, LogMsg_1(RFC_TRACE | BT_TRACE_EVENT, "rfc_mx_sm_state_disc_wait_ua - evt:%d", event));

    switch (event) {
        case RFC_EVENT_ACCEPT:
        case RFC_EVENT_REJECT:
        case RFC_EVENT_TIMEOUT:
            L2CA_DisconnectReq(link->channel);
            if (link->mustRestart) {
                if ((link->channel = L2CA_ConnectReq(RFC_SERVICE, link->address)) == 0) {
                    PORT_StartCnf(link, RFC_ERROR);
                    return;
                }
                rfc_save_lcid_mcb(link, link->channel);
                link->mustRestart = FALSE;
                link->isLocalConfigured = FALSE;
                link->isPeerConfigured = FALSE;
                link->state = RFC_LINK_WAIT_CONNECT;
                return;
            }
            rfc_release_multiplexer_channel(link);
            return;
        case RFC_EVENT_DISCONNECT:
            rfc_send_ua(link, RFC_MUX_PORT);
            return;
        case RFC_EVENT_DATA:
            GKI_freebuf(data);
            rfc_send_dm(link, RFC_MUX_PORT, FALSE);
            return;
        case RFC_LINK_EVENT_START:
            link->mustRestart = TRUE;
            return;
        case RFC_LINK_EVENT_LOST:
            link->state = RFC_LINK_IDLE;
            PORT_CloseInd(link);
            return;
        case RFC_LINK_EVENT_CLOSE:
            return;
        case RFC_LINK_EVENT_QOS:
            break;
    }
    RFC_LOG(EVENT, LogMsg_2(RFC_TRACE | BT_TRACE_EVENT, "RFCOMM MX ignored - evt:%d in state:%d", event, link->state));
}

static void SendConfig(RfcLink* link) {
    L2cConfig config;

    RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "rfc_mx_send_config_req"));
    memset(&config, 0, sizeof(config));
    config.hasMtu = TRUE;
    config.mtu = RFC_MTU;
    config.hasFlushTimeout = FALSE;
    config.hasFlow = FALSE;
    L2CA_ConfigReq(link->channel, &config);
}

static void HandleConfigured(RfcLink* link, L2cConfig* config) {
    RFC_LOG(EVENT, LogMsg_2(RFC_TRACE | BT_TRACE_EVENT, "rfc_mx_conf_cnf p_cfg:%08x res:%d ",
        (u32)config, config != NULL ? config->result : 0));

    if (config->result != L2C_CONFIG_OK) {
        if (link->isStarter) {
            PORT_StartCnf(link, config->result);
            L2CA_DisconnectReq(link->channel);
        }
        rfc_release_multiplexer_channel(link);
        return;
    }
    link->isLocalConfigured = TRUE;
    if (link->state == RFC_LINK_CONFIG && link->isPeerConfigured) {
        if (link->isStarter) {
            link->state = RFC_LINK_WAIT_ACCEPT;
            rfc_send_sabme(link, RFC_MUX_PORT);
        } else {
            link->state = RFC_LINK_WAIT_START;
        }
    }
}

static void HandleConfig(RfcLink* link, L2cConfig* config) {
    RFC_LOG(EVENT, LogMsg_1(RFC_TRACE | BT_TRACE_EVENT, "rfc_mx_conf_ind p_cfg:%0x", (u32)config));

    if (config->hasMtu) {
        link->peerMtu = config->mtu - RFC_HEADER_SIZE - 1;
    } else {
        link->peerMtu = L2C_DEFAULT_MTU - RFC_HEADER_SIZE - 1;
    }
    config->hasMtu = FALSE;
    config->hasFlushTimeout = FALSE;
    config->hasFlow = FALSE;
    config->result = L2C_CONFIG_OK;
    L2CA_ConfigRsp(link->channel, config);

    link->isPeerConfigured = TRUE;
    if (link->state == RFC_LINK_CONFIG && link->isLocalConfigured) {
        if (link->isStarter) {
            link->state = RFC_LINK_WAIT_ACCEPT;
            rfc_send_sabme(link, RFC_MUX_PORT);
        } else {
            link->state = RFC_LINK_WAIT_START;
        }
    }
}
