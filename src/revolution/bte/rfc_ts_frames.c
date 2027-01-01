#include "revolution/bte_serial.h"

// The frames of the multiplexer

// The side that started marks its commands with 1 and its answers with 0, the other one does the opposite
#define COMMAND_BIT(isStarter, isCommand) ((((isStarter) && (isCommand)) || (!(isStarter) && !(isCommand))) << 1)
#define MUX_COMMAND_BIT(isCommand) ((isCommand) ? RFC_COMMAND_BIT : 0)
#define IS_COMMAND(isStarter, bit) (((isStarter) && !(bit)) || (!(isStarter) && (bit)))
#define IS_ANSWER(isStarter, bit) (((isStarter) && (bit)) || (!(isStarter) && !(bit)))
#define IS_VALID_PORT(id) ((id) == 0 || ((id) >= 2 && (id) <= RFC_MAX_PORT_ID))

void rfc_send_sabme(RfcLink* link, u8 id) {
    BT_HDR* message;
    u8* data;
    u8 command = COMMAND_BIT(link->isStarter, TRUE);

    if ((message = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) == NULL) {
        return;
    }
    message->offset = L2C_OFFSET;
    data = (u8*)(message + 1) + L2C_OFFSET;
    *data++ = RFC_EXTENSION | command | (id << RFC_ID_SHIFT);
    *data++ = RFC_FRAME_START | RFC_POLL;
    *data++ = RFC_EXTENSION | 0;
    *data = rfc_calc_fcs(RFC_FRAME_SIZE, (u8*)(message + 1) + L2C_OFFSET);
    message->len = 4;
    rfc_check_send_cmd(link, message);
}

void rfc_send_ua(RfcLink* link, u8 id) {
    BT_HDR* message;
    u8* data;
    u8 command = COMMAND_BIT(link->isStarter, FALSE);

    if ((message = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) == NULL) {
        return;
    }
    message->offset = L2C_OFFSET;
    data = (u8*)(message + 1) + L2C_OFFSET;
    *data++ = RFC_EXTENSION | command | (id << RFC_ID_SHIFT);
    *data++ = RFC_FRAME_ACCEPT | RFC_POLL;
    *data++ = RFC_EXTENSION | 0;
    *data = rfc_calc_fcs(RFC_FRAME_SIZE, (u8*)(message + 1) + L2C_OFFSET);
    message->len = 4;
    rfc_check_send_cmd(link, message);
}

void rfc_send_dm(RfcLink* link, u8 id, u8 isPoll) {
    BT_HDR* message;
    u8* data;
    u8 command = COMMAND_BIT(link->isStarter, FALSE);

    if ((message = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) == NULL) {
        return;
    }
    message->offset = L2C_OFFSET;
    data = (u8*)(message + 1) + L2C_OFFSET;
    *data++ = RFC_EXTENSION | command | (id << RFC_ID_SHIFT);
    *data++ = RFC_FRAME_REJECT | (isPoll ? RFC_POLL : 0);
    *data++ = RFC_EXTENSION | 0;
    *data = rfc_calc_fcs(RFC_FRAME_SIZE, (u8*)(message + 1) + L2C_OFFSET);
    message->len = 4;
    rfc_check_send_cmd(link, message);
}

void rfc_send_disc(RfcLink* link, u8 id) {
    BT_HDR* message;
    u8* data;
    u8 command = COMMAND_BIT(link->isStarter, TRUE);

    if ((message = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) == NULL) {
        return;
    }
    message->offset = L2C_OFFSET;
    data = (u8*)(message + 1) + L2C_OFFSET;
    *data++ = RFC_EXTENSION | command | (id << RFC_ID_SHIFT);
    *data++ = RFC_FRAME_DISCONNECT | RFC_POLL;
    *data++ = RFC_EXTENSION | 0;
    *data = rfc_calc_fcs(RFC_FRAME_SIZE, (u8*)(message + 1) + L2C_OFFSET);
    message->len = 4;
    rfc_check_send_cmd(link, message);
}

