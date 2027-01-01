#include "revolution/bte_manager_private.h"

#include <string.h>

// The links that carry voice, the plain ones and the extended ones

#define BANDWIDTH_64K 8000
#define DEFAULT_LATENCY 10
#define DEFAULT_FORMAT 0x60
#define EFFORT_POWER 1
#define ANY_PACKET_TYPE 0
#define NO_REASON 0xFFFF
#define NO_LINK 0xFFFF
#define VERSION_2_0 3
#define ROLE_MASTER 0
#define ERROR_NO_RESOURCES 0xD
#define ERROR_TRY_AGAIN 35

#define PACKET_TYPES                                                                                                   \
    (BTM_VOICE_HV1 | BTM_VOICE_HV2 | BTM_VOICE_HV3 | BTM_VOICE_EV3 | BTM_VOICE_EV4 | BTM_VOICE_EV5)
#define PACKET_PLAIN (BTM_VOICE_HV1 | BTM_VOICE_HV2 | BTM_VOICE_HV3)
#define PACKET_LIMITS (BTM_VOICE_NO_2_EV3 | BTM_VOICE_NO_3_EV3 | BTM_VOICE_NO_2_EV5 | BTM_VOICE_NO_3_EV5)

// The plain commands have the same bits in another place
#define TO_PLAIN(types) ((u16)(((types)&PACKET_PLAIN) << 5))

enum {
    VOICE_FREE,
    VOICE_LISTENING,
    VOICE_WAIT_ANSWER,
    VOICE_CONNECTING,
    VOICE_CONNECTED,
    VOICE_DISCONNECTING,
    VOICE_WAIT_WAKE,
};

enum {
    VOICE_EVENT_CHANGED = 1,
    VOICE_EVENT_REQUEST,
};

static void Answer(u16 index, u8 status, BD_ADDR address, BtmVoiceParams* params);
static u8 Connect(u16 handle, BtmVoiceParams* params);

static const BtmVoiceParams sDefaults = {
    BANDWIDTH_64K, BANDWIDTH_64K, DEFAULT_LATENCY, DEFAULT_FORMAT, PACKET_TYPES, EFFORT_POWER,
};

void btm_sco_init(void) {
    gBtm.voice.reason = NO_REASON;
    gBtm.voice.params = sDefaults;
    gBtm.voice.wantedMode = HCI_LINK_VOICE_EXTENDED;
}

static void Answer(u16 index, u8 status, BD_ADDR address, BtmVoiceParams* params) {
    BtmVoiceLink* link = NULL;
    BtmVoiceParams* own;
    BT_HDR* message;
    u16 types;

    if ((message = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) == NULL) {
        BTM_LOG(ERROR, LogMsg_0(BTM_TRACE | BT_TRACE_ERROR, "btm_esco_conn_rsp -> No Resources"));
        return;
    }
    if (index < BTM_VOICE_LINKS) {
        link = &gBtm.voice.links[index];
    }
    if (status != HCI_OK) {
        if (link) {
            link->state = link->state == VOICE_WAIT_ANSWER ? VOICE_LISTENING : VOICE_FREE;
        }
        if (!gBtm.voice.isSupported) {
            btsnd_hcic_reject_conn(message, address, status);
        } else {
            btsnd_hcic_reject_esco_conn(message, address, status);
        }
    } else {
        btm_chg_all_acl_pkt_types(TRUE);
        link->state = VOICE_CONNECTING;
        if (gBtm.voice.isSupported && link->info.data.type == HCI_LINK_VOICE_EXTENDED) {
            own = &link->info.params;
            if (params) {
                *own = *params;
            }
            own->packetTypes = gBtm.voice.params.packetTypes;
            types = PACKET_TYPES & own->packetTypes & gBtm.voicePacketTypes;
            if (!(types & BTM_VOICE_EXTENDED)) {
                types |= BTM_VOICE_EV3;
            }
            if (gBtm.controller.version.hci_version >= VERSION_2_0) {
                types |= (own->packetTypes & PACKET_LIMITS) | (gBtm.voicePacketTypes & PACKET_LIMITS);
            }
            btsnd_hcic_accept_esco_conn(message, address, own->sendBandwidth, own->receiveBandwidth, own->latency,
                                        own->format, own->effort, types);
            own->packetTypes = types;
        } else {
            btsnd_hcic_accept_conn(message, address, ROLE_MASTER);
        }
    }
}

