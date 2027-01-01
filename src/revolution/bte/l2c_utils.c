#include "revolution/bte_l2cap_private.h"

#include <string.h>

#define COMMAND_BUFFER_SIZE 660
#define HEADERS_SIZE 12 // Of the controller, of the channel and of the command

#define COMMAND_DATA(message) ((u8*)(message + 1) + HEADERS_SIZE)

#define CAN_SWITCH_ROLE(features) ((features)[0] & 0x20)

#define PACKETS_SMALL 0x18

L2cLink* l2cu_allocate_lcb(BD_ADDR address) {
    int i;
    L2cLink* link = gL2c.links;

    for (i = 0; i < L2C_LINKS; i++, link++) {
        if (link->isUsed) {
            continue;
        }

        memset(link, 0, sizeof(*link));
        link->isUsed = TRUE;
        memcpy(link->address, address, BD_ADDR_LEN);
        link->state = L2C_LINK_DISCONNECTED;
        link->handle = L2C_BAD_HANDLE;
        link->partial = NULL;
        link->flushTimeout = L2C_NO_TIMEOUT;
        link->timer.param = (u32)link;
        link->notAcked = 0;
        link->idleTimeout = gL2c.idleTimeout;
        link->request = 0;
        gL2c.linkCount++;
        l2c_link_adjust_allocation();
        return link;
    }
    return NULL;
}

void l2cu_release_lcb(L2cLink* link) {
    L2cChannel* channel;

    link->isUsed = FALSE;
    btu_stop_timer(&link->timer);
    if (link->partial) {
        GKI_freebuf(link->partial);
        link->partial = NULL;
    }

    btm_remove_sco_links(link->address);
    for (channel = link->firstChannel; channel; channel = link->firstChannel) {
        l2cu_release_ccb(channel);
    }
    if (link->state == L2C_LINK_CONNECTED || link->state == L2C_LINK_DISCONNECTING) {
        btm_acl_removed(link->address);
    }
    while (link->sending.first) {
        GKI_freebuf(GKI_dequeue(&link->sending));
    }

    if (gL2c.linkCount >= 1) {
        gL2c.linkCount--;
    }
    gL2c.controllerWindow += link->notAcked;
    l2c_link_adjust_allocation();
    if (link->echoCallback) {
        L2cEchoCallback callback = link->echoCallback;

        link->echoCallback = NULL;
        (*callback)(L2C_ECHO_NO_LINK);
    }
}

L2cLink* l2cu_find_lcb_by_bd_addr(BD_ADDR address) {
    int i;
    L2cLink* link = gL2c.links;

    for (i = 0; i < L2C_LINKS; i++, link++) {
        if (link->isUsed && memcmp(link->address, address, BD_ADDR_LEN) == 0) {
            return link;
        }
    }
    return NULL;
}

L2cLink* l2cu_find_lcb_by_handle(u16 handle) {
    int i;
    L2cLink* link = gL2c.links;

    for (i = 0; i < L2C_LINKS; i++, link++) {
        if (link->isUsed && link->handle == handle) {
            return link;
        }
    }
    return NULL;
}

u8 l2cu_get_conn_role(L2cLink* link) {
    return gL2c.wantedRole;
}

BT_HDR* l2cu_build_header(u16 handle, u16 size, u8 command, u8 request) {
    BT_HDR* message;
    u8* data;

    if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) == NULL) {
        return NULL;
    }

    message->offset = 0;
    message->len = size + HEADERS_SIZE;
    data = (u8*)(message + 1);
    BT_PUT16(data, L2C_PACKET_START << 12 | handle);
    BT_PUT16(data, size + 8);
    BT_PUT16(data, size + 4);
    BT_PUT16(data, L2C_SIGNAL_CHANNEL);
    BT_PUT8(data, command);
    BT_PUT8(data, request);
    BT_PUT16(data, size);
    return message;
}

