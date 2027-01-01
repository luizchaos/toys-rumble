#include "revolution/bte_serial.h"

#include <string.h>

// The check byte, the timers and the credits of the serial ports

// CRC of 8 bits, from the lowest bit
static const u8 sCrc[256] = {
    0x00, 0x91, 0xE3, 0x72, 0x07, 0x96, 0xE4, 0x75, 0x0E, 0x9F, 0xED, 0x7C, 0x09, 0x98, 0xEA, 0x7B,
    0x1C, 0x8D, 0xFF, 0x6E, 0x1B, 0x8A, 0xF8, 0x69, 0x12, 0x83, 0xF1, 0x60, 0x15, 0x84, 0xF6, 0x67,
    0x38, 0xA9, 0xDB, 0x4A, 0x3F, 0xAE, 0xDC, 0x4D, 0x36, 0xA7, 0xD5, 0x44, 0x31, 0xA0, 0xD2, 0x43,
    0x24, 0xB5, 0xC7, 0x56, 0x23, 0xB2, 0xC0, 0x51, 0x2A, 0xBB, 0xC9, 0x58, 0x2D, 0xBC, 0xCE, 0x5F,
    0x70, 0xE1, 0x93, 0x02, 0x77, 0xE6, 0x94, 0x05, 0x7E, 0xEF, 0x9D, 0x0C, 0x79, 0xE8, 0x9A, 0x0B,
    0x6C, 0xFD, 0x8F, 0x1E, 0x6B, 0xFA, 0x88, 0x19, 0x62, 0xF3, 0x81, 0x10, 0x65, 0xF4, 0x86, 0x17,
    0x48, 0xD9, 0xAB, 0x3A, 0x4F, 0xDE, 0xAC, 0x3D, 0x46, 0xD7, 0xA5, 0x34, 0x41, 0xD0, 0xA2, 0x33,
    0x54, 0xC5, 0xB7, 0x26, 0x53, 0xC2, 0xB0, 0x21, 0x5A, 0xCB, 0xB9, 0x28, 0x5D, 0xCC, 0xBE, 0x2F,
    0xE0, 0x71, 0x03, 0x92, 0xE7, 0x76, 0x04, 0x95, 0xEE, 0x7F, 0x0D, 0x9C, 0xE9, 0x78, 0x0A, 0x9B,
    0xFC, 0x6D, 0x1F, 0x8E, 0xFB, 0x6A, 0x18, 0x89, 0xF2, 0x63, 0x11, 0x80, 0xF5, 0x64, 0x16, 0x87,
    0xD8, 0x49, 0x3B, 0xAA, 0xDF, 0x4E, 0x3C, 0xAD, 0xD6, 0x47, 0x35, 0xA4, 0xD1, 0x40, 0x32, 0xA3,
    0xC4, 0x55, 0x27, 0xB6, 0xC3, 0x52, 0x20, 0xB1, 0xCA, 0x5B, 0x29, 0xB8, 0xCD, 0x5C, 0x2E, 0xBF,
    0x90, 0x01, 0x73, 0xE2, 0x97, 0x06, 0x74, 0xE5, 0x9E, 0x0F, 0x7D, 0xEC, 0x99, 0x08, 0x7A, 0xEB,
    0x8C, 0x1D, 0x6F, 0xFE, 0x8B, 0x1A, 0x68, 0xF9, 0x82, 0x13, 0x61, 0xF0, 0x85, 0x14, 0x66, 0xF7,
    0xA8, 0x39, 0x4B, 0xDA, 0xAF, 0x3E, 0x4C, 0xDD, 0xA6, 0x37, 0x45, 0xD4, 0xA1, 0x30, 0x42, 0xD3,
    0xB4, 0x25, 0x57, 0xC6, 0xB3, 0x22, 0x50, 0xC1, 0xBA, 0x2B, 0x59, 0xC8, 0xBD, 0x2C, 0x5E, 0xCF,
};

u8 rfc_calc_fcs(u16 size, u8* data) {
    u8 crc = 0xFF;

    while (size--) {
        crc = sCrc[crc ^ *data++];
    }
    return 0xFF - crc;
}

u8 rfc_check_fcs(u16 size, u8* data, u8 check) {
    u8 crc = 0xFF;

    while (size--) {
        crc = sCrc[crc ^ *data++];
    }
    crc = sCrc[crc ^ check];
    return crc == 0xCF;
}

RfcLink* rfc_alloc_multiplexer_channel(BD_ADDR address, u8 isStarter) {
    int i, index;
    RfcLink* link = NULL;

    for (i = 0; i < RFC_LINKS; i++) {
        if (gRfc.links[i].state != RFC_LINK_IDLE && memcmp(gRfc.links[i].address, address, BD_ADDR_LEN) == 0) {
            rfc_timer_stop(&gRfc.links[i]);
            return &gRfc.links[i];
        }
    }

    for (i = 0, index = gRfc.lastLink + 1; i < RFC_LINKS; i++, index++) {
        if (index >= RFC_LINKS) {
            index = 0;
        }
        link = &gRfc.links[index];
        if (gRfc.links[index].state == RFC_LINK_IDLE) {
            memset(link, 0, sizeof(RfcLink));
            memcpy(link->address, address, BD_ADDR_LEN);
            GKI_init_q(&link->commands);
            link->isStarter = isStarter;
            rfc_timer_start(link, RFC_UNUSED_TIME);
            gRfc.lastLink = index;
            return link;
        }
    }
    return NULL;
}