void btm_accept_sco_link(u16 index, BtmVoiceParams* params, BtmVoiceCallback onConnected,
                         BtmVoiceCallback onDisconnected) {
    BtmVoiceLink* link;

    if (index >= BTM_VOICE_LINKS) {
        return;
    }
    link = &gBtm.voice.links[index];
    link->onConnected = onConnected;
    link->onDisconnected = onDisconnected;
    BTM_LOG(DEBUG, LogMsg_1(BTM_TRACE | BT_TRACE_DEBUG, "TCS accept SCO: Packet Types 0x%04x", params->packetTypes));
    Answer(index, HCI_OK, link->info.data.address, params);
}

static u8 Connect(u16 handle, BtmVoiceParams* params) {
    u16 types;

    btm_chg_all_acl_pkt_types(TRUE);
    if (!gBtm.voice.isSupported) {
        if (!btsnd_hcic_add_SCO_conn(handle, TO_PLAIN(params->packetTypes))) {
            return BTM_NO_MEMORY;
        }
    } else {
        types = PACKET_TYPES & params->packetTypes & gBtm.voicePacketTypes;
        if (gBtm.controller.version.hci_version >= VERSION_2_0) {
            types |= (params->packetTypes & PACKET_LIMITS) | (gBtm.voicePacketTypes & PACKET_LIMITS);
        }
        BTM_LOG(API, LogMsg_6(BTM_TRACE | BT_TRACE_API,
            "      txbw 0x%x, rxbw 0x%x, lat 0x%x, voice 0x%x, retrans 0x%02x, pkt 0x%04x", params->sendBandwidth,
                params->receiveBandwidth, params->latency, params->format, params->effort, types));
        if (!btsnd_hcic_setup_esco_conn(handle, params->sendBandwidth, params->receiveBandwidth, params->latency,
                                        params->format, params->effort, types)) {
            return BTM_NO_MEMORY;
        } else {
            params->packetTypes = types;
        }
    }
    return BTM_STARTED;
}

