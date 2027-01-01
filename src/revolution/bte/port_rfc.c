#include "revolution/bte_serial.h"

#include <string.h>

// What the ports do with the events of the link

#define PROFILE_DIAL_UP 0x1103
#define PROFILE_FAX 0x1111

int port_open_continue(RfcPort* port) {
    RfcLink* link;

    RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "port_open_continue"));
    if ((link = rfc_alloc_multiplexer_channel(port->address, TRUE)) == NULL) {
        RFC_LOG(WARNING, LogMsg_0(RFC_TRACE | BT_TRACE_WARNING, "port_open_continue no mx channel"));
        port_release_port(port);
        return PORT_RESULT_NO_RESOURCES;
    }
    port->session.link = link;
    link->ports[port->id] = port->index;
    port_select_mtu(port);
    if (link->state == RFC_LINK_CONNECTED) {
        RFCOMM_ParNegReq(link, port->id, port->mtu);
    } else {
        RFCOMM_StartReq(link);
    }
    return PORT_RESULT_OK;
}

void port_start_control(RfcPort* port) {
    RfcLink* link = port->session.link;

    if (link == NULL) {
        return;
    }
    RFCOMM_ControlReq(link, port->id, &port->signals);
}

void port_start_par_neg(RfcPort* port) {
    RfcLink* link = port->session.link;

    if (link == NULL) {
        return;
    }
    RFCOMM_PortNegReq(link, port->id, &port->settings);
}

void port_start_close(RfcPort* port) {
    RfcLink* link = port->session.link;
    u8 oldSignals;
    u32 events = 0;

    port->lineStatus |= PORT_STATUS_FAILED;
    oldSignals = port->peerSignals.signals;
    port->peerSignals.signals &= ~(PORT_SIGNAL_READY | PORT_SIGNAL_SEND | PORT_SIGNAL_LINE);
    events |= port_get_signal_changes(port, oldSignals, port->peerSignals.signals);
    if (port->eventMask & PORT_EVENT_CONNECT_ERROR) {
        events |= PORT_EVENT_CONNECT_ERROR;
    }
    if (port->eventMask & PORT_EVENT_ERROR) {
        events |= PORT_EVENT_ERROR;
    }
    if (port->callback != NULL && events) {
        port->callback(events, port->index);
    }

    if (link == NULL || port->session.state == RFC_PORT_CLOSED) {
        if (port->stateCallback != NULL) {
            port->stateCallback(PORT_RESULT_CLOSED, port->index);
        }
        port_release_port(port);
    } else {
        RFCOMM_DlcReleaseReq(link, port->id);
    }
}

void PORT_StartCnf(RfcLink* link, u16 result) {
    RfcPort* port;
    int i;
    u8 isUnused = TRUE;

    RFC_LOG(EVENT, LogMsg_1(RFC_TRACE | BT_TRACE_EVENT, "PORT_StartCnf result:%d", result));
    port = gRfc.ports;
    for (i = 0; i < RFC_PORTS; i++, port++) {
        if (port->session.link == link) {
            isUnused = FALSE;
            if (result == RFC_OK) {
                RFCOMM_ParNegReq(link, port->id, port->mtu);
            } else {
                RFC_LOG(WARNING, LogMsg_1(RFC_TRACE | BT_TRACE_WARNING, "PORT_StartCnf failed result:%d", result));
                if (result == HCI_ERROR_PAGE_TIMEOUT) {
                    port->error = PORT_RESULT_PAGE_TIMEOUT;
                } else {
                    port->error = PORT_RESULT_START_FAILED;
                }
                rfc_release_multiplexer_channel(link);
                port->session.link = NULL;
                if (port->callback != NULL && (port->eventMask & PORT_EVENT_CONNECT_ERROR)) {
                    port->callback(PORT_EVENT_CONNECT_ERROR, port->index);
                }
                if (port->stateCallback != NULL) {
                    port->stateCallback(PORT_RESULT_START_FAILED, port->index);
                }
                port_release_port(port);
            }
        }
    }
    if (isUnused) {
        rfc_check_mcb_active(link);
    }
}