void rfc_send_buf_uih(RfcLink* link, u8 id, BT_HDR* message) {
    u8* data;
    u8 command = COMMAND_BIT(link->isStarter, TRUE);
    u8 credits;

    message->offset -= RFC_FRAME_SIZE;
    if (message->len > 127) {
        message->offset--;
    }
    if (id) {
        credits = message->layer_specific;
    } else {
        credits = 0;
    }
    if (credits) {
        message->offset--;
    }

    data = BT_DATA(message);
    *data++ = RFC_EXTENSION | command | (id << RFC_ID_SHIFT);
    *data++ = RFC_FRAME_DATA | (credits ? RFC_POLL : 0);
    if (message->len <= 127) {
        *data++ = RFC_EXTENSION | (message->len << 1);
        message->len += 3;
    } else {
        *data++ = (message->len & 0x7F) << 1;
        *data++ = message->len >> 7;
        message->len += 4;
    }
    if (credits) {
        *data++ = credits;
        message->len++;
    }

    data = BT_DATA(message) + message->len++;
    *data = rfc_calc_fcs(2, BT_DATA(message));
    if (id == RFC_MUX_PORT) {
        rfc_check_send_cmd(link, message);
    } else {
        L2CA_DataWrite(link->channel, message);
    }
}

void rfc_send_pn(RfcLink* link, u8 id, u8 isCommand, u16 mtu, u8 layer, u8 credits) {
    BT_HDR* message;
    u8* data;

    if ((message = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) == NULL) {
        return;
    }
    message->offset = L2C_OFFSET + RFC_FRAME_SIZE;
    data = BT_DATA(message);
    *data++ = RFC_EXTENSION | MUX_COMMAND_BIT(isCommand) | RFC_MUX_PARAMETERS;
    *data++ = RFC_EXTENSION | (RFC_MUX_PARAMETERS_SIZE << 1);
    *data++ = id;
    *data++ = 0 | layer;
    if (isCommand) {
        *data++ = 0;
    } else {
        *data++ = gRfc.frame.parameters.priority;
    }
    *data++ = 0;
    *data++ = mtu & 0xFF;
    *data++ = mtu >> 8;
    *data++ = 0;
    *data = credits;
    message->len = RFC_MUX_PARAMETERS_SIZE + 2;
    rfc_send_buf_uih(link, RFC_MUX_PORT, message);
}

void rfc_send_fcon(RfcLink* link, u8 isCommand) {
    BT_HDR* message;
    u8* data;

    if ((message = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) == NULL) {
        return;
    }
    message->offset = L2C_OFFSET + RFC_FRAME_SIZE;
    data = BT_DATA(message);
    *data++ = RFC_EXTENSION | MUX_COMMAND_BIT(isCommand) | RFC_MUX_FLOW_ON;
    *data++ = RFC_EXTENSION | (RFC_MUX_FLOW_SIZE << 1);
    message->len = RFC_MUX_FLOW_SIZE + 2;
    rfc_send_buf_uih(link, RFC_MUX_PORT, message);
}

void rfc_send_fcoff(RfcLink* link, u8 isCommand) {
    BT_HDR* message;
    u8* data;

    if ((message = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) == NULL) {
        return;
    }
    message->offset = L2C_OFFSET + RFC_FRAME_SIZE;
    data = BT_DATA(message);
    *data++ = RFC_EXTENSION | MUX_COMMAND_BIT(isCommand) | RFC_MUX_FLOW_OFF;
    *data++ = RFC_EXTENSION | (RFC_MUX_FLOW_SIZE << 1);
    message->len = RFC_MUX_FLOW_SIZE + 2;
    rfc_send_buf_uih(link, RFC_MUX_PORT, message);
}

void rfc_send_msc(RfcLink* link, u8 id, u8 isCommand, PortSignals* signals) {
    BT_HDR* message;
    u8* data;
    u8 bits = signals->signals;
    u8 breakTime = signals->breakTime;
    u8 size;

    if ((message = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) == NULL) {
        return;
    }
    message->offset = L2C_OFFSET + RFC_FRAME_SIZE;
    data = BT_DATA(message);
    if (breakTime) {
        size = RFC_MUX_SIGNALS_BREAK_SIZE;
    } else {
        size = RFC_MUX_SIGNALS_SIZE;
    }
    *data++ = RFC_EXTENSION | MUX_COMMAND_BIT(isCommand) | RFC_MUX_SIGNALS;
    *data++ = RFC_EXTENSION | (size << 1);
    *data++ = RFC_EXTENSION | RFC_COMMAND_BIT | (id << RFC_ID_SHIFT);
    *data++ = RFC_EXTENSION | (signals->isStopped ? RFC_SIGNAL_STOP : 0) |
              ((bits & PORT_SIGNAL_READY) ? RFC_SIGNAL_READY : 0) | ((bits & PORT_SIGNAL_SEND) ? RFC_SIGNAL_SEND : 0) |
              ((bits & PORT_SIGNAL_RING) ? RFC_SIGNAL_RING : 0) | ((bits & PORT_SIGNAL_LINE) ? RFC_SIGNAL_VALID : 0);
    if (breakTime) {
        *data++ = RFC_EXTENSION | RFC_SIGNAL_HAS_BREAK | (breakTime << 4);
    }
    message->len = size + 2;
    rfc_send_buf_uih(link, RFC_MUX_PORT, message);
}