void l2cu_send_peer_cmd_reject(L2cLink* link, u16 reason, u8 request, u16 a, u16 b) {
    u16 size;
    BT_HDR* message;
    u8* data;

    if (reason == L2C_REJECT_TOO_BIG) {
        size = 2;
    } else if (reason == L2C_REJECT_BAD_CHANNEL) {
        size = 4;
    } else {
        size = 0;
    }

    if ((message = l2cu_build_header(link->handle, (u16)(2 + size), L2C_COMMAND_REJECT, request)) == NULL) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no buffer cmd_rej"));
        return;
    }

    data = COMMAND_DATA(message);
    BT_PUT16(data, reason);
    if (size >= 2) {
        BT_PUT16(data, a);
    }
    if (size >= 4) {
        BT_PUT16(data, b);
    }
    l2c_link_check_send_pkts(link, NULL, message);
}

void l2cu_send_peer_connect_req(L2cChannel* channel) {
    BT_HDR* message;
    u8* data;

    channel->localRequest = ++channel->link->request;
    if ((message = l2cu_build_header(channel->link->handle, 4, L2C_COMMAND_CONNECT, channel->localRequest)) == NULL) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no buffer for conn_req"));
        return;
    }

    data = COMMAND_DATA(message);
    BT_PUT16(data, channel->service->service);
    BT_PUT16(data, channel->localId);
    l2c_link_check_send_pkts(channel->link, NULL, message);
}

void l2cu_send_peer_connect_rsp(L2cChannel* channel, u16 result, u16 status) {
    BT_HDR* message;
    u8* data;

    if ((message = l2cu_build_header(channel->link->handle, 8, L2C_COMMAND_CONNECT_ANSWER,
                                     channel->remoteRequest)) == NULL) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no buffer for conn_req"));
        return;
    }

    data = COMMAND_DATA(message);
    BT_PUT16(data, channel->localId);
    BT_PUT16(data, channel->remoteId);
    BT_PUT16(data, result);
    BT_PUT16(data, status);
    l2c_link_check_send_pkts(channel->link, NULL, message);
}

void l2cu_reject_connection(L2cLink* link, u16 remoteId, u8 request, u16 result) {
    BT_HDR* message;
    u8* data;

    if ((message = l2cu_build_header(link->handle, 8, L2C_COMMAND_CONNECT_ANSWER, request)) == NULL) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no buffer for conn_req"));
        return;
    }

    data = COMMAND_DATA(message);
    BT_PUT16(data, 0);
    BT_PUT16(data, remoteId);
    BT_PUT16(data, result);
    BT_PUT16(data, 0);
    l2c_link_check_send_pkts(link, NULL, message);
}

void l2cu_send_peer_config_req(L2cChannel* channel, L2cConfig* config) {
    BT_HDR* message;
    u16 size = 0;
    u8* data;

    channel->localRequest = ++channel->link->request;
    if (config->hasMtu) {
        size += 2 + 2;
    }
    if (config->hasFlushTimeout) {
        size += 2 + 2;
    }
    if (config->hasFlow) {
        size += 22 + 2;
    }
    if (config->hasRetransmit) {
        size += 9 + 2;
    }
    if ((message = l2cu_build_header(channel->link->handle, 4 + size, L2C_COMMAND_CONFIG,
                                     channel->localRequest)) == NULL) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no buffer for conn_req"));
        return;
    }

    data = COMMAND_DATA(message);
    BT_PUT16(data, channel->remoteId);
    BT_PUT16(data, 0);
    if (config->hasMtu) {
        BT_PUT8(data, L2C_OPTION_MTU);
        BT_PUT8(data, 2);
        BT_PUT16(data, config->mtu);
    }
    if (config->hasFlushTimeout) {
        BT_PUT8(data, L2C_OPTION_FLUSH_TIMEOUT);
        BT_PUT8(data, 2);
        BT_PUT16(data, config->flushTimeout);
    }
    if (config->hasFlow) {
        BT_PUT8(data, L2C_OPTION_FLOW);
        BT_PUT8(data, 22);
        BT_PUT8(data, config->flow.flags);
        BT_PUT8(data, config->flow.type);
        BT_PUT32(data, config->flow.tokenRate);
        BT_PUT32(data, config->flow.bucketSize);
        BT_PUT32(data, config->flow.peakBandwidth);
        BT_PUT32(data, config->flow.latency);
        BT_PUT32(data, config->flow.delayVariation);
    }
    if (config->hasRetransmit) {
        BT_PUT8(data, L2C_OPTION_RETRANSMIT);
        BT_PUT8(data, 9);
        BT_PUT8(data, config->retransmit.mode);
        BT_PUT8(data, config->retransmit.window);
        BT_PUT8(data, config->retransmit.maxCount);
        BT_PUT16(data, config->retransmit.timeout);
        BT_PUT16(data, config->retransmit.monitorTimeout);
        BT_PUT16(data, config->retransmit.packetSize);
    }
    l2c_link_check_send_pkts(channel->link, NULL, message);
}

