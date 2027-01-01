#include "revolution/bte_serial.h"

#include <string.h>

// The states of a port and the messages of the multiplexer about it

static void RunClosed(RfcPort* port, u16 event, void* data);
static void RunWaitAccept(RfcPort* port, u16 event, void* data);
static void RunSecurityIn(RfcPort* port, u16 event, void* data);
static void RunSecurityOut(RfcPort* port, u16 event, void* data);
static void RunOpened(RfcPort* port, u16 event, void* data);
static void RunWaitDisconnect(RfcPort* port, u16 event, void* data);
static void HandleData(RfcPort* port, BT_HDR* message);
static void CopySettings(PortSettings* settings, RfcFrame* frame);

void rfc_port_sm_execute(RfcPort* port, u16 event, void* data) {
    if (port == NULL) {
        RFC_LOG(WARNING, LogMsg_1(RFC_TRACE | BT_TRACE_WARNING, "NULL port event %d", event));
        return;
    }
    switch (port->session.state) {
        case RFC_PORT_CLOSED:
            RunClosed(port, event, data);
            break;
        case RFC_PORT_WAIT_ACCEPT:
            RunWaitAccept(port, event, data);
            break;
        case RFC_PORT_SECURITY_OUT:
            RunSecurityOut(port, event, data);
            break;
        case RFC_PORT_SECURITY_IN:
            RunSecurityIn(port, event, data);
            break;
        case RFC_PORT_OPENED:
            RunOpened(port, event, data);
            break;
        case RFC_PORT_WAIT_DISCONNECT:
            RunWaitDisconnect(port, event, data);
            break;
    }
}

static void RunClosed(RfcPort* port, u16 event, void* data) {
    switch (event) {
        case RFC_PORT_EVENT_OPEN:
            port->session.state = RFC_PORT_SECURITY_OUT;
            btm_sec_mx_access_request(port->session.link->address, RFC_SERVICE, TRUE, BTM_PROTOCOL_SERIAL, port->id / 2,
                                      rfc_sec_check_complete, port);
            return;
        case RFC_PORT_EVENT_CLOSE:
            break;
        case RFC_PORT_EVENT_CLEAR:
            return;
        case RFC_PORT_EVENT_SEND:
            GKI_freebuf(data);
            break;
        case RFC_EVENT_START:
            port->session.state = RFC_PORT_SECURITY_IN;
            btm_sec_mx_access_request(port->session.link->address, RFC_SERVICE, FALSE, BTM_PROTOCOL_SERIAL,
                                      port->id / 2,
                                      rfc_sec_check_complete, port);
            return;
        case RFC_EVENT_ACCEPT:
            return;
        case RFC_EVENT_REJECT:
            rfc_port_closed(port);
            return;
        case RFC_EVENT_DATA:
            GKI_freebuf(data);
            rfc_send_dm(port->session.link, port->id, FALSE);
            return;
        case RFC_EVENT_DISCONNECT:
            rfc_send_dm(port->session.link, port->id, FALSE);
            return;
        case RFC_EVENT_TIMEOUT:
            Port_TimeOutCloseMux(port->session.link);
            RFC_LOG(ERROR, LogMsg_2(RFC_TRACE | BT_TRACE_ERROR, "Port error state %d event %d",
                port->session.state, event));
            return;
    }
    RFC_LOG(WARNING, LogMsg_1(RFC_TRACE | BT_TRACE_WARNING, "Port state closed Event ignored %d", event));
}

