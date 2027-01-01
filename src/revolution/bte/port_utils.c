#include "revolution/bte_serial.h"

#include <string.h>

// The list of the ports and the limits of their queues

// 9600 bits per second, 8 data bits, 1 stop bit and no parity
static const PortSettings sDefaultSettings = {3, 3, 0, 0, 0, 0, 0, 0x11, 0x13};

RfcPort* port_allocate_port(u8 id, BD_ADDR address) {
    RfcPort* port = gRfc.ports;
    u8 i, index;

    for (i = 0, index = gRfc.lastPort + 1; i < RFC_PORTS; i++, index++) {
        if (index >= RFC_PORTS) {
            index = 0;
        }
        port = &gRfc.ports[index];
        if (!port->isUsed) {
            memset(port, 0, sizeof(RfcPort));
            port->isUsed = TRUE;
            port->index = index + 1;
            port->id = id;
            memcpy(port->address, address, BD_ADDR_LEN);
            port_set_defaults(port);
            gRfc.lastPort = index;
            return port;
        }
    }
    return NULL;
}

void port_set_defaults(RfcPort* port) {
    port->eventMask = 0;
    port->callback = NULL;
    port->control = 0;
    port->error = 0;
    port->lineStatus = 0;
    port->hasCharacterEvent = FALSE;
    port->peerMtu = RFC_DEFAULT_MTU;
    port->settings = sDefaultSettings;
    port->peerSettings = sDefaultSettings;
    port->sendCredits = 0;
    port->receiveCredits = 0;
    memset(&port->signals, 0, sizeof(port->signals));
    memset(&port->peerSignals, 0, sizeof(port->peerSignals));
    memset(&port->receive, 0, sizeof(port->receive));
    memset(&port->send, 0, sizeof(port->send));
}

// The greatest size that fills whole packets of the link
void port_select_mtu(RfcPort* port) {
    u16 size;

    if (port->mtu == 0) {
        size = btm_get_max_packet_size(port->address);
        if (size == 0) {
            RFC_LOG(WARNING, LogMsg_0(RFC_TRACE | BT_TRACE_WARNING, "port_select_mtu bad packet size"));
            port->mtu = RFC_DEFAULT_MTU;
        } else if (RFC_MTU + RFC_CHANNEL_OVERHEAD >= size) {
            port->mtu = (RFC_MTU + RFC_CHANNEL_OVERHEAD) / size * size - RFC_OVERHEAD - RFC_CHANNEL_OVERHEAD;
            RFC_LOG(DEBUG, LogMsg_1(RFC_TRACE | BT_TRACE_DEBUG, "port_select_mtu selected %d based on connection speed",
                port->mtu));
        } else {
            port->mtu = RFC_MTU - RFC_OVERHEAD;
            RFC_LOG(DEBUG, LogMsg_1(RFC_TRACE | BT_TRACE_DEBUG, "port_select_mtu selected %d based on l2cap PDU size",
                port->mtu));
        }
    } else {
        RFC_LOG(DEBUG, LogMsg_1(RFC_TRACE | BT_TRACE_DEBUG, "port_select_mtu application selected %d", port->mtu));
    }
    port->maxCredits = RFC_RECEIVE_HIGH / port->mtu;
    port->lowCredits = RFC_RECEIVE_LOW / port->mtu;
    port->criticalCount = RFC_RECEIVE_CRITICAL / port->mtu;
    RFC_LOG(DEBUG, LogMsg_3(RFC_TRACE | BT_TRACE_DEBUG,
        "port_select_mtu credit_rx_max %d, credit_rx_low %d, rx_buf_critical %d", port->maxCredits, port->lowCredits,
            port->criticalCount));
}

void port_release_port(RfcPort* port) {
    BT_HDR* message;

    while ((message = (BT_HDR*)GKI_dequeue(&port->receive.queue)) != NULL) {
        GKI_freebuf(message);
    }
    port->receive.size = 0;
    while ((message = (BT_HDR*)GKI_dequeue(&port->send.queue)) != NULL) {
        GKI_freebuf(message);
    }
    port->send.size = 0;
    port->state = PORT_CLOSED;
    if (port->session.state == RFC_PORT_CLOSED) {
        RFC_LOG(DEBUG, LogMsg_0(RFC_TRACE | BT_TRACE_DEBUG, "rfc_port_closed DONE"));
        if (port->session.link != NULL) {
            port->session.link->ports[port->id] = 0;
            rfc_check_mcb_active(port->session.link);
        }
        rfc_port_timer_stop(port);
        memset(port, 0, sizeof(RfcPort));
    }
}

RfcLink* port_find_mcb(BD_ADDR address) {
    int i;

    for (i = 0; i < RFC_LINKS; i++) {
        if (gRfc.links[i].state != RFC_LINK_IDLE && memcmp(gRfc.links[i].address, address, BD_ADDR_LEN) == 0) {
            return &gRfc.links[i];
        }
    }
    return NULL;
}