void rfc_send_rls(RfcLink* link, u8 id, u8 isCommand, u8 status) {
    BT_HDR* message;
    u8* data;

    if ((message = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) == NULL) {
        return;
    }
    message->offset = L2C_OFFSET + RFC_FRAME_SIZE;
    data = BT_DATA(message);
    *data++ = RFC_EXTENSION | MUX_COMMAND_BIT(isCommand) | RFC_MUX_STATUS;
    *data++ = RFC_EXTENSION | (RFC_MUX_STATUS_SIZE << 1);
    *data++ = RFC_EXTENSION | RFC_COMMAND_BIT | (id << RFC_ID_SHIFT);
    *data++ = RFC_EXTENSION | status;
    message->len = RFC_MUX_STATUS_SIZE + 2;
    rfc_send_buf_uih(link, RFC_MUX_PORT, message);
}

void rfc_send_nsc(RfcLink* link) {
    BT_HDR* message;
    u8* data;

    if ((message = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) == NULL) {
        return;
    }
    message->offset = L2C_OFFSET + RFC_FRAME_SIZE;
    data = BT_DATA(message);
    *data++ = RFC_EXTENSION | MUX_COMMAND_BIT(FALSE) | RFC_MUX_UNKNOWN;
    *data++ = RFC_EXTENSION | (RFC_MUX_UNKNOWN_SIZE << 1);
    *data++ = gRfc.frame.isLast | (gRfc.frame.isCommand << 1) | gRfc.frame.type;
    message->len = RFC_MUX_UNKNOWN_SIZE + 2;
    rfc_send_buf_uih(link, RFC_MUX_PORT, message);
}

void rfc_send_rpn(RfcLink* link, u8 id, u8 isCommand, PortSettings* settings, u16 mask) {
    BT_HDR* message;
    u8* data;

    if ((message = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) == NULL) {
        return;
    }
    message->offset = L2C_OFFSET + RFC_FRAME_SIZE;
    data = BT_DATA(message);
    *data++ = RFC_EXTENSION | MUX_COMMAND_BIT(isCommand) | RFC_MUX_SETTINGS;
    if (settings == NULL) {
        *data++ = RFC_EXTENSION | (RFC_MUX_SETTINGS_ASK_SIZE << 1);
        *data++ = RFC_EXTENSION | RFC_COMMAND_BIT | (id << RFC_ID_SHIFT);
        message->len = RFC_MUX_SETTINGS_ASK_SIZE + 2;
    } else {
        *data++ = RFC_EXTENSION | (RFC_MUX_SETTINGS_SIZE << 1);
        *data++ = RFC_EXTENSION | RFC_COMMAND_BIT | (id << RFC_ID_SHIFT);
        *data++ = settings->speed;
        *data++ =
            (settings->dataBits << 0) | (settings->stopBits << 2) | (settings->parity << 3) |
                (settings->parityType << 4);
        *data++ = settings->flow;
        *data++ = settings->xon;
        *data++ = settings->xoff;
        *data++ = mask & 0xFF;
        *data++ = mask >> 8;
        message->len = RFC_MUX_SETTINGS_SIZE + 2;
    }
    rfc_send_buf_uih(link, RFC_MUX_PORT, message);
}

