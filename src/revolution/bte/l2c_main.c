#include "revolution/bte_l2cap_private.h"

#include <string.h>

static void OnCommands(L2cLink* link, u8* data, u16 size);

L2c gL2c;

void l2c_init(void) {
    s16 i;

    memset(&gL2c, 0, sizeof(gL2c));
    for (i = 0; i < L2C_CHANNELS - 1; i++) {
        gL2c.channels[i].next = &gL2c.channels[i + 1];
    }
    gL2c.firstFree = &gL2c.channels[0];
    gL2c.lastFree = &gL2c.channels[L2C_CHANNELS - 1];
    gL2c.wantedRole = L2C_ROLE_MASTER;
    gL2c.idleTimeout = L2C_IDLE_TIMEOUT;
    gL2c.traceLevel = BT_LEVEL_NONE;
}

void l2c_rcv_acl_data(BT_HDR* message) {
    u8* data = BT_DATA(message);
    u16 handle;
    u16 packetSize;
    u8 type;
    L2cLink* link;
    L2cChannel* channel = NULL;
    u16 size;
    u16 id;
    u16 service;

    BT_GET16(data, handle);
    type = L2C_PACKET_TYPE(handle);
    handle = L2C_PACKET_HANDLE(handle);
    if (type != L2C_PACKET_START) {
        L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - expected pkt start, got: %d", type));
        GKI_freebuf(message);
        return;
    }

    if ((link = l2cu_find_lcb_by_handle(handle)) == NULL) {
        u8 command;

        BT_GET16(data, packetSize);
        BT_GET16(data, size);
        BT_GET16(data, id);
        BT_GET8(data, command);

        // The data can arrive before the event of the connection
        if (message->layer_specific == 0 && id == L2C_SIGNAL_CHANNEL &&
            (command == L2C_COMMAND_INFO || command == L2C_COMMAND_CONNECT) && !btm_sec_is_bonding(handle)) {
            L2C_LOG(WARNING, LogMsg_5(L2C_TRACE | BT_TRACE_WARNING,
                "L2CAP - holding ACL for unknown handle:%d ls:%d cid:%d opcode:%d cur count:%d", handle,
                    message->layer_specific, id, command, gL2c.received.count));
            message->layer_specific = 2;
            GKI_enqueue(&gL2c.received, message);
            if (gL2c.received.count == 1) {
                btu_start_timer(&gL2c.receivedTimer, BTU_TIMER_HOLD, 1);
            }
            return;
        }
        GKI_freebuf(message);
        return;
    }

    BT_GET16(data, packetSize);
    message->offset += 4;
    BT_GET16(data, size);
    BT_GET16(data, id);
    if (id > L2C_BROADCAST_CHANNEL) {
        if ((channel = l2cu_find_ccb_by_cid(link, id)) == NULL) {
            L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - unknown CID: %d", id));
            GKI_freebuf(message);
            return;
        }
    }

    if (packetSize >= 4) {
        message->len = packetSize - 4;
        message->offset += 4;
    } else {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - got incorrect hci header"));
        GKI_freebuf(message);
        return;
    }
    if (size != message->len) {
        L2C_LOG(WARNING, LogMsg_2(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - bad length in pkt. Exp: %d  Act: %d",
            size, message->len));
        GKI_freebuf(message);
        return;
    }

    if (id == L2C_SIGNAL_CHANNEL) {
        OnCommands(link, data, size);
        GKI_freebuf(message);
    } else if (id == L2C_BROADCAST_CHANNEL) {
        BT_GET16(data, service);
        message->offset += 2;
        message->len -= 2;
        L2C_LOG(DEBUG, LogMsg_1(L2C_TRACE | BT_TRACE_DEBUG, "GOT CONNECTIONLESS DATA PSM:%d", service));
        GKI_freebuf(message);
    } else if (!channel) {
        GKI_freebuf(message);
    } else {
        l2c_csm_execute(channel, L2C_EVENT_PEER_DATA, message);
    }
}

