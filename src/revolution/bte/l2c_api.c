#include "revolution/bte_l2cap_private.h"

#include <string.h>

#define VENDOR_BROADCOM 15
#define COMMAND_SET_PRIORITY 0xFC57

u8 L2CA_Register(u16 id, L2cCallbacks* callbacks) {
    L2cService* service;

    L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CAP - L2CA_Register() called for PSM: 0x%04x", id));
    if (!callbacks->onConfigured || !callbacks->onConfig || !callbacks->onData || !callbacks->onDisconnect) {
        L2C_LOG(ERROR, LogMsg_1(L2C_TRACE | BT_TRACE_ERROR, "L2CAP - no cb registering PSM: 0x%04x", id));
        return FALSE;
    }
    if (L2C_IS_BAD_SERVICE(id)) {
        L2C_LOG(ERROR, LogMsg_1(L2C_TRACE | BT_TRACE_ERROR, "L2CAP - invalid PSM value, PSM: 0x%04x", id));
        return FALSE;
    }

    if ((service = l2cu_find_rcb_by_psm(id)) == NULL) {
        if ((service = l2cu_allocate_rcb(id)) == NULL) {
            L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no RCB available, PSM: 0x%04x", id));
            return FALSE;
        }
    }
    service->callbacks = *callbacks;
    return TRUE;
}

void L2CA_Deregister(u16 id) {
    L2cService* service;

    L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CAP - L2CA_Deregister() called for PSM: 0x%04x", id));
    if ((service = l2cu_find_rcb_by_psm(id)) != NULL) {
        l2cu_release_rcb(service);
    } else {
        L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - PSM: 0x%04x not found for deregistration",
            id));
    }
}

// Returns the identifier of the channel
u16 L2CA_ConnectReq(u16 id, BD_ADDR address) {
    L2cLink* link;
    L2cChannel* channel;
    L2cService* service;

    L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CA_ConnectReq()  PSM: 0x%04x", id));
    L2C_LOG(API, LogMsg_6(L2C_TRACE | BT_TRACE_API, "L2CA_ConnectReq()  BDA: %02x-%02x-%02x-%02x-%02x-%02x",
        address[0], address[1], address[2], address[3], address[4], address[5]));
    if (!BTM_IsDeviceUp()) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP connect req - BTU not ready"));
        return 0;
    }

    if ((service = l2cu_find_rcb_by_psm(id)) == NULL) {
        L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no RCB for L2CA_conn_req, PSM: 0x%04x", id));
        return 0;
    }

    if ((link = l2cu_find_lcb_by_bd_addr(address)) == NULL) {
        if (((link = l2cu_allocate_lcb(address)) == NULL)) {
            L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no LCB for L2CA_conn_req"));
            return 0;
        }
        if (!l2cu_create_conn(link)) {
            return 0;
        }
    }
    if (link->state == L2C_LINK_DISCONNECTING) {
        L2C_LOG(API, LogMsg_0(L2C_TRACE | BT_TRACE_API, "L2CAP API - L2CA_conn_req rejected - link disconnecting"));
        return 0;
    }

    if ((channel = l2cu_allocate_ccb(link)) == NULL) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no CCB for L2CA_conn_req"));
        return 0;
    }

    channel->service = service;
    if (link->state == L2C_LINK_CONNECTED) {
        l2c_csm_execute(channel, L2C_EVENT_CONNECT, NULL);
    }
    L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CAP - L2CA_conn_req() returned CID: 0x%04x", channel->localId));
    return channel->localId;
}