u8 BTM_CreateSco(BD_ADDR address, u8 isOut, u16 types, u16* result, BtmVoiceCallback onConnected,
                 BtmVoiceCallback onDisconnected) {
    BtmVoiceParams* params;
    BtmVoiceLink* link = gBtm.voice.links;
    u16 i;
    u16 handle = 0;
    u16 accepted;
    u8 mode;
    BtmPowerMode power;

    *result = NO_LINK;
    if (isOut) {
        if (!address || ((handle = BTM_GetHCIConnHandle(address)) == HCI_NO_HANDLE)) {
            return BTM_BAD_ADDRESS;
        }
    }
    if (address) {
        for (i = 0; i < BTM_VOICE_LINKS; i++, link++) {
            if ((link->state == VOICE_CONNECTING || link->state == VOICE_LISTENING || link->state == VOICE_WAIT_WAKE) &&
                memcmp(link->info.data.address, address, BD_ADDR_LEN) == 0) {
                return BTM_IS_BUSY;
            }
        }
    } else {
        for (i = 0; i < BTM_VOICE_LINKS; i++, link++) {
            if (link->state == VOICE_LISTENING && !link->isAddressKnown) {
                return BTM_IS_BUSY;
            }
        }
    }
    for (i = 0, link = gBtm.voice.links; i < BTM_VOICE_LINKS; i++, link++) {
        if (link->state == VOICE_FREE) {
            if (address) {
                if (isOut) {
                    if (BTM_ReadPowerMode(address, &mode) == BTM_OK) {
                        if (mode == BTM_POWER_PARK || mode == BTM_POWER_SNIFF) {
                            power.mode = BTM_POWER_ACTIVE;
                            BTM_SetPowerMode(BTM_POWER_ONLY_ID, address, &power);
                            link->state = VOICE_WAIT_WAKE;
                        }
                    }
                }
                memcpy(link->info.data.address, address, BD_ADDR_LEN);
                link->isAddressKnown = TRUE;
            } else {
                link->isAddressKnown = FALSE;
            }
            if (types == ANY_PACKET_TYPE) {
                types = gBtm.voice.params.packetTypes;
            }
            params = &link->info.params;
            *params = gBtm.voice.params;
            params->packetTypes = gBtm.voice.wantedMode == HCI_LINK_VOICE ? types & PACKET_PLAIN : types;
            accepted = PACKET_TYPES & params->packetTypes & gBtm.voicePacketTypes;
            if (gBtm.controller.version.hci_version >= VERSION_2_0) {
                if (gBtm.voice.wantedMode == HCI_LINK_VOICE_EXTENDED) {
                    accepted |= (params->packetTypes & PACKET_LIMITS) | (gBtm.voicePacketTypes & PACKET_LIMITS);
                } else {
                    accepted |= PACKET_LIMITS;
                }
            }
            params->packetTypes = accepted;
            link->onConnected = onConnected;
            link->onDisconnected = onDisconnected;
            link->handle = HCI_NO_HANDLE;
            if (link->state != VOICE_WAIT_WAKE) {
                if (isOut) {
                    BTM_LOG(API, LogMsg_2(BTM_TRACE | BT_TRACE_API,
                        "BTM_CreateSco -> (e)SCO Link for ACL handle 0x%04x, Desired Type %d", handle,
                            gBtm.voice.wantedMode));
                    if (Connect(handle, params) != BTM_STARTED) {
                        return BTM_NO_MEMORY;
                    }
                    link->state = VOICE_CONNECTING;
                } else {
                    link->state = VOICE_LISTENING;
                }
            }
            *result = i;
            return BTM_STARTED;
        }
    }
    return BTM_NO_MEMORY;
}

void btm_sco_chk_pend_unpark(u8 status, u16 handle, u8 mode) {
    u16 i;
    u16 linkHandle;
    BtmVoiceLink* link = gBtm.voice.links;

    for (i = 0; i < BTM_VOICE_LINKS; i++, link++) {
        if (link->state == VOICE_WAIT_WAKE && mode == BTM_POWER_ACTIVE && status == HCI_OK &&
            ((linkHandle = BTM_GetHCIConnHandle(link->info.data.address)) == handle)) {
            BTM_LOG(API, LogMsg_2(BTM_TRACE | BT_TRACE_API,
                "btm_sco_chk_pend_unpark -> (e)SCO Link for ACL handle 0x%04x, Desired Type %d", linkHandle,
                    gBtm.voice.wantedMode));
            if (Connect(linkHandle, &link->info.params) == BTM_STARTED) {
                link->state = VOICE_CONNECTING;
            }
        }
    }
}

void btm_sco_conn_req(BD_ADDR address, DEV_CLASS deviceClass, u8 type) {
    BtmVoice* voice = &gBtm.voice;
    BtmVoiceLink* link = voice->links;
    u16 i;
    BtmVoiceRequest request;

    for (i = 0; i < BTM_VOICE_LINKS; i++, link++) {
        if (((link->state == VOICE_LISTENING && link->isAddressKnown) || link->state == VOICE_CONNECTING) &&
            memcmp(link->info.data.address, address, BD_ADDR_LEN) == 0) {
            link->isAddressKnown = TRUE;
            link->info.data.type = type;
            memcpy(link->info.data.address, address, BD_ADDR_LEN);
            if (!link->info.callback) {
                Answer(i, HCI_OK, address, NULL);
            } else {
                memcpy(request.address, address, BD_ADDR_LEN);
                memcpy(request.deviceClass, deviceClass, DEV_CLASS_LEN);
                request.type = type;
                request.link = i;
                link->state = VOICE_WAIT_ANSWER;
                link->info.callback(VOICE_EVENT_REQUEST, (BtmVoiceEvent*)&request);
            }
            return;
        }
    }

    // Nobody waits for this device: someone may want any of them
    if (gBtm.voice.requestCallback) {
        for (i = 0, link = gBtm.voice.links; i < BTM_VOICE_LINKS; i++, link++) {
            if (link->state == VOICE_FREE) {
                link->isOut = FALSE;
                link->state = VOICE_LISTENING;
                link->info.data.type = type;
                memcpy(link->info.data.address, address, BD_ADDR_LEN);
                link->isAddressKnown = TRUE;
                break;
            }
        }
        if (i < BTM_VOICE_LINKS) {
            gBtm.voice.requestCallback(i);
            return;
        }
    }
    BTM_LOG(WARNING, LogMsg_0(BTM_TRACE | BT_TRACE_WARNING,
        "btm_sco_conn_req: No one wants this SCO connection; rejecting it"));
    Answer(BTM_VOICE_LINKS, ERROR_NO_RESOURCES, address, NULL);
}