void l2cu_send_peer_config_rsp(L2cChannel* channel, L2cConfig* config) {
    BT_HDR* message;
    u16 size = 0;
    u8* data;

    if (config->hasMtu) {
        size += 2 + 2;
    }
    if (config->hasFlushTimeout) {
        size += 2 + 2;
    }
    if (config->hasFlow) {
        size += 22 + 2;
    }
    if (config->hasRetransmit) {
        size += 9 + 2;
    }
    if ((message = l2cu_build_header(channel->link->handle, 6 + size, L2C_COMMAND_CONFIG_ANSWER,
                                     channel->remoteRequest)) == NULL) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no buffer for conn_req"));
        return;
    }

    data = COMMAND_DATA(message);
    BT_PUT16(data, channel->remoteId);
    BT_PUT16(data, 0);
    BT_PUT16(data, config->result);
    if (config->hasMtu) {
        BT_PUT8(data, L2C_OPTION_MTU);
        BT_PUT8(data, 2);
        BT_PUT16(data, config->mtu);
    }
    if (config->hasFlushTimeout) {
        BT_PUT8(data, L2C_OPTION_FLUSH_TIMEOUT);
        BT_PUT8(data, 2);
        BT_PUT16(data, config->flushTimeout);
    }
    if (config->hasFlow) {
        BT_PUT8(data, L2C_OPTION_FLOW);
        BT_PUT8(data, 22);
        BT_PUT8(data, config->flow.flags);
        BT_PUT8(data, config->flow.type);
        BT_PUT32(data, config->flow.tokenRate);
        BT_PUT32(data, config->flow.bucketSize);
        BT_PUT32(data, config->flow.peakBandwidth);
        BT_PUT32(data, config->flow.latency);
        BT_PUT32(data, config->flow.delayVariation);
    }
    if (config->hasRetransmit) {
        BT_PUT8(data, L2C_OPTION_RETRANSMIT);
        BT_PUT8(data, 9);
        BT_PUT8(data, config->retransmit.mode);
        BT_PUT8(data, config->retransmit.window);
        BT_PUT8(data, config->retransmit.maxCount);
        BT_PUT16(data, config->retransmit.timeout);
        BT_PUT16(data, config->retransmit.monitorTimeout);
        BT_PUT16(data, config->retransmit.packetSize);
    }
    l2c_link_check_send_pkts(channel->link, NULL, message);
}

// Gives back the options that are not known
void l2cu_send_peer_config_rej(L2cChannel* channel, u8* options, u16 size, u16 rejectedSize) {
    BT_HDR* message = GKI_getpoolbuf(GKI_POOL_COMMAND);
    u16 total;
    u16 optionSize;
    u8* data;
    u8* sizeField;
    u8* end;
    u8 option;

    if (!message) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no buffer for cfg_rej"));
        return;
    }

    message->offset = 0;
    data = (u8*)(message + 1);
    BT_PUT16(data, L2C_PACKET_START << 12 | channel->link->handle);
    sizeField = data;
    data += 2;
    BT_PUT16(data, 4 + 6 + rejectedSize);
    BT_PUT16(data, L2C_SIGNAL_CHANNEL);
    BT_PUT8(data, L2C_COMMAND_CONFIG_ANSWER);
    BT_PUT8(data, channel->remoteRequest);
    BT_PUT16(data, 6 + rejectedSize);
    BT_PUT16(data, channel->remoteId);
    BT_PUT16(data, 0);
    BT_PUT16(data, L2C_CONFIG_UNKNOWN_OPTION);

    end = options + size;
    while (options < end) {
        option = options[0];
        optionSize = options[1];
        switch (option & 0x7F) {
        case L2C_OPTION_MTU:
        case L2C_OPTION_FLUSH_TIMEOUT:
        case L2C_OPTION_FLOW:
            options += optionSize + 2;
            break;
        default:
            if (optionSize + 2 <= size) {
                if (!(option & 0x80)) {
                    memcpy(data, options, optionSize + 2);
                    data += optionSize + 2;
                }
                options += optionSize + 2;
            } else {
                options = end;
            }
            break;
        }
    }

    total = data - sizeField - 2;
    BT_PUT16(sizeField, total);
    message->len = total + 4;
    l2c_link_check_send_pkts(channel->link, channel, message);
}