u8 L2CA_ConnectRsp(BD_ADDR address, u8 request, u16 id, u16 result, u16 status) {
    L2cLink* link;
    L2cChannel* channel;

    L2C_LOG(API, LogMsg_3(L2C_TRACE | BT_TRACE_API, "L2CA_ConnectRsp()  CID: 0x%04x  Result: %d  Status: %d",
        id, result, status));
    L2C_LOG(API, LogMsg_6(L2C_TRACE | BT_TRACE_API, "L2CA_ConnectRsp()  BDA: %02x-%02x-%02x-%02x-%02x-%02x",
        address[0], address[1], address[2], address[3], address[4], address[5]));
    if ((link = l2cu_find_lcb_by_bd_addr(address)) == NULL) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no LCB for L2CA_conn_rsp"));
        return FALSE;
    }
    if ((channel = l2cu_find_ccb_by_cid(link, id)) == NULL) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no CCB for L2CA_conn_rsp"));
        return FALSE;
    }
    if (channel->remoteRequest != request) {
        L2C_LOG(WARNING, LogMsg_2(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - bad id in L2CA_conn_rsp. Exp: %d  Got: %d",
            channel->remoteRequest, request));
        return FALSE;
    }

    if (result == L2C_CONNECT_OK) {
        l2c_csm_execute(channel, L2C_EVENT_ACCEPT, NULL);
    } else {
        L2cConnectInfo info;

        info.result = result;
        info.resultStatus = status;
        if (result == L2C_CONNECT_PENDING) {
            l2c_csm_execute(channel, L2C_EVENT_ACCEPT, &info);
        } else {
            l2c_csm_execute(channel, L2C_EVENT_REJECT, &info);
        }
    }
    return TRUE;
}

u8 L2CA_ConfigReq(u16 id, L2cConfig* config) {
    L2cChannel* channel;

    L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CA_ConfigReq()  CID: 0x%04x", id));
    if ((channel = l2cu_find_ccb_by_cid(NULL, id)) == NULL) {
        L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no CCB for L2CA_cfg_req, CID: %d", id));
        return FALSE;
    }

    config->hasRetransmit = FALSE;
    l2c_csm_execute(channel, L2C_EVENT_CONFIG, config);
    return TRUE;
}

u8 L2CA_ConfigRsp(u16 id, L2cConfig* config) {
    L2cChannel* channel;

    L2C_LOG(API, LogMsg_2(L2C_TRACE | BT_TRACE_API, "L2CA_ConfigRsp()  CID: 0x%04x  Result: %d", id, config->result));
    if ((channel = l2cu_find_ccb_by_cid(NULL, id)) == NULL) {
        L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no CCB for L2CA_cfg_rsp, CID: %d", id));
        return FALSE;
    }

    if (config->result == L2C_CONFIG_OK) {
        l2c_csm_execute(channel, L2C_EVENT_CONFIG_ACCEPT, config);
    } else {
        l2c_csm_execute(channel, L2C_EVENT_CONFIG_REJECT, config);
    }
    return TRUE;
}

u8 L2CA_DisconnectReq(u16 id) {
    L2cChannel* channel;

    L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CA_DisconnectReq()  CID: 0x%04x", id));
    if ((channel = l2cu_find_ccb_by_cid(NULL, id)) == NULL) {
        L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no CCB for L2CA_disc_req, CID: %d", id));
        return FALSE;
    }

    l2c_csm_execute(channel, L2C_EVENT_DISCONNECT, NULL);
    return TRUE;
}

u8 L2CA_DisconnectRsp(u16 id) {
    L2cChannel* channel;

    L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CA_DisconnectRsp()  CID: 0x%04x", id));
    if ((channel = l2cu_find_ccb_by_cid(NULL, id)) == NULL) {
        L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no CCB for L2CA_disc_rsp, CID: %d", id));
        return FALSE;
    }

    l2c_csm_execute(channel, L2C_EVENT_DISCONNECT_ACCEPT, NULL);
    return TRUE;
}

