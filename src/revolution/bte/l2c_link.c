#include "revolution/bte_l2cap_private.h"

#include <string.h>

void l2c_link_hci_conn_req(BD_ADDR address) {
    L2cLink* link;
    BT_HDR* message;

    message = GKI_getpoolbuf(GKI_POOL_COMMAND);
    if (message == NULL) {
        return;
    }

    link = l2cu_find_lcb_by_bd_addr(address);
    if (link == NULL) {
        link = l2cu_allocate_lcb(address);
        if (link == NULL) {
            btsnd_hcic_reject_conn(message, address, HCI_ERROR_LOW_RESOURCES);
            L2C_LOG(ERROR, LogMsg_0(L2C_TRACE | BT_TRACE_ERROR, "L2CAP failed to allocate LCB"));
            return;
        }
        link->role = l2cu_get_conn_role(link);
        btsnd_hcic_accept_conn(message, address, link->role);
        link->state = L2C_LINK_CONNECTING;
        btu_start_timer(&link->timer, BTU_TIMER_LINK, L2C_CONNECT_TIME);
        return;
    }

    if (link->state == L2C_LINK_CONNECTING || link->state == L2C_LINK_HOLDING) {
        btsnd_hcic_accept_conn(message, address, link->role);
        link->state = L2C_LINK_CONNECTING;
    } else if (link->state == L2C_LINK_DISCONNECTING) {
        btsnd_hcic_reject_conn(message, address, HCI_ERROR_POWER_OFF);
    } else {
        L2C_LOG(ERROR, LogMsg_0(L2C_TRACE | BT_TRACE_ERROR, "L2CAP got conn_req while connected"));
        GKI_freebuf(message);
    }
}

u8 l2c_link_hci_conn_comp(u8 status, u16 handle, BD_ADDR address) {
    L2cConnectInfo info;
    L2cLink* link;
    L2cChannel* channel;
    BtmDevice* device = NULL;

    info.status = status;
    memcpy(info.address, address, BD_ADDR_LEN);
    link = l2cu_find_lcb_by_bd_addr(info.address);
    if (link == NULL) {
        if (!btm_sec_is_bonding(handle)) {
            L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP got conn_comp for unknown BD_ADDR"));
        }
        return FALSE;
    }
    if (link->state != L2C_LINK_CONNECTING) {
        L2C_LOG(ERROR, LogMsg_2(L2C_TRACE | BT_TRACE_ERROR, "L2CAP got conn_comp in bad state: %d  status: 0x%d",
            link->state, status));
        if (status != HCI_OK) {
            l2c_link_hci_disc_comp(link->handle, status);
        }
        return FALSE;
    }

    link->handle = handle;
    if (info.status == HCI_OK) {
        link->state = L2C_LINK_CONNECTED;
        if ((device = btm_find_dev(address)) != NULL) {
            btm_acl_created(info.address, device->deviceClass, device->name, handle, link->role);
        } else {
            btm_acl_created(info.address, NULL, NULL, handle, link->role);
        }
        l2c_process_held_packets(FALSE);
        btu_stop_timer(&link->timer);
        for (channel = link->firstChannel; channel; channel = channel->next) {
            l2c_csm_execute(channel, L2C_EVENT_LINK_CONNECTED, &info);
        }
        if (link->echoCallback) {
            l2cu_send_peer_echo_req(link, NULL, 0);
            btu_start_timer(&link->timer, BTU_TIMER_LINK, L2C_ECHO_TIMEOUT);
        } else if (link->firstChannel == NULL) {
            btu_start_timer(&link->timer, BTU_TIMER_LINK, L2C_LINK_START_TIMEOUT);
        }
    } else if (info.status == HCI_ERROR_TOO_MANY_LINKS && l2cu_lcb_disconnecting()) {
        link->state = L2C_LINK_HOLDING;
        link->handle = L2C_BAD_HANDLE;
    } else {
        for (channel = link->firstChannel; channel;) {
            L2cChannel* next = channel->next;

            l2c_csm_execute(channel, L2C_EVENT_LINK_FAILED, &info);
            channel = next;
        }
        l2cu_release_lcb(link);
    }
    return TRUE;
}