void rfc_release_multiplexer_channel(RfcLink* link) {
    void* message;

    rfc_timer_stop(link);
    while ((message = GKI_dequeue(&link->commands)) != NULL) {
        GKI_freebuf(message);
    }
    memset(link, 0, sizeof(RfcLink));
    link->state = RFC_LINK_IDLE;
}

void rfc_timer_start(RfcLink* link, u16 time) {
    BtTimer* timer = &link->timer;

    RFC_LOG(EVENT, LogMsg_1(RFC_TRACE | BT_TRACE_EVENT, "rfc_timer_start - timeout:%d", time));
    timer->param = (u32)link;
    btu_start_timer(timer, BTU_TIMER_RFC_MUX, time);
}

void rfc_timer_stop(RfcLink* link) {
    RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "rfc_timer_stop"));
    btu_stop_timer(&link->timer);
}

void rfc_port_timer_start(RfcPort* port, u16 time) {
    BtTimer* timer = &port->session.timer;

    RFC_LOG(EVENT, LogMsg_1(RFC_TRACE | BT_TRACE_EVENT, "rfc_port_timer_start - timeout:%d", time));
    timer->param = (u32)port;
    btu_start_timer(timer, BTU_TIMER_RFC_PORT, time);
}

void rfc_port_timer_stop(RfcPort* port) {
    RFC_LOG(EVENT, LogMsg_0(RFC_TRACE | BT_TRACE_EVENT, "rfc_port_timer_stop"));
    btu_stop_timer(&port->session.timer);
}

// Ends the link that has no more ports
void rfc_check_mcb_active(RfcLink* link) {
    u16 i;

    for (i = 0; i < RFC_MAX_PORT_ID; i++) {
        if (link->ports[i] != 0) {
            link->isCloser = FALSE;
            return;
        }
    }
    if (link->isCloser) {
        link->isCloser = FALSE;
        rfc_mx_sm_execute(link, RFC_LINK_EVENT_CLOSE, NULL);
    } else {
        rfc_timer_start(link, RFC_RELEASE_TIME);
    }
}

void rfcomm_process_timeout(BtTimer* timer) {
    switch (timer->event) {
        case BTU_TIMER_RFC_MUX:
            rfc_mx_sm_execute((RfcLink*)timer->param, RFC_EVENT_TIMEOUT, NULL);
            break;
        case BTU_TIMER_RFC_PORT:
            rfc_port_sm_execute((RfcPort*)timer->param, RFC_EVENT_TIMEOUT, NULL);
            break;
        default:
            break;
    }
}

void rfc_sec_check_complete(BD_ADDR address, void* data, u8 result) {
    RfcPort* port = (RfcPort*)data;

    if (!port->isUsed ||
        (port->session.state != RFC_PORT_SECURITY_OUT && port->session.state != RFC_PORT_SECURITY_IN)) {
        return;
    }
    rfc_port_sm_execute((RfcPort*)data, RFC_PORT_EVENT_SECURITY, &result);
}

void rfc_port_closed(RfcPort* port) {
    RfcLink* link = port->session.link;

    RFC_LOG(DEBUG, LogMsg_0(RFC_TRACE | BT_TRACE_DEBUG, "rfc_port_closed"));
    rfc_port_timer_stop(port);
    port->session.state = RFC_PORT_CLOSED;
    if (link != NULL) {
        link->ports[port->id] = 0;
        port->id = 0;
        rfc_check_mcb_active(link);
    }
    port_rfc_closed(port, PORT_RESULT_CLOSED);
}

void rfc_inc_credit(RfcPort* port, u8 credits) {
    if (port->session.link->flow == RFC_FLOW_CREDITS) {
        port->sendCredits += credits;
        RFC_LOG(EVENT, LogMsg_1(RFC_TRACE | BT_TRACE_EVENT, "rfc_inc_credit:%d", port->sendCredits));
        if (port->send.isPeerStopped == TRUE) {
            PORT_FlowInd(port->session.link, port->id, TRUE);
        }
    }
}

void rfc_dec_credit(RfcPort* port) {
    if (port->session.link->flow == RFC_FLOW_CREDITS) {
        if (port->sendCredits > 0) {
            port->sendCredits--;
        }
        if (port->sendCredits == 0) {
            port->send.isPeerStopped = TRUE;
        }
    }
}

// Sends the commands that wait, this one included
void rfc_check_send_cmd(RfcLink* link, BT_HDR* message) {
    BT_HDR* next;

    if (message != NULL) {
        GKI_enqueue(&link->commands, message);
    }
    while (!link->isCongested) {
        if ((next = (BT_HDR*)GKI_dequeue(&link->commands)) == NULL) {
            break;
        }
        L2CA_DataWrite(link->channel, next);
    }
}