void PORT_StartInd(RfcLink* link) {
    RfcPort* port;
    int i;

    RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "PORT_StartInd"));
    port = gRfc.ports;
    for (i = 0; i < RFC_PORTS; i++, port++) {
        if (port->session.link == NULL || port->session.link == link) {
            RFCOMM_StartRsp(link, RFC_OK);
            return;
        }
    }
    RFCOMM_StartRsp(link, RFC_ERROR);
}

void PORT_ParNegInd(RfcLink* link, u8 id, u16 mtu, u8 layer, u8 credits) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);
    u8 ownLayer, ownCredits;

    RFC_LOG(EVENT, LogMsg_2(RFC_TRACE | BT_TRACE_EVENT, "PORT_ParNegInd dlci:%d mtu:%d", id, mtu));
    if (port == NULL) {
        // A port that waits for anybody
        port = port_find_dlci_port(id);
        if (port == NULL) {
            rfc_send_dm(link, id, FALSE);
            rfc_check_mcb_active(link);
            RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "PORT_ParNegInd: port not found"));
            return;
        }
        link->ports[id] = port->index;
    }
    memcpy(port->address, link->address, BD_ADDR_LEN);
    port_select_mtu(port);
    port->session.link = link;
    port->mtu = port->mtu < mtu ? port->mtu : mtu;
    port->peerMtu = port->mtu;

    // The first port chooses for all
    if (link->flow == RFC_FLOW_UNKNOWN) {
        if (layer == RFC_LAYER_SIGNALS) {
            link->flow = RFC_FLOW_SIGNALS;
        } else {
            link->flow = RFC_FLOW_CREDITS;
        }
    }

    if (layer == RFC_LAYER_SIGNALS) {
        ownLayer = RFC_LAYER_SIGNALS;
        ownCredits = 0;
    } else if (link->flow == RFC_FLOW_CREDITS) {
        port_get_credits(port, credits);
        ownLayer = RFC_LAYER_CREDITS;
        ownCredits = port->maxCredits < RFC_MAX_START_CREDITS ? port->maxCredits : RFC_MAX_START_CREDITS;
        port->receiveCredits = ownCredits;
    } else {
        ownLayer = RFC_LAYER_SIGNALS;
        ownCredits = 0;
    }
    RFCOMM_ParNegRsp(link, id, port->mtu, ownLayer, ownCredits);
}

void PORT_ParNegCnf(RfcLink* link, u8 id, u16 mtu, u8 layer, u8 credits) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);

    RFC_LOG(EVENT, LogMsg_4(RFC_TRACE | BT_TRACE_EVENT, "PORT_ParNegCnf dlci:%d mtu:%d cl: %d k: %d",
        id, mtu, layer, credits));
    if (port == NULL) {
        return;
    }
    if (link->flow == RFC_FLOW_UNKNOWN) {
        if (layer == RFC_LAYER_CREDITS) {
            link->flow = RFC_FLOW_CREDITS;
        } else {
            link->flow = RFC_FLOW_SIGNALS;
        }
    }
    port->mtu = port->mtu < mtu ? port->mtu : mtu;
    port->peerMtu = port->mtu;
    if (link->flow == RFC_FLOW_CREDITS) {
        port_get_credits(port, credits);
    }
    if (port->state == PORT_OPENING) {
        RFCOMM_DlcEstablishReq(link, port->id, port->mtu);
    }
}

void PORT_DlcEstablishInd(RfcLink* link, u8 id, u16 mtu) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);

    RFC_LOG(EVENT, LogMsg_2(RFC_TRACE | BT_TRACE_EVENT, "PORT_DlcEstablishInd dlci:%d mtu:%d", id, mtu));
    if (port == NULL) {
        port = port_find_dlci_port(id);
        if (port == NULL) {
            RFCOMM_DlcEstablishRsp(link, id, 0, RFC_ERROR);
            return;
        }
        link->ports[id] = port->index;
    }
    if (mtu != 0 && mtu < port->peerMtu) {
        port->peerMtu = mtu;
    }
    rfc_timer_stop(link);
    RFCOMM_DlcEstablishRsp(link, id, port->mtu, RFC_OK);
    if (port->callback != NULL && (port->eventMask & PORT_EVENT_CONNECTED)) {
        port->callback(PORT_EVENT_CONNECTED, port->index);
    }
    if (port->stateCallback != NULL) {
        port->stateCallback(PORT_RESULT_OK, port->index);
    }
    port->state = PORT_OPENED;
}