static void OnCommands(L2cLink* link, u8* data, u16 size) {
    u8* end;
    u8* next;
    u8* optionsEnd;
    u8* options;
    u8 command;
    u8 option;
    u8 optionSize;
    u8 request;
    L2cConnectInfo info;
    L2cConfig config;
    u16 reason;
    u16 mtu;
    u16 localId;
    u16 remoteId;
    u16 type;
    L2cChannel* channel;
    L2cService* service;
    u8 isRejected;
    u16 rejectedSize;
    u16 commandSize;

    next = data;
    end = data + size;
    while (TRUE) {
        if ((data = next) > end - 4) {
            break;
        }

        BT_GET8(data, command);
        BT_GET8(data, request);
        BT_GET16(data, commandSize);
        if ((next = data + commandSize) > end) {
            L2C_LOG(WARNING, LogMsg_3(L2C_TRACE | BT_TRACE_WARNING,
                "Command len bad  pkt_len: %d  cmd_len: %d  code: %d", size, commandSize, command));
            break;
        }

        switch (command) {
        case L2C_COMMAND_REJECT:
            BT_GET16(data, reason);
            if (reason == L2C_REJECT_TOO_BIG) {
                BT_GET16(data, mtu);
                L2C_LOG(WARNING, LogMsg_2(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - MTU rej Handle: %d MTU: %d",
                    link->handle, mtu));
            }
            if (reason == L2C_REJECT_BAD_CHANNEL) {
                BT_GET16(data, remoteId);
                BT_GET16(data, localId);
                L2C_LOG(WARNING, LogMsg_2(L2C_TRACE | BT_TRACE_WARNING,
                    "L2CAP - rej with CID invalid, LCID: %d RCID: %d", localId, remoteId));
                if ((channel = l2cu_find_ccb_by_cid(link, localId)) != NULL && channel->remoteId == remoteId) {
                    l2c_csm_execute(channel, L2C_EVENT_LINK_DISCONNECTED, NULL);
                }
            }
            break;
        case L2C_COMMAND_CONNECT:
            BT_GET16(data, info.service);
            BT_GET16(data, remoteId);
            if ((service = l2cu_find_rcb_by_psm(info.service)) == NULL) {
                L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - rcvd conn req for unknown PSM: %d",
                    info.service));
                l2cu_reject_connection(link, remoteId, request, L2C_CONNECT_NO_SERVICE);
                break;
            }
            if ((channel = l2cu_allocate_ccb(link)) == NULL) {
                L2C_LOG(ERROR, LogMsg_0(L2C_TRACE | BT_TRACE_ERROR, "L2CAP - unable to allocate CCB"));
                l2cu_reject_connection(link, remoteId, request, L2C_CONNECT_NO_RESOURCES);
                break;
            }
            channel->remoteRequest = request;
            channel->service = service;
            channel->remoteId = remoteId;
            l2c_csm_execute(channel, L2C_EVENT_PEER_CONNECT, &info);
            break;
        case L2C_COMMAND_CONNECT_ANSWER:
            BT_GET16(data, info.remoteId);
            BT_GET16(data, localId);
            BT_GET16(data, info.result);
            BT_GET16(data, info.resultStatus);
            if ((channel = l2cu_find_ccb_by_cid(link, localId)) == NULL) {
                L2C_LOG(WARNING, LogMsg_2(L2C_TRACE | BT_TRACE_WARNING,
                    "L2CAP - no CCB for conn rsp, LCID: %d RCID: %d", localId, info.remoteId));
                break;
            }
            if (channel->localRequest != request) {
                L2C_LOG(WARNING, LogMsg_2(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - con rsp - bad ID. Exp: %d Got: %d",
                    channel->localRequest, request));
                break;
            }
            if (info.result == L2C_CONNECT_OK) {
                l2c_csm_execute(channel, L2C_EVENT_PEER_CONNECTED, &info);
            } else if (info.result == L2C_CONNECT_PENDING) {
                l2c_csm_execute(channel, L2C_EVENT_PEER_PENDING, &info);
            } else {
                l2c_csm_execute(channel, L2C_EVENT_PEER_REJECTED, &info);
            }
            break;
        case L2C_COMMAND_CONFIG:
            optionsEnd = data + commandSize;
            isRejected = FALSE;
            rejectedSize = 0;
            BT_GET16(data, localId);
            BT_GET16(data, config.flags);
            options = data;
            config.hasFlushTimeout = config.hasMtu = config.hasFlow = config.hasRetransmit = FALSE;
            while (data < optionsEnd) {
                BT_GET8(data, option);
                BT_GET8(data, optionSize);
                switch (option & 0x7F) {
                case L2C_OPTION_MTU:
                    config.hasMtu = TRUE;
                    BT_GET16(data, config.mtu);
                    break;
                case L2C_OPTION_FLUSH_TIMEOUT:
                    config.hasFlushTimeout = TRUE;
                    BT_GET16(data, config.flushTimeout);
                    break;
                case L2C_OPTION_FLOW:
                    config.hasFlow = TRUE;
                    BT_GET8(data, config.flow.flags);
                    BT_GET8(data, config.flow.type);
                    BT_GET32(data, config.flow.tokenRate);
                    BT_GET32(data, config.flow.bucketSize);
                    BT_GET32(data, config.flow.peakBandwidth);
                    BT_GET32(data, config.flow.latency);
                    BT_GET32(data, config.flow.delayVariation);
                    break;
                case L2C_OPTION_RETRANSMIT:
                    config.hasRetransmit = TRUE;
                    BT_GET8(data, config.retransmit.mode);
                    BT_GET8(data, config.retransmit.window);
                    BT_GET8(data, config.retransmit.maxCount);
                    BT_GET16(data, config.retransmit.timeout);
                    BT_GET16(data, config.retransmit.monitorTimeout);
                    BT_GET16(data, config.retransmit.packetSize);
                    break;
                default:
                    // The high bit says that it can be ignored
                    if (optionSize + 2 <= commandSize) {
                        data += optionSize;
                        if (!(option & 0x80)) {
                            rejectedSize += optionSize + 2;
                            isRejected = TRUE;
                        }
                    } else {
                        data = optionsEnd;
                    }
                    break;
                }
            }

            if ((channel = l2cu_find_ccb_by_cid(link, localId)) != NULL) {
                channel->remoteRequest = request;
                if (isRejected) {
                    l2cu_send_peer_config_rej(channel, options, (u16)(commandSize - 4), rejectedSize);
                } else {
                    l2c_csm_execute(channel, L2C_EVENT_PEER_CONFIG, &config);
                }
            } else {
                l2cu_send_peer_cmd_reject(link, L2C_REJECT_BAD_CHANNEL, request, 0, 0);
            }
            break;
        case L2C_COMMAND_CONFIG_ANSWER:
            optionsEnd = data + commandSize;
            BT_GET16(data, localId);
            BT_GET16(data, config.flags);
            BT_GET16(data, config.result);
            config.hasFlushTimeout = config.hasMtu = config.hasFlow = FALSE;
            config.hasRetransmit = FALSE;
            while (data < optionsEnd) {
                BT_GET8(data, option);
                BT_GET8(data, optionSize);
                switch (option & 0x7F) {
                case L2C_OPTION_MTU:
                    config.hasMtu = TRUE;
                    BT_GET16(data, config.mtu);
                    break;
                case L2C_OPTION_FLUSH_TIMEOUT:
                    config.hasFlushTimeout = TRUE;
                    BT_GET16(data, config.flushTimeout);
                    break;
                case L2C_OPTION_FLOW:
                    config.hasFlow = TRUE;
                    BT_GET8(data, config.flow.flags);
                    BT_GET8(data, config.flow.type);
                    BT_GET32(data, config.flow.tokenRate);
                    BT_GET32(data, config.flow.bucketSize);
                    BT_GET32(data, config.flow.peakBandwidth);
                    BT_GET32(data, config.flow.latency);
                    BT_GET32(data, config.flow.delayVariation);
                    break;
                case L2C_OPTION_RETRANSMIT:
                    config.hasRetransmit = TRUE;
                    BT_GET8(data, config.retransmit.mode);
                    BT_GET8(data, config.retransmit.window);
                    BT_GET8(data, config.retransmit.maxCount);
                    BT_GET16(data, config.retransmit.timeout);
                    BT_GET16(data, config.retransmit.monitorTimeout);
                    BT_GET16(data, config.retransmit.packetSize);
                    break;
                }
            }

            if ((channel = l2cu_find_ccb_by_cid(link, localId)) != NULL) {
                if (channel->localRequest != request) {
                    L2C_LOG(WARNING, LogMsg_2(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - cfg rsp - bad ID. Exp: %d Got: %d",
                        channel->localRequest, request));
                    break;
                }
                if (config.result == L2C_CONFIG_OK) {
                    l2c_csm_execute(channel, L2C_EVENT_PEER_CONFIGURED, &config);
                } else {
                    l2c_csm_execute(channel, L2C_EVENT_PEER_CONFIG_REJECTED, &config);
                }
            } else {
                L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - rcvd cfg rsp for unknown CID: %d",
                    localId));
            }
            break;
        case L2C_COMMAND_DISCONNECT:
            BT_GET16(data, localId);
            BT_GET16(data, remoteId);
            if ((channel = l2cu_find_ccb_by_cid(link, localId)) != NULL) {
                if (channel->remoteId == remoteId) {
                    channel->remoteRequest = request;
                    l2c_csm_execute(channel, L2C_EVENT_PEER_DISCONNECT, &info);
                }
            } else {
                l2cu_send_peer_disc_rsp(link, request, localId, remoteId);
            }
            break;
        case L2C_COMMAND_DISCONNECT_ANSWER:
            BT_GET16(data, remoteId);
            BT_GET16(data, localId);
            if ((channel = l2cu_find_ccb_by_cid(link, localId)) != NULL) {
                if (channel->remoteId == remoteId && channel->localRequest == request) {
                    l2c_csm_execute(channel, L2C_EVENT_PEER_DISCONNECTED, &info);
                }
            }
            break;
        case L2C_COMMAND_ECHO:
            if (commandSize < gBtu.aclPacketSize - 12) {
                l2cu_send_peer_echo_rsp(link, request, data, commandSize);
            } else {
                l2cu_send_peer_echo_rsp(link, request, NULL, 0);
            }
            break;
        case L2C_COMMAND_ECHO_ANSWER:
            if (link->echoCallback) {
                L2cEchoCallback callback = link->echoCallback;

                link->echoCallback = NULL;
                (*callback)(L2C_ECHO_OK);
            }
            break;
        case L2C_COMMAND_INFO:
            BT_GET16(data, type);
            l2cu_send_peer_info_rsp(link, request, type);
            break;
        case L2C_COMMAND_INFO_ANSWER:
            break;
        default:
            L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - bad cmd code: %d", command));
            l2cu_send_peer_cmd_reject(link, L2C_REJECT_UNKNOWN, request, 0, 0);
            return;
        }
    }
}