void l2cu_send_peer_disc_req(L2cChannel* channel) {
    BT_HDR* message;
    u8* data;

    channel->localRequest = ++channel->link->request;
    if ((message = l2cu_build_header(channel->link->handle, 4, L2C_COMMAND_DISCONNECT,
                                     channel->localRequest)) == NULL) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no buffer for conn_req"));
        return;
    }

    data = COMMAND_DATA(message);
    BT_PUT16(data, channel->remoteId);
    BT_PUT16(data, channel->localId);
    message->layer_specific = 0;
    GKI_enqueue(&channel->link->sending, message);
    l2c_link_check_send_pkts(channel->link, NULL, NULL);
}

void l2cu_send_peer_disc_rsp(L2cLink* link, u8 request, u16 localId, u16 remoteId) {
    BT_HDR* message;
    u8* data;

    if ((message = l2cu_build_header(link->handle, 4, L2C_COMMAND_DISCONNECT_ANSWER, request)) == NULL) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no buffer for conn_req"));
        return;
    }

    data = COMMAND_DATA(message);
    BT_PUT16(data, localId);
    BT_PUT16(data, remoteId);
    message->layer_specific = 0;
    GKI_enqueue(&link->sending, message);
    l2c_link_check_send_pkts(link, NULL, NULL);
}

void l2cu_send_peer_echo_req(L2cLink* link, u8* bytes, u16 size) {
    BT_HDR* message;
    u8* data;

    if ((message = l2cu_build_header(link->handle, size, L2C_COMMAND_ECHO, ++link->request)) == NULL) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no buffer for echo_req"));
        return;
    }

    data = COMMAND_DATA(message);
    if (size) {
        BT_PUT_ARRAY(data, bytes, size);
    }
    l2c_link_check_send_pkts(link, NULL, message);
}

void l2cu_send_peer_echo_rsp(L2cLink* link, u8 request, u8* bytes, u16 size) {
    BT_HDR* message;
    u8* data;
    u16 maxSize;

    maxSize = (COMMAND_BUFFER_SIZE > gBtu.aclPacketSize) ? gBtu.aclDataSize : COMMAND_BUFFER_SIZE;
    maxSize -= (u16)HEADERS_SIZE;
    if (size > maxSize) {
        size = 0;
    }

    if ((message = l2cu_build_header(link->handle, size, L2C_COMMAND_ECHO_ANSWER, request)) == NULL) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no buffer for conn_req"));
        return;
    }

    data = COMMAND_DATA(message);
    if (size) {
        BT_PUT_ARRAY(data, bytes, size);
    }
    l2c_link_check_send_pkts(link, NULL, message);
}

void l2cu_send_peer_info_req(L2cLink* link, u16 type) {
    BT_HDR* message;
    u8* data;

    if ((message = l2cu_build_header(link->handle, 2, L2C_COMMAND_INFO, ++link->request)) == NULL) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no buffer for conn_req"));
        return;
    }

    data = COMMAND_DATA(message);
    BT_PUT16(data, type);
    l2c_link_check_send_pkts(link, NULL, message);
}

void l2cu_send_peer_info_rsp(L2cLink* link, u8 request, u16 type) {
    BT_HDR* message;
    u8* data;
    u16 size = 4;

    if ((message = l2cu_build_header(link->handle, size, L2C_COMMAND_INFO_ANSWER, request)) == NULL) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no buffer for conn_req"));
        return;
    }

    data = COMMAND_DATA(message);
    BT_PUT16(data, type);
    BT_PUT16(data, 1);
    l2c_link_check_send_pkts(link, NULL, message);
}