void l2c_link_sec_comp(BD_ADDR address, void* data, u8 status) {
    L2cConnectInfo info;
    L2cLink* link;
    L2cChannel* channel;
    L2cChannel* next;
    u8 event;

    info.status = status;
    memcpy(info.address, address, BD_ADDR_LEN);
    link = l2cu_find_lcb_by_bd_addr(address);
    if (link == NULL) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP got sec_comp for unknown BD_ADDR"));
        return;
    }

    for (channel = link->firstChannel; channel; channel = next) {
        next = channel->next;
        if (status == BTM_OK) {
            event = L2C_EVENT_SECURITY_OK;
        } else {
            event = L2C_EVENT_SECURITY_FAILED;
        }
        l2c_csm_execute(channel, event, &info);
    }
}

u8 l2c_link_hci_disc_comp(u16 handle, u8 reason) {
    L2cLink* link;
    L2cChannel* channel;
    u8 isKnown = TRUE;

    link = l2cu_find_lcb_by_handle(handle);
    if (link == NULL) {
        isKnown = FALSE;
    } else {
        if (gBtm.reason != HCI_ERROR_REJECTED_SECURITY) {
            gBtm.reason = reason;
        }
        for (channel = link->firstChannel; channel;) {
            L2cChannel* next = channel->next;

            l2c_csm_execute(channel, L2C_EVENT_LINK_DISCONNECTED, &reason);
            channel = next;
        }
        btm_sco_acl_removed(link->address);
        l2cu_release_lcb(link);
    }

    if ((link = l2cu_find_lcb_by_state(L2C_LINK_HOLDING)) != NULL) {
        l2cu_create_conn(link);
    }
    return isKnown;
}

u8 l2c_link_hci_qos_violation(u16 handle) {
    L2cLink* link;
    L2cChannel* channel;

    link = l2cu_find_lcb_by_handle(handle);
    if (link == NULL) {
        return FALSE;
    }

    for (channel = link->firstChannel; channel; channel = channel->next) {
        if (channel->service->callbacks.onQosViolation) {
            l2c_csm_execute(channel, L2C_EVENT_LINK_QOS, NULL);
        }
    }
    return TRUE;
}

void l2c_link_timeout(L2cLink* link) {
    L2cChannel* channel;
    u16 timeout;
    u8 result;

    if (link->state == L2C_LINK_WAIT_SWITCH || link->state == L2C_LINK_CONNECTING || link->state == L2C_LINK_HOLDING ||
        link->state == L2C_LINK_DISCONNECTING) {
        for (channel = link->firstChannel; channel;) {
            L2cChannel* next = channel->next;

            l2c_csm_execute(channel, L2C_EVENT_LINK_DISCONNECTED, NULL);
            channel = next;
        }
        l2cu_release_lcb(link);
    }

    if (link->state == L2C_LINK_CONNECTED) {
        if (link->echoCallback) {
            L2cEchoCallback callback = link->echoCallback;

            link->echoCallback = NULL;
            (*callback)(L2C_ECHO_NO_ANSWER);
            L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - ping timeout"));
            for (channel = link->firstChannel; channel;) {
                L2cChannel* next = channel->next;

                l2c_csm_execute(channel, L2C_EVENT_LINK_DISCONNECTED, NULL);
                channel = next;
            }
        }

        if (link->firstChannel == NULL) {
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
            if (timeout != L2C_NO_TIMEOUT) {
                btu_start_timer(&link->timer, BTU_TIMER_LINK, timeout);
            }
        } else {
            l2c_link_check_send_pkts(link, NULL, NULL);
        }
    }
}

// What is bigger than a packet of the controller goes in segments
u8 l2c_link_send_to_lower(L2cLink* link, BT_HDR* message) {
    u16 segments;

    if (message->len <= gBtu.aclPacketSize) {
        link->window--;
        link->notAcked++;
        gL2c.controllerWindow--;
        bte_hcisu_send(message, L2C_EVENT_TO_CONTROLLER);
    } else {
        segments = (message->len - 4 + gBtu.aclDataSize - 1) / gBtu.aclDataSize;
        if (segments > gL2c.controllerWindow) {
            segments = gL2c.controllerWindow;
            message->layer_specific = segments;
            link->isSendingSegments = TRUE;
        }
        if (segments > link->window) {
            segments = link->window;
            message->layer_specific = segments;
            link->isSendingSegments = TRUE;
        }
        gL2c.controllerWindow -= segments;
        link->window -= segments;
        link->notAcked += segments;
        bte_hcisu_send(message, L2C_EVENT_TO_CONTROLLER);
    }
    return TRUE;
}