void PORT_DlcEstablishCnf(RfcLink* link, u8 id, u16 mtu, u16 result) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);

    RFC_LOG(EVENT, LogMsg_3(RFC_TRACE | BT_TRACE_EVENT, "PORT_DlcEstablishCnf dlci:%d mtu:%d result:%d",
        id, mtu, result));
    if (port == NULL) {
        return;
    }
    if (result != RFC_OK) {
        port->error = PORT_RESULT_START_FAILED;
        port_rfc_closed(port, PORT_RESULT_START_FAILED);
        return;
    }
    if (mtu != 0 && mtu < port->peerMtu) {
        port->peerMtu = mtu;
    }
    rfc_timer_stop(link);
    if (port->callback != NULL && (port->eventMask & PORT_EVENT_CONNECTED)) {
        port->callback(PORT_EVENT_CONNECTED, port->index);
    }
    if (port->stateCallback != NULL) {
        port->stateCallback(PORT_RESULT_OK, port->index);
    }
    port->state = PORT_OPENED;

    if (port->uuid == PROFILE_DIAL_UP || port->uuid == PROFILE_FAX) {
        RFCOMM_PortNegReq(port->session.link, port->id, NULL);
    } else {
        RFCOMM_ControlReq(port->session.link, port->id, &port->signals);
    }
}

void PORT_PortNegInd(RfcLink* link, u8 id, PortSettings* settings, u16 mask) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);

    RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "PORT_PortNegInd"));
    if (port == NULL) {
        port = port_find_dlci_port(id);
        if (port == NULL) {
            port->peerSettings = *settings; // Without a port
            RFCOMM_PortNegRsp(link, id, settings, 0);
            return;
        }
        link->ports[id] = port->index;
    }
    port->peerSettings = *settings;
    RFCOMM_PortNegRsp(link, id, settings, mask);
}

void PORT_PortNegCnf(RfcLink* link, u8 id, PortSettings* settings, u16 result) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);

    RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "PORT_PortNegCnf"));
    if (port == NULL) {
        RFC_LOG(WARNING, LogMsg_0(RFC_TRACE | BT_TRACE_WARNING, "PORT_PortNegCnf no port"));
        return;
    }
    if (result != RFC_OK) {
        port->error = PORT_RESULT_SETTINGS_FAILED;
        RFCOMM_DlcReleaseReq(link, port->id);
        port_rfc_closed(port, PORT_RESULT_SETTINGS_FAILED);
        return;
    }
    if (!(port->control & PORT_CONTROL_SENT)) {
        RFCOMM_ControlReq(port->session.link, port->id, &port->signals);
    } else {
        RFC_LOG(WARNING, LogMsg_0(RFC_TRACE | BT_TRACE_WARNING, "PORT_PortNegCnf Control Already sent"));
    }
}

void PORT_ControlInd(RfcLink* link, u8 id, PortSignals* signals) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);
    u32 events;
    u8 oldSignals;

    RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "PORT_ControlInd"));
    if (port == NULL) {
        return;
    }
    oldSignals = port->peerSignals.signals;
    events = port_get_signal_changes(port, oldSignals, signals->signals);
    port->peerSignals = *signals;
    if (!(port->control & PORT_CONTROL_SENT)) {
        RFCOMM_ControlReq(port->session.link, port->id, &port->signals);
    } else {
        if (!(port->control & PORT_CONTROL_RECEIVED)) {
            events |= PORT_EVENT_CONNECTED & port->eventMask;
        }
        if (port->control & PORT_CONTROL_CONFIRMED) {
            events |= port_rfc_send_tx_data(port);
        }
    }
    port->control |= PORT_CONTROL_RECEIVED | PORT_CONTROL_ANSWERED;
    if (signals->breakTime) {
        events |= PORT_EVENT_BREAK & port->eventMask;
    }
    if (events && port->callback != NULL) {
        port->callback(events, port->index);
    }
    RFC_LOG(EVENT, LogMsg_4(RFC_TRACE | BT_TRACE_EVENT, "PORT_ControlInd DTR_DSR : %d, RTS_CTS : %d, RI : %d, DCD : %d",
        port->peerSignals.signals & PORT_SIGNAL_READY ? 1 : 0, port->peerSignals.signals & PORT_SIGNAL_SEND ? 1 : 0,
            port->peerSignals.signals & PORT_SIGNAL_RING ? 1 : 0,
                port->peerSignals.signals & PORT_SIGNAL_LINE ? 1 : 0));
}

