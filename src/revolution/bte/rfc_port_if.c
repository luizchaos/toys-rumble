#include "revolution/bte_serial.h"

// What the ports ask of the link

Rfc gRfc;

void RFCOMM_StartReq(RfcLink* link) {
    rfc_mx_sm_execute(link, RFC_LINK_EVENT_START, NULL);
}

void RFCOMM_StartRsp(RfcLink* link, u16 result) {
    rfc_mx_sm_execute(link, RFC_LINK_EVENT_ANSWER, &result);
}

void RFCOMM_DlcEstablishReq(RfcLink* link, u8 id, u16 mtu) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);

    if (link->state != RFC_LINK_CONNECTED) {
        PORT_DlcEstablishCnf(link, id, 0, RFC_ERROR);
        return;
    }
    rfc_port_sm_execute(port, RFC_PORT_EVENT_OPEN, NULL);
}

void RFCOMM_DlcEstablishRsp(RfcLink* link, u8 id, u16 mtu, u16 result) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);

    if (link->state != RFC_LINK_CONNECTED && result == RFC_OK) {
        PORT_DlcReleaseInd(link, id);
        return;
    }
    rfc_port_sm_execute(port, RFC_PORT_EVENT_ANSWER, &result);
}

void RFCOMM_ParNegReq(RfcLink* link, u8 id, u16 mtu) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);
    u8 flow, layer, credits;

    if (link->state != RFC_LINK_CONNECTED) {
        port->error = PORT_RESULT_PARAMETERS_FAILED;
        return;
    }

    flow = link->flow == RFC_FLOW_UNKNOWN ? RFC_FLOW_CREDITS : link->flow;
    if (flow == RFC_FLOW_CREDITS) {
        layer = RFC_LAYER_CREDITS_ASK;
        credits = port->maxCredits < RFC_MAX_START_CREDITS ? port->maxCredits : RFC_MAX_START_CREDITS;
        port->receiveCredits = credits;
    } else {
        layer = RFC_LAYER_SIGNALS;
        credits = 0;
    }

    port->session.waiting |= RFC_WAIT_PARAMETERS;
    rfc_send_pn(link, id, TRUE, mtu, layer, credits);
    rfc_port_timer_start(port, RFC_ANSWER_TIME);
}

void RFCOMM_ParNegRsp(RfcLink* link, u8 id, u16 mtu, u8 layer, u8 credits) {
    if (link->state != RFC_LINK_CONNECTED) {
        return;
    }
    rfc_send_pn(link, id, FALSE, mtu, layer, credits);
}

void RFCOMM_PortNegReq(RfcLink* link, u8 id, PortSettings* settings) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);

    if (link->state != RFC_LINK_CONNECTED) {
        PORT_PortNegCnf(link, id, NULL, RFC_ERROR);
        return;
    }
    if (settings == NULL) {
        port->session.waiting |= RFC_WAIT_SETTINGS_ASK;
    } else {
        port->session.waiting |= RFC_WAIT_SETTINGS;
    }
    rfc_send_rpn(link, id, TRUE, settings, RFC_SETTING_ALL);
    rfc_port_timer_start(port, RFC_ANSWER_TIME);
}

void RFCOMM_PortNegRsp(RfcLink* link, u8 id, PortSettings* settings, u16 mask) {
    if (link->state != RFC_LINK_CONNECTED) {
        return;
    }
    rfc_send_rpn(link, id, FALSE, settings, mask);
}

void RFCOMM_ControlReq(RfcLink* link, u8 id, PortSignals* signals) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);

    if (port->state != PORT_OPENED || port->session.state != RFC_PORT_OPENED) {
        return;
    }
    port->control |= PORT_CONTROL_SENT;
    port->session.waiting |= RFC_WAIT_SIGNALS;
    rfc_send_msc(link, id, TRUE, signals);
    rfc_port_timer_start(port, RFC_ANSWER_TIME);
}

void RFCOMM_FlowReq(RfcLink* link, u8 id, u8 isOn) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);

    if (port->state != PORT_OPENED || port->session.state != RFC_PORT_OPENED) {
        return;
    }
    port->signals.isStopped = !isOn;
    port->session.waiting |= RFC_WAIT_SIGNALS;
    rfc_send_msc(link, id, TRUE, &port->signals);
    rfc_port_timer_start(port, RFC_ANSWER_TIME);
}

void RFCOMM_LineStatusReq(RfcLink* link, u8 id, u8 status) {
    RfcPort* port = port_find_mcb_dlci_port(link, id);

    if (port->state != PORT_OPENED || port->session.state != RFC_PORT_OPENED) {
        return;
    }
    port->session.waiting |= RFC_WAIT_STATUS;
    rfc_send_rls(link, id, TRUE, status);
    rfc_port_timer_start(port, RFC_ANSWER_TIME);
}

void RFCOMM_DlcReleaseReq(RfcLink* link, u8 id) {
    rfc_port_sm_execute(port_find_mcb_dlci_port(link, id), RFC_PORT_EVENT_CLOSE, NULL);
}

void RFCOMM_DataReq(RfcLink* link, u8 id, BT_HDR* message) {
    rfc_port_sm_execute(port_find_mcb_dlci_port(link, id), RFC_PORT_EVENT_SEND, message);
}