void btm_sco_connected(u8 status, BD_ADDR address, u16 handle, BtmVoiceData* data) {
    BtmVoiceLink* link = gBtm.voice.links;
    u16 i;
    u8 wasListening = FALSE;
    BtmVoiceSettings settings;

    gBtm.voice.reason = status;
    for (i = 0; i < BTM_VOICE_LINKS; i++, link++) {
        if ((link->state == VOICE_CONNECTING || link->state == VOICE_LISTENING || link->state == VOICE_WAIT_ANSWER) &&
            link->isAddressKnown && (!address || memcmp(link->info.data.address, address, BD_ADDR_LEN) == 0)) {
            if (status != HCI_OK) {
                if (link->state == VOICE_CONNECTING) {
                    if (status != ERROR_TRY_AGAIN) {
                        link->state = VOICE_FREE;
                        link->onDisconnected(i);
                    }
                } else {
                    link->state = VOICE_LISTENING;
                }
                return;
            }
            if (link->state == VOICE_LISTENING) {
                wasListening = TRUE;
            }
            link->state = VOICE_CONNECTED;
            link->handle = handle;
            if (!gBtm.voice.isSupported) {
                link->info.data.type = HCI_LINK_VOICE;
                if (wasListening) {
                    settings.packetTypes = link->info.params.packetTypes;
                    settings.latency = link->info.params.latency;
                    settings.effort = link->info.params.effort;
                    BTM_ChangeEScoLinkParms(i, &settings);
                }
            } else {
                if (data) {
                    link->info.data = *data;
                }
            }
            link->onConnected(i);
            return;
        }
    }
}

u8 BTM_RemoveSco(u16 index) {
    BtmVoiceLink* link = &gBtm.voice.links[index];
    u16 state;

    if (index >= BTM_VOICE_LINKS || link->state == VOICE_FREE) {
        return BTM_BAD_ADDRESS;
    }
    if (link->handle == HCI_NO_HANDLE || link->state == VOICE_WAIT_WAKE) {
        link->handle = HCI_NO_HANDLE;
        link->state = VOICE_FREE;
        link->info.callback = NULL;
        return BTM_OK;
    }
    state = link->state;
    link->state = VOICE_DISCONNECTING;
    if (!btsnd_hcic_disconnect(link->handle, HCI_ERROR_USER_ENDED)) {
        link->state = state;
        return BTM_NO_MEMORY;
    }
    return BTM_STARTED;
}

void btm_remove_sco_links(BD_ADDR address) {
    BtmVoiceLink* link = gBtm.voice.links;
    u16 i;

    for (i = 0; i < BTM_VOICE_LINKS; i++, link++) {
        if (!link->isAddressKnown) {
            continue;
        }
        if (memcmp(link->info.data.address, address, BD_ADDR_LEN) != 0) {
            continue;
        }
        BTM_RemoveSco(i);
    }
}