void l2c_link_check_send_pkts(L2cLink* link, L2cChannel* channel, BT_HDR* message) {
    u8 mode;
    BtmPowerMode wanted;

    if (message) {
        if (link->sending.count >= link->congestionStart && !link->isCongested) {
            for (channel = link->firstChannel; channel; channel = channel->next) {
                L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - Congested(), CID: 0x%04x, Congested",
                    channel->localId));
                if (channel->service->callbacks.onCongestion) {
                    L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API,
                        "L2CAP - Calling CongestionStatus_Cb(), CID: 0x%04x, Congested", channel->localId));
                    (*channel->service->callbacks.onCongestion)(channel->localId, TRUE);
                }
            }
            link->isCongested = TRUE;
        }
        if (link->sending.count <= link->congestionDiscard) {
            message->layer_specific = 0;
            GKI_enqueue(&link->sending, message);
        } else {
            GKI_freebuf(message);
            L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "!!! L2CAP - buffer dropped"));
        }
    }

    if (link->isSendingSegments) {
        return;
    }

    // A device that sleeps is waken first
    if (BTM_ReadPowerMode(link->address, &mode) == BTM_OK && mode == 3 && link->sending.count != 0) {
        wanted.mode = BTM_PM_MD_ACTIVE;
        BTM_SetPowerMode(BTM_POWER_ONLY_ID, link->address, &wanted);
        btu_start_timer(&link->timer, BTU_TIMER_LINK, 1);
        return;
    }

    while (gL2c.controllerWindow && link->window) {
        if (link->sending.first == NULL) {
            break;
        }
        if (((BT_HDR*)link->sending.first)->layer_specific) {
            break;
        }
        if (link->isSendingSegments) {
            return;
        }
        message = GKI_dequeue(&link->sending);
        if (message == NULL) {
            break;
        }
        if (!l2c_link_send_to_lower(link, message)) {
            break;
        }
    }

    if (link->isSendingSegments) {
        return;
    }
    if (link->sending.count && link->window) {
        btu_start_timer(&link->timer, BTU_TIMER_LINK, 2);
    }

    if (!link->isCongested) {
        return;
    }
    if (link->sending.count > link->congestionEnd) {
        return;
    }
    link->isCongested = FALSE;
    for (channel = link->firstChannel; channel; channel = channel->next) {
        if (channel->service->callbacks.onCongestion) {
            L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API,
                "L2CAP - Calling CongestionStatus_Cb(), CID: 0x%04x, Uncongested", channel->localId));
            (*channel->service->callbacks.onCongestion)(channel->localId, FALSE);
            if (link->isCongested) {
                break;
            }
        }
    }
}

// Shares the buffers of the controller between the links
void l2c_link_adjust_allocation(void) {
    u16 quota;
    u16 i;
    u16 congestion;
    L2cLink* link;
    int importantLinks = 0;

    if (gL2c.linkCount == 0) {
        return;
    }

    for (i = 0, link = gL2c.links; i < L2C_LINKS; i++, link++) {
        if (link->isUsed && link->priority == L2C_PRIORITY_HIGH) {
            importantLinks++;
        }
    }

    quota = gL2c.bufferCount / gL2c.linkCount + 1;
    for (i = 0, link = gL2c.links; i < L2C_LINKS; i++, link++) {
        if (!link->isUsed) {
            continue;
        }

        if (importantLinks == 0 || link->priority == L2C_PRIORITY_HIGH) {
            link->quota = quota;
            link->window = quota;
        } else {
            link->quota = 3;
            link->window = 3;
        }
        congestion = link->quota * 120 / 100;
        link->congestionStart = congestion;
        link->congestionEnd = congestion > 3 ? congestion - 3 : 0;
        link->congestionDiscard = congestion + 2;
        L2C_LOG(DEBUG, LogMsg_6(L2C_TRACE | BT_TRACE_DEBUG,
            "LCB %d Priority:%d XmitWindow:%d Congestion Start:%d End:%d Discard:%d", i, link->priority, link->window,
                link->congestionStart, link->congestionEnd, link->congestionDiscard));
    }
}

void l2c_link_process_num_completed_pkts(u8* data) {
    u8 count;
    u8 i;
    u16 handle;
    u16 sent;
    L2cLink* link;

    BT_GET8(data, count);
    for (i = 0; i < count; i++) {
        BT_GET16(data, handle);
        BT_GET16(data, sent);
        link = l2cu_find_lcb_by_handle(handle);
        if (link) {
            link->window += sent;
            if (link->window > link->quota) {
                link->window = link->quota;
            }
            if (link->notAcked > sent) {
                link->notAcked -= sent;
            } else {
                link->notAcked = 0;
            }
            gL2c.controllerWindow += sent;
            l2c_link_check_send_pkts(link, NULL, NULL);
        }
    }
}