// The message is sent back, so it moves when it has no room for the headers
void rfc_send_test(RfcLink* link, u8 isCommand, BT_HDR* message) {
    u8* data;
    u16 i;
    u8* source;
    u8* dest;

    if (message->offset < L2C_OFFSET + RFC_HEADER_SIZE + 2) {
        source = BT_DATA(message) + message->len - 1;
        dest = (u8*)(message + 1) + L2C_OFFSET + RFC_HEADER_SIZE + 2 + message->len - 1;
        for (i = 0; i < message->len; i++) {
            *dest-- = *source--;
        }
        message->offset = L2C_OFFSET + RFC_HEADER_SIZE + 2;
    }
    message->offset -= 2;
    data = BT_DATA(message);
    *data++ = RFC_EXTENSION | MUX_COMMAND_BIT(isCommand) | RFC_MUX_TEST;
    *data++ = RFC_EXTENSION | (message->len << 1);
    message->len += 2;
    rfc_send_buf_uih(link, RFC_MUX_PORT, message);
}

void rfc_send_credit(RfcLink* link, u8 id, u8 credits) {
    BT_HDR* message;
    u8* data;
    u8 command = COMMAND_BIT(link->isStarter, TRUE);

    if ((message = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) == NULL) {
        return;
    }
    message->offset = L2C_OFFSET;
    data = BT_DATA(message);
    *data++ = RFC_EXTENSION | command | (id << RFC_ID_SHIFT);
    *data++ = RFC_FRAME_DATA | RFC_POLL;
    *data++ = RFC_EXTENSION | 0;
    *data++ = credits;
    *data = rfc_calc_fcs(2, BT_DATA(message));
    message->len = 5;
    rfc_check_send_cmd(link, message);
}

u8 rfc_parse_data(RfcLink* link, RfcFrame* frame, BT_HDR* message) {
    u8 isIdLast, isSizeLast, check;
    u8* data = BT_DATA(message);
    u8* start = data;
    u16 size;

    if (message->len < RFC_FRAME_SIZE) {
        RFC_LOG(ERROR, LogMsg_1(RFC_TRACE | BT_TRACE_ERROR, "Bad Length1: %d", message->len));
        return RFC_EVENT_BAD_FRAME;
    }

    isIdLast = *data & RFC_EXTENSION;
    frame->isCommand = (*data & RFC_COMMAND_BIT) >> 1;
    frame->port = *data++ >> RFC_ID_SHIFT;
    if (!isIdLast) {
        frame->port += *data++ << 6;
    }
    frame->type = *data & ~RFC_POLL;
    frame->isPoll = (*data++ & RFC_POLL) >> 4;
    isSizeLast = *data & RFC_EXTENSION;
    size = *data++ >> 1;
    if (!isSizeLast) {
        size += *data++ << 7;
    }
    message->len -= 3 + !isIdLast + !isSizeLast + 1;
    message->offset += 3 + !isIdLast + !isSizeLast;

    if (link->flow == RFC_FLOW_CREDITS && frame->type == RFC_FRAME_DATA && frame->port != RFC_MUX_PORT &&
        frame->isPoll == 1) {
        frame->credits = *data++;
        message->len--;
        message->offset++;
    } else {
        frame->credits = 0;
    }
    if (message->len != size) {
        RFC_LOG(ERROR, LogMsg_2(RFC_TRACE | BT_TRACE_ERROR, "Bad Length2 %d %d", message->len, size));
        return RFC_EVENT_BAD_FRAME;
    }
    check = data[size];

    switch (frame->type) {
        case RFC_FRAME_START:
            if (IS_ANSWER(link->isStarter, frame->isCommand) || !frame->isPoll || size ||
                !IS_VALID_PORT(frame->port) || !rfc_check_fcs(RFC_FRAME_SIZE, start, check)) {
                RFC_LOG(ERROR, LogMsg_0(RFC_TRACE | BT_TRACE_ERROR, "Bad SABME"));
                return RFC_EVENT_BAD_FRAME;
            } else {
                return RFC_EVENT_START;
            }
        case RFC_FRAME_ACCEPT:
            if (IS_COMMAND(link->isStarter, frame->isCommand) || !frame->isPoll || size ||
                !IS_VALID_PORT(frame->port) || !rfc_check_fcs(RFC_FRAME_SIZE, start, check)) {
                RFC_LOG(ERROR, LogMsg_0(RFC_TRACE | BT_TRACE_ERROR, "Bad UA"));
                return RFC_EVENT_BAD_FRAME;
            } else {
                return RFC_EVENT_ACCEPT;
            }
        case RFC_FRAME_REJECT:
            if (IS_COMMAND(link->isStarter, frame->isCommand) || size || !IS_VALID_PORT(frame->port) ||
                !rfc_check_fcs(RFC_FRAME_SIZE, start, check)) {
                RFC_LOG(ERROR, LogMsg_0(RFC_TRACE | BT_TRACE_ERROR, "Bad DM"));
                return RFC_EVENT_BAD_FRAME;
            } else {
                return RFC_EVENT_REJECT;
            }
        case RFC_FRAME_DISCONNECT:
            if (IS_ANSWER(link->isStarter, frame->isCommand) || !frame->isPoll || size ||
                !IS_VALID_PORT(frame->port) || !rfc_check_fcs(RFC_FRAME_SIZE, start, check)) {
                RFC_LOG(ERROR, LogMsg_0(RFC_TRACE | BT_TRACE_ERROR, "Bad DISC"));
                return RFC_EVENT_BAD_FRAME;
            } else {
                return RFC_EVENT_DISCONNECT;
            }
        case RFC_FRAME_DATA:
            if (!IS_VALID_PORT(frame->port)) {
                RFC_LOG(ERROR, LogMsg_0(RFC_TRACE | BT_TRACE_ERROR, "Bad UIH - invalid DLCI"));
                return RFC_EVENT_BAD_FRAME;
            } else if (!rfc_check_fcs(2, start, check)) {
                RFC_LOG(ERROR, LogMsg_0(RFC_TRACE | BT_TRACE_ERROR, "Bad UIH - FCS"));
                return RFC_EVENT_BAD_FRAME;
            } else if (IS_ANSWER(link->isStarter, frame->isCommand)) {
                RFC_LOG(ERROR, LogMsg_0(RFC_TRACE | BT_TRACE_ERROR, "Bad UIH - response"));
                return RFC_EVENT_DATA;
            } else {
                return RFC_EVENT_DATA;
            }
    }
    return RFC_EVENT_BAD_FRAME;
}