static void RunWaitAccept(RfcPort* port, u16 event, void* data) {
    switch (event) {
        case RFC_PORT_EVENT_OPEN:
        case RFC_PORT_EVENT_ANSWER:
            RFC_LOG(ERROR, LogMsg_2(RFC_TRACE | BT_TRACE_ERROR, "Port error state %d event %d",
                port->session.state, event));
            return;
        case RFC_PORT_EVENT_CLOSE:
            rfc_port_timer_start(port, RFC_DISCONNECT_TIME);
            rfc_send_disc(port->session.link, port->id);
            port->session.waiting = 0;
            port->session.state = RFC_PORT_WAIT_DISCONNECT;
            return;
        case RFC_PORT_EVENT_CLEAR:
            rfc_port_closed(port);
            return;
        case RFC_PORT_EVENT_SEND:
            GKI_freebuf(data);
            break;
        case RFC_EVENT_ACCEPT:
            rfc_port_timer_stop(port);
            port->session.state = RFC_PORT_OPENED;
            PORT_DlcEstablishCnf(port->session.link, port->id, port->session.link->peerMtu, RFC_OK);
            return;
        case RFC_EVENT_REJECT:
            PORT_DlcEstablishCnf(port->session.link, port->id, port->session.link->peerMtu, RFC_ERROR);
            rfc_port_closed(port);
            return;
        case RFC_EVENT_DISCONNECT:
            rfc_send_ua(port->session.link, port->id);
            PORT_DlcEstablishCnf(port->session.link, port->id, port->session.link->peerMtu, RFC_ERROR);
            rfc_port_closed(port);
            return;
        case RFC_EVENT_START:
            rfc_send_ua(port->session.link, port->id);
            return;
        case RFC_EVENT_DATA:
            GKI_freebuf(data);
            return;
        case RFC_EVENT_TIMEOUT:
            port->session.state = RFC_PORT_CLOSED;
            PORT_DlcEstablishCnf(port->session.link, port->id, port->session.link->peerMtu, RFC_ERROR);
            return;
    }
    RFC_LOG(WARNING, LogMsg_1(RFC_TRACE | BT_TRACE_WARNING, "Port state sabme_wait_ua Event ignored %d", event));
}

static void RunSecurityIn(RfcPort* port, u16 event, void* data) {
    switch (event) {
        case RFC_PORT_EVENT_SECURITY:
            if (*(u8*)data != BTM_OK) {
                if (port->session.link != NULL) {
                    rfc_send_dm(port->session.link, port->id, TRUE);
                    port_rfc_closed(port, PORT_RESULT_SECURITY_FAILED);
                }
            } else {
                PORT_DlcEstablishInd(port->session.link, port->id, port->session.link->peerMtu);
            }
            return;
        case RFC_PORT_EVENT_OPEN:
        case RFC_PORT_EVENT_CLOSE:
            RFC_LOG(ERROR, LogMsg_2(RFC_TRACE | BT_TRACE_ERROR, "Port error state %d event %d",
                port->session.state, event));
            return;
        case RFC_PORT_EVENT_CLEAR:
            btm_sec_abort_access_req(port->session.link->address);
            rfc_port_closed(port);
            return;
        case RFC_PORT_EVENT_SEND:
            RFC_LOG(ERROR, LogMsg_0(RFC_TRACE | BT_TRACE_ERROR, "Port error state Term Wait Sec event Data"));
            GKI_freebuf(data);
            return;
        case RFC_EVENT_START:
            return;
        case RFC_EVENT_DISCONNECT:
            btm_sec_abort_access_req(port->session.link->address);
            port->session.state = RFC_PORT_CLOSED;
            rfc_send_ua(port->session.link, port->id);
            PORT_DlcReleaseInd(port->session.link, port->id);
            return;
        case RFC_EVENT_DATA:
            GKI_freebuf(data);
            return;
        case RFC_PORT_EVENT_ANSWER:
            if (*(u8*)data != RFC_OK) {
                if (port->session.link != NULL) {
                    rfc_send_dm(port->session.link, port->id, TRUE);
                }
            } else {
                rfc_send_ua(port->session.link, port->id);
                port->session.state = RFC_PORT_OPENED;
            }
            return;
    }
    RFC_LOG(WARNING, LogMsg_1(RFC_TRACE | BT_TRACE_WARNING, "Port state term_wait_sec_check Event ignored %d", event));
}

static void RunSecurityOut(RfcPort* port, u16 event, void* data) {
    switch (event) {
        case RFC_PORT_EVENT_SECURITY:
            if (*(u8*)data != BTM_OK) {
                PORT_DlcEstablishCnf(port->session.link, port->id, 0, RFC_ERROR_SECURITY);
                rfc_port_closed(port);
                return;
            }
            rfc_send_sabme(port->session.link, port->id);
            rfc_port_timer_start(port, RFC_START_TIME);
            port->session.state = RFC_PORT_WAIT_ACCEPT;
            return;
        case RFC_PORT_EVENT_OPEN:
        case RFC_EVENT_START:
            RFC_LOG(ERROR, LogMsg_2(RFC_TRACE | BT_TRACE_ERROR, "Port error state %d event %d",
                port->session.state, event));
            return;
        case RFC_PORT_EVENT_CLOSE:
            btm_sec_abort_access_req(port->session.link->address);
            rfc_port_closed(port);
            return;
        case RFC_PORT_EVENT_SEND:
            RFC_LOG(ERROR, LogMsg_0(RFC_TRACE | BT_TRACE_ERROR, "Port error state Orig Wait Sec event Data"));
            GKI_freebuf(data);
            return;
        case RFC_EVENT_DATA:
            GKI_freebuf(data);
            return;
    }
    RFC_LOG(WARNING, LogMsg_1(RFC_TRACE | BT_TRACE_WARNING, "Port state orig_wait_sec_check Event ignored %d", event));
}