void l2c_process_compress_setup_timeout(BtTimer* timer) {}

void l2c_process_timeout(BtTimer* timer) {
    switch (timer->event) {
    case BTU_TIMER_LINK:
        l2c_link_timeout((L2cLink*)timer->param);
        break;
    case BTU_TIMER_CHANNEL:
        l2c_csm_execute((L2cChannel*)timer->param, L2C_EVENT_TIMEOUT, NULL);
        break;
    case BTU_TIMER_HOLD:
        l2c_process_held_packets(TRUE);
        break;
    case BTU_TIMER_COMPRESS:
        l2c_process_compress_setup_timeout(timer);
        break;
    }
}

// The data of links that were not known
void l2c_process_held_packets(u8 isTimeout) {
    BT_HDR* message;
    BT_HDR* next;
    BtQueue* queue = &gL2c.received;

    if (!queue->count) {
        return;
    }

    if (!isTimeout) {
        btu_stop_timer(&gL2c.receivedTimer);
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP HOLD CONTINUE"));
    } else {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP HOLD TIMEOUT"));
    }

    for (message = GKI_getfirst(queue); message; message = next) {
        next = GKI_getnext(message);
        if (!isTimeout || !message->layer_specific || !--message->layer_specific) {
            GKI_remove_from_queue(queue, message);
            message->layer_specific = 0xFFFF;
            l2c_rcv_acl_data(message);
        }
    }

    if (queue->count) {
        btu_start_timer(&gL2c.receivedTimer, BTU_TIMER_HOLD, 1);
    }
}