void PORT_ControlCnf(RfcLink* link, u8 id, PortSignals* signals) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);
    u32 events = 0;

    RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "PORT_ControlCnf"));
    if (port == NULL) {
        return;
    }
    if (!(port->control & PORT_CONTROL_CONFIRMED)) {
        port->control |= PORT_CONTROL_CONFIRMED;
        if (port->control & PORT_CONTROL_RECEIVED) {
            events = port->eventMask & PORT_EVENT_CONNECTED;
        }
    }
    if (port->control & PORT_CONTROL_RECEIVED) {
        events |= port_rfc_send_tx_data(port);
    }
    if (events && port->callback != NULL) {
        port->callback(events, port->index);
    }
}

void PORT_LineStatusInd(RfcLink* link, u8 id, u8 status) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);
    u32 events = 0;

    RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "PORT_LineStatusInd"));
    if (port == NULL) {
        return;
    }
    port->lineStatus |= status;
    if (status & PORT_STATUS_OVERRUN) {
        events |= PORT_EVENT_OVERRUN;
    }
    if (status & PORT_STATUS_BREAK) {
        events |= PORT_EVENT_BREAK;
    }
    if (status & ~(PORT_STATUS_OVERRUN | PORT_STATUS_BREAK)) {
        events |= PORT_EVENT_ERROR;
    }
    if (port->callback != NULL && (port->eventMask & events)) {
        port->callback(port->eventMask & events, port->index);
    }
}

void PORT_DlcReleaseInd(RfcLink* link, u8 id) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);

    RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "PORT_DlcReleaseInd"));
    if (port == NULL) {
        return;
    }
    port_rfc_closed(port, PORT_RESULT_CLOSED);
}

void PORT_CloseInd(RfcLink* link) {
    RfcPort* port;
    int i;

    RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "PORT_CloseInd"));
    port = gRfc.ports;
    for (i = 0; i < RFC_PORTS; i++, port++) {
        if (port->session.link == link) {
            port_rfc_closed(port, PORT_RESULT_PEER_FAILED);
        }
    }
    rfc_release_multiplexer_channel(link);
}

void Port_TimeOutCloseMux(RfcLink* link) {
    RfcPort* port;
    int i;

    RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "Port_TimeOutCloseMux"));
    port = gRfc.ports;
    for (i = 0; i < RFC_PORTS; i++, port++) {
        if (port->session.link == link) {
            port_rfc_closed(port, PORT_RESULT_TIMEOUT);
        }
    }
}

void PORT_DataInd(RfcLink* link, u8 id, BT_HDR* message) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);
    u8 eventCharacter;
    u32 events = 0;
    u8* data;
    int i;

    RFC_LOG(EVENT, LogMsg_1(RFC_TRACE | BT_TRACE_EVENT, "PORT_DataInd with data length %d", message->len));
    if (port == NULL) {
        GKI_freebuf(message);
        return;
    }

    // Straight to the user
    if (port->dataCallback != NULL) {
        port_flow_control_peer(port, TRUE, 1);
        port->dataCallback(port->index, BT_DATA(message), message->len);
        GKI_freebuf(message);
        return;
    }

    if (port->receive.size + message->len > RFC_RECEIVE_CRITICAL ||
        port->receive.queue.count + 1 > port->criticalCount) {
        RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "PORT_DataInd. Buffer over run. Dropping the buffer"));
        GKI_freebuf(message);
        RFCOMM_LineStatusReq(link, id, PORT_STATUS_OVERRUN);
        return;
    }

    if ((eventCharacter = port->settings.eventCharacter) != 0 && (port->eventMask & PORT_EVENT_CHARACTER)) {
        for (i = 0, data = BT_DATA(message); i < message->len; i++) {
            if (*data++ == eventCharacter) {
                events |= PORT_EVENT_CHARACTER;
                break;
            }
        }
    }
    GKI_enqueue(&port->receive.queue, message);
    port->receive.size += message->len;
    port_flow_control_peer(port, FALSE, 0);

    if (port->receive.isUserStopped) {
        if (events & PORT_EVENT_CHARACTER) {
            port->hasCharacterEvent = TRUE;
        }
        return;
    }
    events |= PORT_EVENT_RECEIVED;
    events &= port->eventMask;
    if (port->callback != NULL && events) {
        port->callback(events, port->index);
    }
}