static void RunOpened(RfcPort* port, u16 event, void* data) {
    switch (event) {
        case RFC_PORT_EVENT_OPEN:
            RFC_LOG(ERROR, LogMsg_2(RFC_TRACE | BT_TRACE_ERROR, "Port error state %d event %d",
                port->session.state, event));
            return;
        case RFC_PORT_EVENT_CLOSE:
            rfc_port_timer_start(port, RFC_DISCONNECT_TIME);
            rfc_send_disc(port->session.link, port->id);
            port->session.waiting = 0;
            port->session.state = RFC_PORT_WAIT_DISCONNECT;
            return;
        case RFC_PORT_EVENT_CLEAR:
            rfc_port_closed(port);
            return;
        case RFC_PORT_EVENT_SEND:
            // The credits go with the data
            if (port->session.link->flow == RFC_FLOW_CREDITS && ((BT_HDR*)data)->len < port->peerMtu &&
                !port->receive.isUserStopped && port->maxCredits > port->receiveCredits) {
                ((BT_HDR*)data)->layer_specific = (u8)(port->maxCredits - port->receiveCredits);
                port->receiveCredits = port->maxCredits;
            } else {
                ((BT_HDR*)data)->layer_specific = 0;
            }
            rfc_send_buf_uih(port->session.link, port->id, (BT_HDR*)data);
            rfc_dec_credit(port);
            return;
        case RFC_EVENT_ACCEPT:
            return;
        case RFC_EVENT_START:
            rfc_send_ua(port->session.link, port->id);
            return;
        case RFC_EVENT_REJECT:
            PORT_DlcReleaseInd(port->session.link, port->id);
            rfc_port_closed(port);
            return;
        case RFC_EVENT_DISCONNECT:
            port->session.state = RFC_PORT_CLOSED;
            rfc_send_ua(port->session.link, port->id);
            PORT_DlcReleaseInd(port->session.link, port->id);
            return;
        case RFC_EVENT_DATA:
            HandleData(port, (BT_HDR*)data);
            return;
        case RFC_EVENT_TIMEOUT:
            Port_TimeOutCloseMux(port->session.link);
            RFC_LOG(ERROR, LogMsg_2(RFC_TRACE | BT_TRACE_ERROR, "Port error state %d event %d",
                port->session.state, event));
            return;
    }
    RFC_LOG(WARNING, LogMsg_1(RFC_TRACE | BT_TRACE_WARNING, "Port state opened Event ignored %d", event));
}

static void RunWaitDisconnect(RfcPort* port, u16 event, void* data) {
    switch (event) {
        case RFC_PORT_EVENT_OPEN:
        case RFC_PORT_EVENT_ANSWER:
            RFC_LOG(ERROR, LogMsg_2(RFC_TRACE | BT_TRACE_ERROR, "Port error state %d event %d",
                port->session.state, event));
            return;
        case RFC_PORT_EVENT_CLEAR:
            rfc_port_closed(port);
            return;
        case RFC_PORT_EVENT_SEND:
            GKI_freebuf(data);
            return;
        case RFC_EVENT_ACCEPT:
            port->session.link->isCloser = TRUE;
        case RFC_EVENT_REJECT:
            rfc_port_closed(port);
            return;
        case RFC_EVENT_START:
            rfc_send_dm(port->session.link, port->id, TRUE);
            return;
        case RFC_EVENT_DISCONNECT:
            rfc_send_dm(port->session.link, port->id, TRUE);
            return;
        case RFC_EVENT_DATA:
            GKI_freebuf(data);
            rfc_send_dm(port->session.link, port->id, FALSE);
            return;
        case RFC_EVENT_TIMEOUT:
            rfc_port_closed(port);
            return;
    }
    RFC_LOG(WARNING, LogMsg_1(RFC_TRACE | BT_TRACE_WARNING, "Port state disc_wait_ua Event ignored %d", event));
}

static void HandleData(RfcPort* port, BT_HDR* message) {
    PORT_DataInd(port->session.link, port->id, message);
}