L2cChannel* l2cu_allocate_ccb(L2cLink* link) {
    L2cChannel* channel;

    if (!gL2c.firstFree) {
        return NULL;
    }

    channel = gL2c.firstFree;
    gL2c.firstFree = channel->next;
    channel->isUsed = TRUE;
    channel->localId = L2C_FIRST_CHANNEL + (u16)(channel - gL2c.channels);
    channel->link = link;
    if (!link->firstChannel) {
        link->firstChannel = link->lastChannel = channel;
        channel->next = NULL;
        channel->prev = NULL;
    } else {
        channel->next = NULL;
        channel->prev = link->lastChannel;
        link->lastChannel->next = channel;
        link->lastChannel = channel;
    }

    channel->flushTimeout = L2C_NO_TIMEOUT;
    channel->receiveMtu = channel->sendMtu = L2C_DEFAULT_MTU;
    channel->receiveFlow.type = channel->sendFlow.type = L2C_FLOW_BEST_EFFORT;
    channel->receiveFlow.tokenRate = channel->sendFlow.tokenRate = 0;
    channel->receiveFlow.bucketSize = channel->sendFlow.bucketSize = 0;
    channel->receiveFlow.peakBandwidth = channel->sendFlow.peakBandwidth = 0;
    channel->receiveFlow.latency = channel->sendFlow.latency = 0xFFFFFFFF;
    channel->receiveFlow.delayVariation = channel->sendFlow.delayVariation = 0xFFFFFFFF;
    channel->configDone = 0;
    channel->state = L2C_CHANNEL_CLOSED;
    channel->flags = TRUE;
    channel->timer.param = (u32)channel;
    return channel;
}

// The last channel of a link starts the time for the link to end
void l2cu_release_ccb(L2cChannel* channel) {
    L2cLink* link = channel->link;
    u16 timeout;
    u8 result;
    BT_HDR* message;

    if (!channel->isUsed) {
        return;
    }

    channel->isUsed = FALSE;
    btu_stop_timer(&channel->timer);
    while (channel->held.first) {
        message = GKI_dequeue(&channel->held);
        GKI_freebuf(message);
    }

    channel->link = NULL;
    if (link->firstChannel == channel) {
        link->firstChannel = channel->next;
        if (link->firstChannel) {
            link->firstChannel->prev = NULL;
        }
    } else if (link->lastChannel == channel) {
        link->lastChannel = channel->prev;
        link->lastChannel->next = NULL;
    } else {
        channel->prev->next = channel->next;
        channel->next->prev = channel->prev;
    }

    if (!gL2c.firstFree) {
        gL2c.firstFree = channel;
        gL2c.lastFree = channel;
        channel->next = NULL;
        channel->prev = NULL;
    } else {
        channel->next = NULL;
        channel->prev = gL2c.lastFree;
        gL2c.lastFree->next = channel;
        gL2c.lastFree = channel;
    }

    if (!link->isUsed) {
        return;
    }
    if (link->state != L2C_LINK_CONNECTED) {
        return;
    }
    if (link->firstChannel) {
        return;
    }

    if (!link->idleTimeout) {
        result = btm_sec_disconnect(link->handle, HCI_ERROR_USER_ENDED);
        if (result == BTM_STARTED) {
            link->state = L2C_LINK_DISCONNECTING;
            timeout = L2C_DISCONNECT_TIME;
        } else if (result == BTM_OK) {
            link->state = L2C_LINK_DISCONNECTING;
            timeout = L2C_NO_TIMEOUT;
        } else {
            timeout = 1;
        }
    } else {
        timeout = link->idleTimeout;
    }
    if (timeout != L2C_NO_TIMEOUT) {
        btu_start_timer(&link->timer, BTU_TIMER_LINK, timeout);
    }
}

// The link can be NULL
L2cChannel* l2cu_find_ccb_by_cid(L2cLink* link, u16 id) {
    L2cChannel* channel = NULL;

    if (id >= L2C_FIRST_CHANNEL) {
        id -= L2C_FIRST_CHANNEL;
        channel = gL2c.channels + id;
        if (!channel->isUsed) {
            channel = NULL;
        } else if (link && link != channel->link) {
            channel = NULL;
        }
    }
    return channel;
}