void l2c_link_processs_num_bufs(u16 count) {
    gL2c.bufferCount = count;
    gL2c.controllerWindow = count;
}

// Joins the segments of a packet. Returns the message that holds the packet
BT_HDR* l2cap_link_chk_pkt_start(BT_HDR* message) {
    u8* data = BT_DATA(message);
    u16 handle;
    u16 size;
    u16 type;
    L2cLink* link;
    BT_HDR* packet;

    message->layer_specific = 0;
    BT_GET16(data, handle);
    BT_GET16(data, size);
    type = (u8)L2C_PACKET_TYPE(handle);
    handle = L2C_PACKET_HANDLE(handle);
    gL2c.currentLink = NULL;
    link = l2cu_find_lcb_by_handle(handle);
    if (link == NULL) {
        return message;
    }

    if (type == L2C_PACKET_START) {
        if (link->partial) {
            L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - dropping incomplete pkt"));
            GKI_freebuf(link->partial);
        }
        link->partial = message;
        gL2c.currentLink = link;
        packet = message;
    } else if (link->partial) {
        u8* field = BT_DATA(link->partial) + 2;
        u16 total;

        BT_GET16(field, total);
        if (total + size <= L2C_MAX_MTU + 4) {
            packet = link->partial;
            gL2c.currentLink = link;
            if (message->len > 4) {
                u8* from = BT_DATA(message) + 4;
                u8* to = BT_DATA(packet) + packet->len;

                memcpy(to, from, message->len - 4);
                packet->len += message->len - 4;
            }
            GKI_freebuf(message);
            total += size;
            field -= 2;
            BT_PUT16(field, total);
        } else {
            L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - dropping too long pkt"));
            GKI_freebuf(link->partial);
            link->partial = NULL;
            packet = NULL;
        }
    } else {
        packet = NULL;
    }

    if (packet == NULL) {
        GKI_freebuf(message);
    }
    return packet;
}

// Says if the packet is whole
u8 l2cap_link_chk_pkt_end(void) {
    u8* data;
    BT_HDR* packet;
    u16 size;
    L2cLink* link;

    if ((link = gL2c.currentLink) == NULL || (packet = link->partial) == NULL) {
        return TRUE;
    }

    data = BT_DATA(packet) + 4;
    BT_GET16(data, size);
    if (size > packet->len - 8) {
        return FALSE;
    }
    link->partial = NULL;
    return TRUE;
}

void l2c_link_role_changed(BD_ADDR address, u8 role) {
    L2cLink* link;
    int i;

    link = l2cu_find_lcb_by_bd_addr(address);
    if (link) {
        link->role = role;
    }
    for (i = 0, link = gL2c.links; i < L2C_LINKS; i++, link++) {
        if (link->isUsed && link->state == L2C_LINK_WAIT_SWITCH) {
            l2cu_create_conn_after_switch(link);
        }
    }
}

void l2c_link_role_change_failed(void) {
    L2cLink* link;
    int i;

    for (i = 0, link = gL2c.links; i < L2C_LINKS; i++, link++) {
        if (link->isUsed && link->state == L2C_LINK_WAIT_SWITCH) {
            l2cu_create_conn_after_switch(link);
        }
    }
}

// The controller took some segments and gives back the message with the others
void l2c_link_segments_xmitted(BT_HDR* message) {
    u8* data = BT_DATA(message);
    u16 handle;
    L2cLink* link;

    BT_GET16(data, handle);
    handle = L2C_PACKET_HANDLE(handle);
    if ((link = l2cu_find_lcb_by_handle(handle)) == NULL) {
        L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - rcvd segment complete, unknown handle: %d",
            handle));
        GKI_freebuf(message);
        return;
    }

    if (link->state == L2C_LINK_CONNECTED) {
        message->layer_specific = 0;
        GKI_enqueue_head(&link->sending, message);
        link->isSendingSegments = FALSE;
        l2c_link_check_send_pkts(link, NULL, NULL);
    } else {
        GKI_freebuf(message);
    }
}

void l2c_pin_code_request(BD_ADDR address) {
    L2cLink* link = l2cu_find_lcb_by_bd_addr(address);

    if (link && link->firstChannel == NULL) {
        btu_start_timer(&link->timer, BTU_TIMER_LINK, L2C_PIN_TIMEOUT);
    }
}