void btm_sco_removed(u16 handle, u8 reason) {
    BtmVoiceLink* link = gBtm.voice.links;
    u16 i;

    gBtm.voice.reason = reason;
    if (btm_num_sco_links_active() <= 1) {
        btm_chg_all_acl_pkt_types(FALSE);
    }
    link = gBtm.voice.links;
    for (i = 0; i < BTM_VOICE_LINKS; i++, link++) {
        if (link->state == VOICE_FREE || link->state == VOICE_LISTENING) {
            continue;
        }
        if (link->handle != handle) {
            continue;
        }
        link->state = VOICE_FREE;
        link->handle = HCI_NO_HANDLE;
        link->isAddressKnown = FALSE;
        link->info.callback = NULL;
        link->onDisconnected(i);
        return;
    }
}

void btm_sco_acl_removed(BD_ADDR address) {
    BtmVoiceLink* link = gBtm.voice.links;
    u16 i;

    for (i = 0; i < BTM_VOICE_LINKS; i++, link++) {
        if (link->state == VOICE_FREE) {
            continue;
        }
        if (address && (memcmp(link->info.data.address, address, BD_ADDR_LEN) != 0 || !link->isAddressKnown)) {
            continue;
        }
        link->state = VOICE_FREE;
        link->info.callback = NULL;
        link->onDisconnected(i);
    }
}

// The voice goes through other wires, never through here
void btm_route_sco_data(BT_HDR* message) {
    GKI_freebuf(message);
}

u8 BTM_SetEScoMode(u8 type, BtmVoiceParams* params) {
    BtmVoice* voice = &gBtm.voice;
    BtmVoiceParams* defaults = &voice->params;

    if (voice->isSupported) {
        if (params) {
            if (type == HCI_LINK_VOICE_EXTENDED) {
                *defaults = *params;
            } else {
                defaults->packetTypes = params->packetTypes;
                if (gBtm.controller.version.hci_version >= VERSION_2_0) {
                    defaults->packetTypes |= PACKET_LIMITS;
                }
            }
        }
        voice->wantedMode = type;
        BTM_LOG(API, LogMsg_1(BTM_TRACE | BT_TRACE_API, "BTM_SetEScoMode -> mode %d", type));
    } else {
        voice->wantedMode = HCI_LINK_VOICE;
        defaults->packetTypes &= PACKET_PLAIN;
        defaults->effort = 0;
        BTM_LOG(API, LogMsg_0(BTM_TRACE | BT_TRACE_API, "BTM_SetEScoMode -> mode SCO (eSCO not supported)"));
    }
    BTM_LOG(DEBUG, LogMsg_6(BTM_TRACE | BT_TRACE_DEBUG,
        "    txbw 0x%08x, rxbw 0x%08x, max_lat 0x%04x, voice 0x%04x, pkt 0x%04x, rtx effort 0x%02x",
            defaults->sendBandwidth, defaults->receiveBandwidth, defaults->latency, defaults->format,
                defaults->packetTypes, defaults->effort));
    return BTM_OK;
}

u8 BTM_ReadEScoLinkParms(u16 index, BtmVoiceData* data) {
    BTM_LOG(API, LogMsg_1(BTM_TRACE | BT_TRACE_API, "BTM_ReadEScoLinkParms -> sco_inx 0x%04x", index));
    if (index < BTM_VOICE_LINKS && gBtm.voice.links[index].state >= VOICE_CONNECTED) {
        *data = gBtm.voice.links[index].info.data;
        return BTM_OK;
    }
    memset(data, 0, sizeof(*data));
    return BTM_BAD_MODE;
}