u8 L2CA_DataWrite(u16 id, BT_HDR* message) {
    L2cChannel* channel;

    L2C_LOG(API, LogMsg_2(L2C_TRACE | BT_TRACE_API, "L2CA_DataWrite()  CID: 0x%04x  Len: %d", id, message->len));
    if ((channel = l2cu_find_ccb_by_cid(NULL, id)) == NULL) {
        L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no CCB for L2CA_DataWrite, CID: %d", id));
        GKI_freebuf(message);
        return L2C_WRITE_FAILED;
    }

    if (message->len <= channel->sendMtu) {
        l2c_csm_execute(channel, L2C_EVENT_WRITE, message);
        if (channel->link->isCongested) {
            return L2C_WRITE_CONGESTED;
        }
    } else {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING,
            "L2CAP - cannot send message bigger than peer's mtu size"));
        GKI_freebuf(message);
        return L2C_WRITE_FAILED;
    }
    return L2C_WRITE_OK;
}

u8 L2CA_Ping(BD_ADDR address, L2cEchoCallback callback) {
    L2cLink* link;

    L2C_LOG(API, LogMsg_6(L2C_TRACE | BT_TRACE_API, "L2CA_Ping()  BDA: %02x-%02x-%02x-%02x-%02x-%02x",
        address[0], address[1], address[2], address[3], address[4], address[5]));
    if (!BTM_IsDeviceUp()) {
        return FALSE;
    }

    if ((link = l2cu_find_lcb_by_bd_addr(address)) == NULL) {
        if ((link = l2cu_allocate_lcb(address)) == NULL) {
            L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no LCB for L2CA_ping"));
            return FALSE;
        }
        if (!l2cu_create_conn(link)) {
            return FALSE;
        }
        link->echoCallback = callback;
        return TRUE;
    }

    if (link->echoCallback) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - rejected second L2CA_ping"));
        return FALSE;
    }
    if (link->state == L2C_LINK_DISCONNECTING) {
        L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - L2CA_ping rejected - link disconnecting"));
        return FALSE;
    }

    link->echoCallback = callback;
    if (link->state == L2C_LINK_CONNECTED) {
        l2cu_send_peer_echo_req(link, NULL, 0);
        btu_start_timer(&link->timer, BTU_TIMER_LINK, L2C_ECHO_TIMEOUT);
    }
    return TRUE;
}

u8 L2CA_SetIdleTimeout(u16 id, u16 timeout, u8 isForAll) {
    L2cChannel* channel;
    L2cLink* link;

    if (isForAll) {
        gL2c.idleTimeout = timeout;
    } else {
        if ((channel = l2cu_find_ccb_by_cid(NULL, id)) == NULL) {
            L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no CCB for L2CA_SetIdleTimeout, CID: %d",
                id));
            return FALSE;
        }

        link = channel->link;
        if (link && link->isUsed && link->state == L2C_LINK_CONNECTED) {
            link->idleTimeout = timeout;
        } else {
            return FALSE;
        }
    }
    return TRUE;
}

u8 L2CA_SetIdleTimeoutByBdAddr(BD_ADDR address, u16 timeout) {
    L2cLink* link;

    if (memcmp(BT_BD_ANY, address, BD_ADDR_LEN) != 0) {
        link = l2cu_find_lcb_by_bd_addr(address);
        if (link && link->isUsed && link->state == L2C_LINK_CONNECTED) {
            link->idleTimeout = timeout;
        } else {
            return FALSE;
        }
    } else {
        int i;
        L2cLink* link = &gL2c.links[0];

        for (i = 0; i < L2C_LINKS; i++, link++) {
            if (link->isUsed && link->state == L2C_LINK_CONNECTED) {
                link->idleTimeout = timeout;
            }
        }
    }
    return TRUE;
}

u8 L2CA_SetTraceLevel(u8 level) {
    if (level != 0xFF) {
        gL2c.traceLevel = level;
    }
    return gL2c.traceLevel;
}

u8 L2CA_SetDesireRole(u8 role) {
    if (role == L2C_ROLE_MASTER || role == L2C_ROLE_SLAVE) {
        gL2c.wantedRole = role;
    }
    return gL2c.wantedRole;
}