void rfc_process_pn(RfcLink* link, u8 isCommand, RfcFrame* frame) {
    RfcPort* port;
    u8 id = frame->port;

    if (isCommand) {
        if (link->state != RFC_LINK_WAIT_DISCONNECT) {
            PORT_ParNegInd(link, id, frame->parameters.mtu, frame->parameters.layer, frame->parameters.credits);
        } else {
            rfc_send_dm(link, id, FALSE);
            RFC_LOG(WARNING, LogMsg_0(RFC_TRACE | BT_TRACE_WARNING, "***** MX PN while disconnecting *****"));
        }
        return;
    }

    port = port_find_mcb_dlci_port(link, id);
    if (port == NULL || !(port->session.waiting & RFC_WAIT_PARAMETERS)) {
        return;
    }
    port->session.waiting &= ~RFC_WAIT_PARAMETERS;
    rfc_port_timer_stop(port);
    PORT_ParNegCnf(link, id, frame->parameters.mtu, frame->parameters.layer, frame->parameters.credits);
}

void rfc_process_rpn(RfcLink* link, u8 isCommand, u8 isQuestion, RfcFrame* frame) {
    PortSettings settings;
    RfcPort* port;

    if ((port = port_find_mcb_dlci_port(link, frame->port)) == NULL) {
        if (isCommand) {
            memset(&settings, 0, sizeof(PortSettings));
            CopySettings(&settings, frame);
            PORT_PortNegInd(link, frame->port, &settings, frame->settings.mask);
        }
        return;
    }
    if (isCommand && isQuestion) {
        settings = port->peerSettings;
        rfc_send_rpn(link, frame->port, FALSE, &port->peerSettings, 0);
        return;
    }
    settings = port->peerSettings;
    CopySettings(&settings, frame);
    if (isCommand) {
        PORT_PortNegInd(link, frame->port, &settings, frame->settings.mask);
        return;
    }

    // An answer
    port = port_find_mcb_dlci_port(link, frame->port);
    if (port == NULL || !(port->session.waiting & (RFC_WAIT_SETTINGS | RFC_WAIT_SETTINGS_ASK))) {
        return;
    }
    rfc_port_timer_stop(port);
    if (port->session.waiting & RFC_WAIT_SETTINGS_ASK) {
        port->session.waiting &= ~RFC_WAIT_SETTINGS_ASK;
        port->peerSettings = settings;
        if (settings.flow == RFC_PORT_FLOW_SEND || settings.flow == RFC_PORT_FLOW_READY) {
            frame->settings.mask = RFC_SETTING_ALL;
        } else {
            port->peerSettings.flow = RFC_PORT_FLOW_SEND;
            port->session.waiting |= RFC_WAIT_SETTINGS;
            rfc_send_rpn(link, frame->port, TRUE, &port->peerSettings, RFC_SETTING_SEND_FLOW);
            rfc_port_timer_start(port, RFC_ANSWER_TIME);
            return;
        }
    } else {
        port->session.waiting &= ~RFC_WAIT_SETTINGS;
    }

    if ((frame->settings.mask & RFC_SETTING_SEND_FLOW) == RFC_SETTING_SEND_FLOW ||
        (frame->settings.mask & RFC_SETTING_READY_FLOW) == RFC_SETTING_READY_FLOW) {
        PORT_PortNegCnf(link, port->id, &settings, RFC_OK);
        return;
    }
    // The other side refused, tries the next way and then none
    if (port->peerSettings.flow == RFC_PORT_FLOW_SEND) {
        port->peerSettings.flow = RFC_PORT_FLOW_READY;
        port->session.waiting |= RFC_WAIT_SETTINGS;
        rfc_send_rpn(link, frame->port, TRUE, &port->peerSettings, RFC_SETTING_READY_FLOW);
        rfc_port_timer_start(port, RFC_ANSWER_TIME);
        return;
    }
    if (port->peerSettings.flow == RFC_PORT_FLOW_READY) {
        port->peerSettings.flow = 0;
        PORT_PortNegCnf(link, port->id, &settings, RFC_OK);
    }
}