u8 BTM_ChangeEScoLinkParms(u16 index, BtmVoiceSettings* settings) {
    BtmVoiceParams* params;
    BtmVoiceLink* link;
    u16 types;

    if (index >= BTM_VOICE_LINKS || gBtm.voice.links[index].state != VOICE_CONNECTED) {
        return BTM_BAD_MODE;
    }
    link = &gBtm.voice.links[index];
    params = &link->info.params;
    if (link->info.data.type == HCI_LINK_VOICE || !gBtm.voice.isSupported) {
        params->packetTypes = settings->packetTypes & (gBtm.voicePacketTypes & PACKET_PLAIN);
        BTM_LOG(API, LogMsg_2(BTM_TRACE | BT_TRACE_API,
            "BTM_ChangeEScoLinkParms -> SCO Link for handle 0x%04x, pkt 0x%04x", link->handle, params->packetTypes));
        if (!btsnd_hcic_change_conn_type(link->handle, TO_PLAIN(params->packetTypes))) {
            return BTM_NO_MEMORY;
        }
    } else {
        types = PACKET_TYPES & settings->packetTypes & gBtm.voicePacketTypes;
        if (gBtm.controller.version.hci_version >= VERSION_2_0) {
            types |= (settings->packetTypes & PACKET_LIMITS) | (gBtm.voicePacketTypes & PACKET_LIMITS);
        }
        BTM_LOG(API, LogMsg_1(BTM_TRACE | BT_TRACE_API, "BTM_ChangeEScoLinkParms -> eSCO Link for handle 0x%04x",
            link->handle));
        BTM_LOG(API, LogMsg_6(BTM_TRACE | BT_TRACE_API,
            "      txbw 0x%x, rxbw 0x%x, lat 0x%x, voice 0x%x, retrans 0x%02x, pkt 0x%04x", params->sendBandwidth,
                params->receiveBandwidth, settings->latency, params->format, settings->effort, types));
        if (!btsnd_hcic_setup_esco_conn(link->handle, params->sendBandwidth, params->receiveBandwidth,
                                        settings->latency, params->format, settings->effort, types)) {
            return BTM_NO_MEMORY;
        } else {
            settings->packetTypes = types;
        }
    }
    return BTM_STARTED;
}

void btm_esco_proc_conn_chg(u8 status, u16 handle, u8 interval, u8 window, u16 receiveSize, u16 sendSize) {
    BtmVoiceLink* link = gBtm.voice.links;
    BtmVoiceChange change;
    u16 i;

    BTM_LOG(EVENT, LogMsg_2(BTM_TRACE | BT_TRACE_EVENT, "btm_esco_proc_conn_chg -> handle 0x%04x, status 0x%02x",
        handle, status));
    for (i = 0; i < BTM_VOICE_LINKS; i++, link++) {
        if (link->state != VOICE_CONNECTED) {
            continue;
        }
        if (handle != link->handle) {
            continue;
        }
        if (link->info.callback) {
            memcpy(change.address, link->info.data.address, BD_ADDR_LEN);
            change.status = status;
            change.link = i;
            change.receiveSize = link->info.data.receiveSize = receiveSize;
            change.sendSize = link->info.data.sendSize = sendSize;
            change.interval = link->info.data.interval = interval;
            change.window = link->info.data.window = window;
            link->info.callback(VOICE_EVENT_CHANGED, (BtmVoiceEvent*)&change);
        }
        return;
    }
}

u8 btm_is_sco_active(u16 handle) {
    u16 i;
    BtmVoiceLink* link = gBtm.voice.links;

    for (i = 0; i < BTM_VOICE_LINKS; i++, link++) {
        if (handle == link->handle && link->state == VOICE_CONNECTED) {
            return TRUE;
        }
    }
    return FALSE;
}

u8 btm_num_sco_links_active(void) {
    BtmVoiceLink* link = gBtm.voice.links;
    u16 i;
    u8 count = 0;

    for (i = 0; i < BTM_VOICE_LINKS; i++, link++) {
        switch (link->state) {
            case VOICE_WAIT_ANSWER:
            case VOICE_CONNECTING:
            case VOICE_CONNECTED:
            case VOICE_DISCONNECTING:
            case VOICE_WAIT_WAKE:
                count++;
                break;
        }
    }
    return count;
}

u8 btm_is_sco_active_by_bdaddr(BD_ADDR address) {
    u8 i;
    BtmVoiceLink* link = gBtm.voice.links;

    for (i = 0; i < BTM_VOICE_LINKS; i++, link++) {
        if (memcmp(link->info.data.address, address, BD_ADDR_LEN) != 0) {
            continue;
        }
        if (link->state != VOICE_CONNECTED) {
            continue;
        }
        return TRUE;
    }
    return FALSE;
}