L2cChannel* l2cu_find_ccb_by_remote_cid(L2cLink* link, u16 remoteId) {
    L2cChannel* channel;

    if (!link) {
        return NULL;
    }

    for (channel = link->firstChannel; channel; channel = channel->next) {
        if (channel->isUsed && channel->remoteId == remoteId) {
            return channel;
        }
    }
    return NULL;
}

L2cService* l2cu_allocate_rcb(u16 id) {
    L2cService* service = gL2c.services;
    u16 i;

    for (i = 0; i < L2C_SERVICES; i++, service++) {
        if (!service->isUsed) {
            service->isUsed = TRUE;
            service->service = id;
            return service;
        }
    }
    return NULL;
}

void l2cu_release_rcb(L2cService* service) {
    service->isUsed = FALSE;
    service->service = 0;
}

L2cService* l2cu_find_rcb_by_psm(u16 id) {
    L2cService* service = gL2c.services;
    u16 i;

    for (i = 0; i < L2C_SERVICES; i++, service++) {
        if (service->isUsed && service->service == id) {
            return service;
        }
    }
    return NULL;
}

// What is not accepted stays in the configuration, with a value that would be
u8 l2cu_process_peer_cfg_req(L2cChannel* channel, L2cConfig* config) {
    u8 isMtuOk = TRUE;
    u8 isFlowOk = TRUE;
    u8 isFlushTimeoutOk = TRUE;
    u8 isRetransmitOk = TRUE;
    u8 isOk;

    if (config->hasMtu) {
        if (config->mtu >= L2C_MIN_MTU) {
            channel->sendMtu = config->mtu;
            if (channel->sendMtu > L2C_MAX_MTU) {
                channel->sendMtu = config->mtu = L2C_MAX_MTU;
            }
        } else {
            config->mtu = L2C_MIN_MTU;
            isMtuOk = FALSE;
        }
    }
    if (config->hasFlushTimeout) {
        if (!config->flushTimeout) {
            config->flushTimeout = L2C_NO_TIMEOUT;
            isFlushTimeoutOk = FALSE;
        }
    }
    if (config->hasFlow) {
        if (config->flow.type <= L2C_FLOW_GUARANTEED) {
            channel->receiveFlow = config->flow;
        } else {
            config->flow.type = L2C_FLOW_BEST_EFFORT;
            isFlowOk = FALSE;
        }
    }

    isOk = isMtuOk && isFlushTimeoutOk && isFlowOk && isRetransmitOk;
    if (!isOk) {
        config->result = L2C_CONFIG_UNACCEPTABLE;
        if (isMtuOk) {
            config->hasMtu = FALSE;
        }
        if (isFlushTimeoutOk) {
            config->hasFlushTimeout = FALSE;
        }
        if (isFlowOk) {
            config->hasFlow = FALSE;
        }
        if (isRetransmitOk) {
            config->hasRetransmit = FALSE;
        }
    }
    return isOk;
}

void l2cu_process_peer_cfg_rsp(L2cChannel* channel, L2cConfig* config) {
    if (config->hasFlow) {
        channel->sendFlow = config->flow;
    }
}

void l2cu_process_our_cfg_req(L2cChannel* channel, L2cConfig* config) {
    L2cLink* link;
    u16 timeout;
    void* message;

    if (config->hasMtu) {
        channel->receiveMtu = config->mtu;
        if (channel->receiveMtu > L2C_MAX_MTU) {
            channel->receiveMtu = config->mtu = L2C_MAX_MTU;
        }
    }
    if (config->hasFlow) {
        channel->sendFlow = config->flow;
    }
    if (config->hasFlushTimeout) {
        if (!config->flushTimeout) {
            return;
        }

        channel->flushTimeout = config->flushTimeout;
        link = channel->link;
        if (config->flushTimeout < link->flushTimeout) {
            link->flushTimeout = config->flushTimeout;
            if (config->flushTimeout <= 0x4FF) {
                timeout = (config->flushTimeout * 8 + 3) / 5; // In slots of 0.625 ms
                message = GKI_getpoolbuf(GKI_POOL_COMMAND);
                if (message) {
                    btsnd_hcic_write_auto_flush_tout(message, link->handle, timeout);
                }
            }
        }
    }
}