// Of one port, or of all with 0
void PORT_FlowInd(RfcLink* link, u8 id, u8 isOn) {
    RfcPort* port = NULL;
    u32 events = 0;
    int i;

    RFC_LOG(EVENT, LogMsg_1(RFC_TRACE | BT_TRACE_EVENT, "PORT_FlowInd fc:%d", isOn));
    if (id == 0) {
        link->isPeerReady = isOn;
    } else {
        if ((port = port_find_mcb_dlci_port(link, id)) == NULL) {
            return;
        }
        port->send.isPeerStopped = !isOn;
    }

    for (i = 0; i < RFC_PORTS; i++) {
        if (id == 0) {
            port = &gRfc.ports[i];
            if (!port->isUsed || port->session.link != link || port->session.state != RFC_PORT_OPENED) {
                continue;
            }
        }
        events = 0;
        events |= port_flow_control_user(port);
        events |= port_rfc_send_tx_data(port);
        events &= port->eventMask;
        if (port->callback != NULL && events) {
            port->callback(events, port->index);
        }
        if (id != 0) {
            break;
        }
    }
}

u32 port_rfc_send_tx_data(RfcPort* port) {
    u32 events = 0;
    BT_HDR* message;

    if (port->send.size > 0) {
        while (!port->send.isPeerStopped && port->session.link != NULL && port->session.link->isPeerReady) {
            if ((message = (BT_HDR*)GKI_dequeue(&port->send.queue)) != NULL) {
                RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "Sending RFCOMM_DataReq"));
                port->send.size -= message->len;
                RFCOMM_DataReq(port->session.link, port->id, message);
                events |= PORT_EVENT_SENT;
                if (port->send.size == 0) {
                    events |= PORT_EVENT_SEND_EMPTY;
                    break;
                }
            } else {
                events |= PORT_EVENT_SEND_EMPTY;
                break;
            }
        }
        events |= port_flow_control_user(port);
    }
    return events & port->eventMask;
}

void port_rfc_closed(RfcPort* port, u8 result) {
    u8 oldSignals;
    u32 events = 0;
    RfcLink* link = port->session.link;

    // A server goes on waiting
    if (port->state == PORT_OPENING && port->isServer) {
        RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "port_rfc_closed in OPENING state ignored"));
        rfc_port_timer_stop(port);
        port->session.state = RFC_PORT_CLOSED;
        if (link != NULL) {
            link->ports[port->id] = 0;
            rfc_check_mcb_active(link);
            port->session.link = NULL;
        }
        port->id &= 0xFE;
        return;
    }

    if (port->state != PORT_CLOSING && port->state != PORT_CLOSED) {
        port->lineStatus |= PORT_STATUS_FAILED;
        oldSignals = port->peerSignals.signals;
        port->peerSignals.signals &= ~(PORT_SIGNAL_READY | PORT_SIGNAL_SEND | PORT_SIGNAL_LINE);
        events |= port_get_signal_changes(port, oldSignals, port->peerSignals.signals);
        if (port->eventMask & PORT_EVENT_CONNECT_ERROR) {
            events |= PORT_EVENT_CONNECT_ERROR;
        }
    }
    RFC_LOG(EVENT, LogMsg_2(RFC_TRACE | BT_TRACE_EVENT, "port_rfc_closed state:%d sending events:%x",
        port->state, events));
    if (port->callback != NULL && events) {
        port->callback(events, port->index);
    }
    if (port->stateCallback != NULL) {
        port->stateCallback(result, port->index);
    }
    port->session.state = RFC_PORT_CLOSED;
    port_release_port(port);
}

void port_get_credits(RfcPort* port, u8 credits) {
    port->sendCredits = credits;
    if (port->sendCredits == 0) {
        port->send.isPeerStopped = TRUE;
    }
}