void rfc_process_mx_message(RfcLink* link, BT_HDR* message) {
    u8* data = BT_DATA(message);
    RfcFrame* frame = &gRfc.frame;
    u16 left = message->len;
    u8 isLast, isCommandBit, size;
    u8 isCommand;

    frame->isLast = *data & RFC_EXTENSION;
    frame->isCommand = (*data & RFC_COMMAND_BIT) >> 1;
    frame->type = *data++ & ~(RFC_COMMAND_BIT | RFC_EXTENSION);
    if (!frame->isLast || !left) {
        RFC_LOG(ERROR, LogMsg_2(RFC_TRACE | BT_TRACE_ERROR, "Illegal MX Frame ea:%d len:%d", frame->isLast, left));
        GKI_freebuf(message);
        return;
    }
    left--;
    isCommand = frame->isCommand;

    isLast = *data & RFC_EXTENSION;
    size = *data++ >> 1;
    left--;
    if (!isLast) {
        size += *data++ << 7;
        left--;
    }
    if (size != left) {
        RFC_LOG(ERROR, LogMsg_0(RFC_TRACE | BT_TRACE_ERROR, "Bad MX frame"));
        GKI_freebuf(message);
        return;
    }

    switch (frame->type) {
        case RFC_MUX_PARAMETERS:
            if (left != RFC_MUX_PARAMETERS_SIZE) {
                break;
            }
            frame->port = *data++ & 0x3F;
            frame->parameters.type = *data & 0xF;
            frame->parameters.layer = *data++ & 0xF0;
            frame->parameters.priority = *data++ & 0x3F;
            frame->parameters.time = *data++;
            frame->parameters.mtu = data[0] + (data[1] << 8);
            data += 2;
            frame->parameters.retries = *data++;
            frame->parameters.credits = *data++ & 7;
            if (!frame->port || !IS_VALID_PORT(frame->port) || frame->parameters.mtu < RFC_MIN_MTU ||
                frame->parameters.mtu > RFC_MAX_MTU) {
                RFC_LOG(ERROR, LogMsg_0(RFC_TRACE | BT_TRACE_ERROR, "Bad PN frame"));
                break;
            }
            GKI_freebuf(message);
            rfc_process_pn(link, isCommand, frame);
            return;
        case RFC_MUX_TEST:
            if (!left) {
                break;
            }
            frame->test.data = data;
            frame->test.size = left;
            message->offset += 2;
            message->len -= 2;
            if (isCommand) {
                rfc_send_test(link, FALSE, message);
            } else {
                rfc_process_test_rsp(link, message);
            }
            return;
        case RFC_MUX_FLOW_ON:
            if (left != RFC_MUX_FLOW_SIZE) {
                break;
            }
            GKI_freebuf(message);
            rfc_process_fcon(link, isCommand);
            return;
        case RFC_MUX_FLOW_OFF:
            if (left != RFC_MUX_FLOW_SIZE) {
                break;
            }
            GKI_freebuf(message);
            rfc_process_fcoff(link, isCommand);
            return;
        case RFC_MUX_SIGNALS:
            isLast = *data & RFC_EXTENSION;
            isCommandBit = (*data & RFC_COMMAND_BIT) >> 1;
            frame->port = *data++ >> RFC_ID_SHIFT;
            if (!isLast || !isCommandBit || !frame->port || !IS_VALID_PORT(frame->port)) {
                RFC_LOG(ERROR, LogMsg_0(RFC_TRACE | BT_TRACE_ERROR, "Bad MSC frame"));
                break;
            }
            frame->signals.signals = *data++;
            if (size == RFC_MUX_SIGNALS_BREAK_SIZE) {
                frame->signals.hasBreak = *data & RFC_SIGNAL_HAS_BREAK;
                frame->signals.breakTime = (*data & 0xF0) >> 4;
            } else {
                frame->signals.hasBreak = FALSE;
                frame->signals.breakTime = 0;
            }
            GKI_freebuf(message);
            rfc_process_msc(link, isCommand, frame);
            return;
        case RFC_MUX_UNKNOWN:
            if (left != RFC_MUX_UNKNOWN_SIZE || !isCommand) {
                break;
            }
            frame->unknown.isLast = *data & RFC_EXTENSION;
            frame->unknown.isCommand = (*data & RFC_COMMAND_BIT) >> 1;
            frame->unknown.type = *data++ >> RFC_ID_SHIFT;
            GKI_freebuf(message);
            rfc_process_nsc(link, frame);
            return;
        case RFC_MUX_SETTINGS:
            if (left != RFC_MUX_SETTINGS_ASK_SIZE && left != RFC_MUX_SETTINGS_SIZE) {
                break;
            }
            isLast = *data & RFC_EXTENSION;
            isCommandBit = (*data & RFC_COMMAND_BIT) >> 1;
            frame->port = *data++ >> RFC_ID_SHIFT;
            if (!isLast || !isCommandBit || !frame->port || !IS_VALID_PORT(frame->port)) {
                RFC_LOG(ERROR, LogMsg_0(RFC_TRACE | BT_TRACE_ERROR, "Bad RPN frame"));
                break;
            }
            frame->settings.isQuestion = left == RFC_MUX_SETTINGS_ASK_SIZE;
            if (!frame->settings.isQuestion) {
                frame->settings.speed = *data++;
                frame->settings.dataBits = (*data >> 0) & 3;
                frame->settings.stopBits = (*data >> 2) & 1;
                frame->settings.parity = (*data >> 3) & 1;
                frame->settings.parityType = (*data++ >> 4) & 3;
                frame->settings.flow = *data++ & 0x3F;
                frame->settings.xon = *data++;
                frame->settings.xoff = *data++;
                frame->settings.mask = (data[0] + (data[1] << 8)) & RFC_SETTING_ALL;
            }
            GKI_freebuf(message);
            rfc_process_rpn(link, isCommand, frame->settings.isQuestion, frame);
            return;
        case RFC_MUX_STATUS:
            if (left != RFC_MUX_STATUS_SIZE) {
                break;
            }
            isLast = *data & RFC_EXTENSION;
            isCommandBit = (*data & RFC_COMMAND_BIT) >> 1;
            frame->port = *data++ >> RFC_ID_SHIFT;
            frame->status.status = *data & ~1;
            if (!isLast || !isCommandBit || !frame->port || !IS_VALID_PORT(frame->port)) {
                RFC_LOG(ERROR, LogMsg_0(RFC_TRACE | BT_TRACE_ERROR, "Bad RPN frame"));
                break;
            }
            GKI_freebuf(message);
            rfc_process_rls(link, isCommand, frame);
            return;
    }

    // A message that is not known
    GKI_freebuf(message);
    if (isCommand) {
        rfc_send_nsc(link);
    }
}