void l2cu_process_our_cfg_rsp(L2cChannel* channel, L2cConfig* config) {
    if (config->hasFlow) {
        channel->receiveFlow = config->flow;
    }
}

void l2cu_device_reset(void) {
    int i;
    L2cLink* link = gL2c.links;

    for (i = 0; i < L2C_LINKS; i++, link++) {
        if (link->isUsed && link->handle != L2C_BAD_HANDLE) {
            l2c_link_hci_disc_comp(link->handle, -1);
        }
    }
}

// To have more than one link we have to be the master of all
u8 l2cu_create_conn(L2cLink* link) {
    int i;
    L2cLink* other = gL2c.links;
    u8 isVoiceActive;

    link->state = L2C_LINK_CONNECTING;
    for (i = 0, other = gL2c.links; i < L2C_LINKS; i++, other++) {
        if (other == link) {
            continue;
        }

        if (other->isUsed && other->role == L2C_ROLE_SLAVE) {
            isVoiceActive = btm_is_sco_active_by_bdaddr(other->address);
            L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API,
                "l2cu_create_conn - btm_is_sco_active_by_bdaddr() is_sco_active = %s",
                    (u32)((isVoiceActive == TRUE) ? "TRUE" : "FALSE")));
            if (isVoiceActive == TRUE) {
                continue;
            }

            if (CAN_SWITCH_ROLE(gBtm.controller.features)) {
                link->state = L2C_LINK_WAIT_SWITCH;
                link->role = L2C_ROLE_MASTER;
                BTM_SwitchRole(other->address, L2C_ROLE_MASTER, NULL);
                btu_start_timer(&link->timer, BTU_TIMER_LINK, L2C_SWITCH_TIMEOUT);
                return TRUE;
            }
        }
    }
    return l2cu_create_conn_after_switch(link);
}

u8 l2cu_create_conn_after_switch(L2cLink* link) {
    u8 canSwitch = TRUE;
    BtmInquiryInfo* info;
    u8 repetitionMode;
    u8 scanMode;
    u16 clockOffset;
    u8* features = BTM_ReadLocalFeatures();

    if (CAN_SWITCH_ROLE(features)) {
        canSwitch = TRUE;
    } else {
        canSwitch = FALSE;
    }

    link->state = L2C_LINK_CONNECTING;
    if ((info = BTM_InqDbRead(link->address)) != NULL) {
        repetitionMode = info->result.repetitionMode;
        scanMode = info->result.scanMode;
        clockOffset = 0x8000 | info->result.clockOffset;
    } else {
        repetitionMode = 1;
        scanMode = 0;
        clockOffset = 0;
    }

    if (!btsnd_hcic_create_conn(link->address, PACKETS_SMALL, repetitionMode, scanMode, clockOffset, canSwitch)) {
        L2C_LOG(ERROR, LogMsg_0(L2C_TRACE | BT_TRACE_ERROR, "L2CAP - no buffer for l2cu_create_conn"));
        l2cu_release_lcb(link);
        return FALSE;
    }
    btu_start_timer(&link->timer, BTU_TIMER_LINK, L2C_CONNECT_TIME);
    return TRUE;
}

L2cLink* l2cu_find_lcb_by_state(L2cLinkState state) {
    u16 i;
    L2cLink* link = gL2c.links;

    for (i = 0; i < L2C_LINKS; i++, link++) {
        if (link->isUsed && link->state == state) {
            return link;
        }
    }
    return NULL;
}

u8 l2cu_lcb_disconnecting(void) {
    L2cLink* link;
    L2cChannel* channel;
    u16 i;
    u8 isEnding = FALSE;

    link = gL2c.links;
    for (i = 0; i < L2C_LINKS; i++, link++) {
        if (!link->isUsed) {
            continue;
        }

        if (!link->firstChannel || link->state == L2C_LINK_DISCONNECTING) {
            isEnding = TRUE;
            break;
        }
        if (link->firstChannel == link->lastChannel) {
            channel = link->firstChannel;
            if (channel->isUsed && (channel->state == L2C_CHANNEL_WAIT_PEER_DISCONNECT ||
                                    channel->state == L2C_CHANNEL_WAIT_USER_DISCONNECT)) {
                isEnding = TRUE;
                break;
            }
        }
    }
    return isEnding;
}