u8 L2CA_SetAclPriority(BD_ADDR address, u8 priority) {
    tBTM_VERSION_INFO version;
    L2cLink* link;
    u8* data;
    u8 bytes[3];
    u8 value;
    u8 status;

    status = BTM_ReadLocalVersion(&version);
    if (status == 0 && version.manufacturer == VENDOR_BROADCOM) {
        L2C_LOG(API, LogMsg_6(L2C_TRACE | BT_TRACE_API, "L2CA_SetAclPriority()  bdaddr: %02x%02x%02x%02x%02x%02x",
            address[0], address[1], address[2], address[3], address[4], address[5]));
        if ((link = l2cu_find_lcb_by_bd_addr(address)) == NULL) {
            L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no LCB for L2CA_SetAclPriority"));
            return FALSE;
        }

        value = priority == L2C_PRIORITY_HIGH ? 0xFF : 0;
        data = bytes;
        BT_PUT16(data, link->handle);
        BT_PUT8(data, value);
        BTM_VendorSpecificCommand(COMMAND_SET_PRIORITY, sizeof(bytes), bytes, NULL);
        link->priority = priority;
        l2c_link_adjust_allocation();
    }
    return TRUE;
}

// Not done
void L2CA_SetCompression(u16 id, u8 type, u8 memory, u8 window, u8 direction, u8 unused, u8 isOn) {
    L2cLink* link;
    L2cChannel* channel;

    L2C_LOG(API, LogMsg_6(L2C_TRACE | BT_TRACE_API,
        "L2CA_SetCompression() local cid %d, direction %d, " "pe_type %d, mem_level %d, wbits %d, enable %d", id,
            direction, type, memory, window, isOn));
    if ((channel = l2cu_find_ccb_by_cid(NULL, id)) == NULL) {
        return;
    }

    link = channel->link;
    if (!link || !link->isUsed || link->state != L2C_LINK_CONNECTED) {
        return;
    }
}

void L2CA_RegisterCompression(L2cCompressCallback callback, int unused) {}

u8 L2CA_Flush(u16 id) {
    L2cChannel* channel;
    L2cLink* link;
    BT_HDR* message;
    int flushed = 0;
    int i;
    int count;

    if ((channel = l2cu_find_ccb_by_cid(NULL, id)) == NULL) {
        L2C_LOG(WARNING, LogMsg_1(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no CCB for L2CA_Flush, CID: %d", id));
        return FALSE;
    }

    link = channel->link;
    while ((message = GKI_dequeue(&channel->held)) != NULL) {
        ++flushed;
        GKI_freebuf(message);
    }

    count = link->sending.count;
    for (i = 0; i < count; ++i) {
        message = GKI_dequeue(&link->sending);
        if (message->layer_specific != 0 || message->event != id) {
            GKI_enqueue(&link->sending, message);
        } else {
            GKI_freebuf(message);
            ++flushed;
        }
    }
    L2C_LOG(WARNING, LogMsg_2(L2C_TRACE | BT_TRACE_WARNING, "L2CA_Flush()  CID: 0x%04x flushed %d buffers",
        id, flushed));
    return TRUE;
}

u16 L2CA_GetNumQueuedBufs(u16 id) {
    L2cChannel* channel = l2cu_find_ccb_by_cid(NULL, id);
    L2cLink* link;
    BT_HDR* message;
    u16 count = 0;

    if (!channel || ((link = channel->link) == NULL)) {
        L2C_LOG(API, LogMsg_1(L2C_TRACE | BT_TRACE_API, "L2CA_GetNumQueuedBufs()  CID: 0x%04x  abmormally returning 0",
            id));
        return 0;
    }

    for (message = link->sending.first; message; message = GKI_getnext(message)) {
        if (message->event == id) {
            ++count;
        }
    }
    L2C_LOG(API, LogMsg_2(L2C_TRACE | BT_TRACE_API, "L2CA_GetNumQueuedBufs()  CID: 0x%04x  returning %d", id, count));
    return count;
}