RfcPort* port_find_mcb_dlci_port(RfcLink* link, u8 id) {
    u8 index;

    if (link == NULL) {
        return NULL;
    }
    if (id > RFC_MAX_PORT_ID) {
        return NULL;
    }
    index = link->ports[id];
    if (index == 0) {
        return NULL;
    }
    return &gRfc.ports[index - 1];
}

RfcPort* port_find_dlci_port(u8 id) {
    u16 i;
    RfcPort* port;

    for (i = 0; i < RFC_PORTS; i++) {
        port = &gRfc.ports[i];
        if (port->isUsed && port->session.link == NULL) {
            if (port->id == id) {
                return port;
            }
            // The lowest bit says who started the link
            if ((id & 1) && port->id == id - 1) {
                port->id++;
                return port;
            }
        }
    }
    return NULL;
}

RfcPort* port_find_port(u8 id, BD_ADDR address) {
    u16 i;
    RfcPort* port;

    for (i = 0; i < RFC_PORTS; i++) {
        port = &gRfc.ports[i];
        if (port->isUsed && port->id == id && memcmp(port->address, address, BD_ADDR_LEN) == 0) {
            return port;
        }
    }
    return NULL;
}

// The event when the user must stop or may send again
u32 port_flow_control_user(RfcPort* port) {
    u32 events = 0;
    u8 isStopped = port->send.isPeerStopped || port->session.link == NULL || !port->session.link->isPeerReady ||
                   port->send.size > RFC_SEND_HIGH || port->send.queue.count > RFC_SEND_HIGH_COUNT;

    if (port->send.isUserStopped == isStopped) {
        return 0;
    }
    port->send.isUserStopped = isStopped;
    if (isStopped) {
        events = PORT_EVENT_FLOW;
    } else {
        events = PORT_EVENT_FLOW | PORT_EVENT_FLOW_ON;
    }
    return events;
}

u32 port_get_signal_changes(RfcPort* port, u8 oldSignals, u8 signals) {
    u8 changed = signals ^ oldSignals;
    u32 events = 0;

    if (changed & PORT_SIGNAL_READY) {
        events |= PORT_EVENT_READY_SIGNAL;
        if (signals & PORT_SIGNAL_READY) {
            events |= PORT_EVENT_READY_SIGNAL_ON;
        }
    }
    if (changed & PORT_SIGNAL_SEND) {
        events |= PORT_EVENT_SEND_SIGNAL;
        if (signals & PORT_SIGNAL_SEND) {
            events |= PORT_EVENT_SEND_SIGNAL_ON;
        }
    }
    if (changed & PORT_SIGNAL_RING) {
        events |= PORT_EVENT_RING;
    }
    if (changed & PORT_SIGNAL_LINE) {
        events |= PORT_EVENT_LINE_SIGNAL;
        if (signals & PORT_SIGNAL_LINE) {
            events |= PORT_EVENT_LINE_SIGNAL_ON;
        }
    }
    return port->eventMask & events;
}

// Stops the other side, or lets it send again after "count" messages were read
void port_flow_control_peer(RfcPort* port, u8 isOn, u16 count) {
    if (port->session.link == NULL) {
        return;
    }

    if (port->session.link->flow == RFC_FLOW_CREDITS) {
        if (isOn) {
            if (count > port->receiveCredits) {
                port->receiveCredits = 0;
            } else {
                port->receiveCredits -= count;
            }
            if (port->receiveCredits <= port->lowCredits && !port->receive.isUserStopped &&
                port->maxCredits > port->receiveCredits) {
                rfc_send_credit(port->session.link, port->id, port->maxCredits - port->receiveCredits);
                port->receiveCredits = port->maxCredits;
                port->receive.isPeerStopped = FALSE;
            }
        } else {
            if (port->dataCallback != NULL) {
                port->receive.isPeerStopped = TRUE;
            } else if (port->receive.queue.count >= port->maxCredits) {
                port->receive.isPeerStopped = TRUE;
            }
        }
    } else if (isOn) {
        if (port->receive.isPeerStopped && port->receive.size < RFC_RECEIVE_LOW &&
            port->receive.queue.count < RFC_RECEIVE_LOW_COUNT) {
            port->receive.isPeerStopped = FALSE;
            if (!port->receive.isUserStopped) {
                RFCOMM_FlowReq(port->session.link, port->id, TRUE);
            }
        }
    } else if (port->dataCallback != NULL) {
        port->receive.isPeerStopped = TRUE;
        RFCOMM_FlowReq(port->session.link, port->id, FALSE);
    } else if ((port->receive.size > RFC_RECEIVE_HIGH || port->receive.queue.count > RFC_RECEIVE_HIGH_COUNT) &&
               !port->receive.isPeerStopped) {
        RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "PORT_DataInd Data reached HW. Sending FC set."));
        port->receive.isPeerStopped = TRUE;
        RFCOMM_FlowReq(port->session.link, port->id, FALSE);
    }
}