void rfc_process_msc(RfcLink* link, u8 isCommand, RfcFrame* frame) {
    PortSignals own;
    RfcPort* port;
    u8 signals = frame->signals.signals;
    u8 isStopped = FALSE;

    port = port_find_mcb_dlci_port(link, frame->port);
    if (port == NULL) {
        return;
    }
    own.signals = 0;
    if (signals & RFC_SIGNAL_READY) {
        own.signals |= PORT_SIGNAL_READY;
    }
    if (signals & RFC_SIGNAL_SEND) {
        own.signals |= PORT_SIGNAL_SEND;
    }
    if (signals & RFC_SIGNAL_RING) {
        own.signals |= PORT_SIGNAL_RING;
    }
    if (signals & RFC_SIGNAL_VALID) {
        own.signals |= PORT_SIGNAL_LINE;
    }
    own.isStopped = (signals & RFC_SIGNAL_STOP) == RFC_SIGNAL_STOP;
    own.breakTime = frame->signals.hasBreak ? frame->signals.breakTime : 0;
    own.mustDrop = 0;
    own.breakOrder = 1;

    if (isCommand) {
        rfc_send_msc(link, frame->port, FALSE, &own);
        if (port->session.link->flow != RFC_FLOW_CREDITS) {
            port->peerSignals.isStopped = isStopped = own.isStopped;
            if (isStopped != port->send.isPeerStopped) {
                PORT_FlowInd(link, frame->port, !isStopped);
            }
        }
        PORT_ControlInd(link, frame->port, &own);
        return;
    }
    if (!(port->session.waiting & RFC_WAIT_SIGNALS)) {
        return;
    }
    port->session.waiting &= ~RFC_WAIT_SIGNALS;
    rfc_port_timer_stop(port);
    PORT_ControlCnf(port->session.link, port->id, &own);
}

void rfc_process_rls(RfcLink* link, u8 isCommand, RfcFrame* frame) {
    RfcPort* port;

    if (isCommand) {
        PORT_LineStatusInd(link, frame->port, frame->status.status);
        rfc_send_rls(link, frame->port, FALSE, frame->status.status);
    } else {
        port = port_find_mcb_dlci_port(link, frame->port);
        if (port == NULL || !(port->session.waiting & RFC_WAIT_STATUS)) {
            return;
        }
        port->session.waiting &= ~RFC_WAIT_STATUS;
        rfc_port_timer_stop(port);
    }
}

void rfc_process_nsc(RfcLink* link, RfcFrame* frame) {}

void rfc_process_test_rsp(RfcLink* link, BT_HDR* message) {
    GKI_freebuf(message);
}

void rfc_process_fcon(RfcLink* link, u8 isCommand) {
    if (isCommand) {
        gRfc.isPeerStopped = FALSE;
        rfc_send_fcon(link, FALSE);
        if (!link->isCongested) {
            PORT_FlowInd(link, 0, TRUE);
        }
    }
}

void rfc_process_fcoff(RfcLink* link, u8 isCommand) {
    if (isCommand) {
        gRfc.isPeerStopped = TRUE;
        if (!link->isCongested) {
            PORT_FlowInd(link, 0, FALSE);
        }
        rfc_send_fcoff(link, FALSE);
    }
}

void rfc_process_l2cap_congestion(RfcLink* link, u8 isCongested) {
    link->isCongested = isCongested;
    if (!isCongested) {
        rfc_check_send_cmd(link, NULL);
    }
    if (!gRfc.isPeerStopped) {
        if (!isCongested) {
            PORT_FlowInd(link, 0, TRUE);
        } else {
            PORT_FlowInd(link, 0, FALSE);
        }
    }
}

static void CopySettings(PortSettings* settings, RfcFrame* frame) {
    if (frame->settings.mask & RFC_SETTING_SPEED) {
        settings->speed = frame->settings.speed;
    }
    if (frame->settings.mask & RFC_SETTING_DATA_BITS) {
        settings->dataBits = frame->settings.dataBits;
    }
    if (frame->settings.mask & RFC_SETTING_STOP_BITS) {
        settings->stopBits = frame->settings.stopBits;
    }
    if (frame->settings.mask & RFC_SETTING_PARITY) {
        settings->parity = frame->settings.parity;
    }
    if (frame->settings.mask & RFC_SETTING_PARITY_TYPE) {
        settings->parityType = frame->settings.parityType;
    }
    if (frame->settings.mask & (RFC_SETTING_XON_FLOW | RFC_SETTING_SEND_FLOW | RFC_SETTING_READY_FLOW)) {
        settings->flow = frame->settings.flow;
    }
    if (frame->settings.mask & RFC_SETTING_XON) {
        settings->xon = frame->settings.xon;
    }
    if (frame->settings.mask & RFC_SETTING_XOFF) {
        settings->xoff = frame->settings.xoff;
    }
}
