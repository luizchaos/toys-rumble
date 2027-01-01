#include "revolution/bte_manager_private.h"

#include <string.h>

// The links with the other devices

#define REPLY_TIME 3
#define TIMER_POLICY 4
#define DEFAULT_LINK_TIMEOUT 32000
#define VERSION_2_0 3
#define ERROR_HARDWARE 3
#define ROLE_MASTER 0

#define PACKET_TYPES                                                                                                   \
    (BTM_PACKET_DM1 | BTM_PACKET_DH1 | BTM_PACKET_DM3 | BTM_PACKET_DH3 | BTM_PACKET_DM5 | BTM_PACKET_DH5)
#define PACKET_LIMITS                                                                                                  \
    (BTM_PACKET_NO_2_DH1 | BTM_PACKET_NO_3_DH1 | BTM_PACKET_NO_2_DH3 | BTM_PACKET_NO_3_DH3 | BTM_PACKET_NO_2_DH5 |     \
     BTM_PACKET_NO_3_DH5)

typedef struct PolicyResult {
    u8 status;
    u8 hciStatus;
    BD_ADDR address;
    u16 policy;
} PolicyResult;

typedef struct QosResult {
    L2cFlow flow;
    u16 handle;
    u8 status;
} QosResult;

typedef struct SignalResult {
    u8 status;
    u8 hciStatus;
    s8 rssi;
    BD_ADDR address;
} SignalResult;

typedef struct QualityResult {
    u8 status;
    u8 hciStatus;
    u8 quality;
    BD_ADDR address;
} QualityResult;

u8 l2c_link_hci_disc_comp(u16 handle, u8 reason);

static void SetUp(BtmLink* link);

void btm_acl_init(void) {
    gBtm.linkTimeout = DEFAULT_LINK_TIMEOUT;
    gBtm.reason = 0xFF;
}

BtmLink* btm_bda_to_acl(BD_ADDR address) {
    BtmLink* link = gBtm.links;
    u16 i;

    for (i = 0; i < BTM_LINKS; i++, link++) {
        if (link->isUsed && memcmp(link->address, address, BD_ADDR_LEN) == 0) {
            return link;
        }
    }
    return NULL;
}

u8 btm_handle_to_acl_index(u16 handle) {
    BtmLink* link = gBtm.links;
    u8 i;

    for (i = 0; i < BTM_LINKS; i++, link++) {
        if (link->isUsed && link->handle == handle) {
            break;
        }
    }
    return i;
}

void btm_acl_created(BD_ADDR address, DEV_CLASS deviceClass, BD_NAME name, u16 handle, u8 role) {
    BtmLink* link;
    BtmDevice* device;
    u8 i;
    u8 byte;

    if ((link = btm_bda_to_acl(address)) != NULL) {
        link->handle = handle;
        link->role = role;
        BTM_LOG(EVENT, LogMsg_6(BTM_TRACE | BT_TRACE_EVENT,
            "Duplicate btm_acl_created: RemBdAddr: %02x%02x%02x%02x%02x%02x", address[0], address[1], address[2],
                address[3], address[4], address[5]));
        return;
    }
    for (i = 0, link = gBtm.links; i < BTM_LINKS; i++, link++) {
        if (!link->isUsed) {
            link->isUsed = TRUE;
            link->handle = handle;
            link->role = role;
            link->oldPacketTypes = 0;
            btm_pm_sm_alloc(i);
            memcpy(link->address, address, BD_ADDR_LEN);
            if (deviceClass) {
                memcpy(link->deviceClass, deviceClass, DEV_CLASS_LEN);
            }
            if (name) {
                memcpy(link->name, name, BD_NAME_LEN);
            }
            btsnd_hcic_read_rmt_clk_offset(link->handle);
            btsnd_hcic_rmt_ver_req(link->handle);

            // Asks for the features only if they are not known
            device = btm_find_dev_by_handle(handle);
            if (device) {
                for (byte = 0; byte < sizeof(BD_FEATURES); byte++) {
                    if (device->features[byte]) {
                        memcpy(link->features, device->features, sizeof(BD_FEATURES));
                        SetUp(link);
                        return;
                    }
                }
            }
            btsnd_hcic_rmt_features_req(link->handle);
            break;
        }
    }
}

void btm_acl_removed(BD_ADDR address) {
    BtmLink* link;

    if ((link = btm_bda_to_acl(address)) != NULL) {
        link->isUsed = FALSE;
        if (gBtm.linksCallback) {
            gBtm.linksCallback(address, NULL, NULL, NULL, FALSE);
        }
        return;
    }
}

void btm_acl_device_down(void) {
    BtmLink* link = gBtm.links;
    u16 i;

    for (i = 0; i < BTM_LINKS; i++, link++) {
        if (link->isUsed) {
            l2c_link_hci_disc_comp(link->handle, ERROR_HARDWARE);
        }
    }
}

// The link has to be awake and without encryption before the change
u8 BTM_SwitchRole(BD_ADDR address, u8 role, BtmCallback callback) {
    BtmLink* link;
    BtmDevice* device = NULL;
    u8 hasVoice;
    u8 status;
    u8 mode;
    BtmPowerMode power;

    if (!BTM_HAS_SWITCH(gBtm.controller.features)) {
        return BTM_NOT_SUPPORTED;
    }
    if ((link = btm_bda_to_acl(address)) == NULL) {
        return BTM_BAD_ADDRESS;
    }
    if (link->role == role) {
        return BTM_OK;
    }
    hasVoice = btm_is_sco_active_by_bdaddr(address);
    if (hasVoice == TRUE) {
        return BTM_NO_MEMORY;
    }
    if (link->switchState != BTM_SWITCH_NONE) {
        BTM_LOG(DEBUG, LogMsg_0(BTM_TRACE | BT_TRACE_DEBUG,
            "Role change request declined since the previous request for this device is not completed "));
        return BTM_IS_BUSY;
    }
    memset(&gBtm.controller.switchEnd, 0, sizeof(gBtm.controller.switchEnd));
    if ((status = BTM_ReadPowerMode(link->address, &mode)) != BTM_OK) {
        return status;
    }
    if (mode == BTM_POWER_PARK || mode == BTM_POWER_SNIFF) {
        power.mode = BTM_POWER_ACTIVE;
        if ((status = BTM_SetPowerMode(BTM_POWER_ONLY_ID, link->address, &power)) != BTM_STARTED) {
            return BTM_BAD_MODE;
        }
        link->switchState = BTM_SWITCH_WAIT_MODE;
    } else if (((device = btm_find_dev(address)) != NULL) && device->flags & BTM_DEVICE_ENCRYPTED) {
        if (!btsnd_hcic_set_conn_encrypt(link->handle, FALSE)) {
            return BTM_NO_MEMORY;
        }
        link->switchState = BTM_SWITCH_ENCRYPTION_OFF;
    } else {
        if (!btsnd_hcic_switch_role(address, role)) {
            return BTM_NO_MEMORY;
        }
        link->switchState = BTM_SWITCH_IN_PROGRESS;
    }
    memcpy(gBtm.controller.switchEnd.address, address, BD_ADDR_LEN);
    gBtm.controller.switchEnd.role = role;
    gBtm.controller.switchCallback = callback;
    return BTM_STARTED;
}

void btm_acl_encrypt_change(u16 handle, u8 status, u8 isOn) {
    BtmLink* link;
    u8 i;

    i = btm_handle_to_acl_index(handle);
    if (i < BTM_LINKS) {
        link = &gBtm.links[i];
    } else {
        return;
    }
    if (link->switchState == BTM_SWITCH_ENCRYPTION_OFF) {
        if (isOn) {
            link->switchState = BTM_SWITCH_NONE;
        } else {
            link->switchState = BTM_SWITCH_STARTED;
        }
        if (!btsnd_hcic_switch_role(link->address, !link->role)) {
            link->switchState = BTM_SWITCH_NONE;
            if (gBtm.controller.switchCallback) {
                gBtm.controller.switchCallback(&gBtm.controller.switchEnd.status);
                gBtm.controller.switchCallback = NULL;
            }
        }
    } else if (link->switchState == BTM_SWITCH_ENCRYPTION_ON) {
        link->switchState = BTM_SWITCH_NONE;
        if (gBtm.controller.switchCallback) {
            gBtm.controller.switchCallback(&gBtm.controller.switchEnd.status);
            gBtm.controller.switchCallback = NULL;
        }
    }
}

u8 BTM_SetLinkPolicy(BD_ADDR address, u16* policy) {
    BtmLink* link;
    u8* features = BTM_ReadLocalFeatures();

    if (*policy != 0) {
        if (*policy & BTM_POLICY_SWITCH && !BTM_HAS_SWITCH(features)) {
            *policy &= ~BTM_POLICY_SWITCH;
            BTM_LOG(API, LogMsg_1(BTM_TRACE | BT_TRACE_API, "BTM_SetLinkPolicy switch not supported (settings: 0x%04x)",
                *policy));
        }
        if (*policy & BTM_POLICY_HOLD && !BTM_HAS_HOLD(features)) {
            *policy &= ~BTM_POLICY_HOLD;
            BTM_LOG(API, LogMsg_1(BTM_TRACE | BT_TRACE_API, "BTM_SetLinkPolicy hold not supported (settings: 0x%04x)",
                *policy));
        }
        if (*policy & BTM_POLICY_SNIFF && !BTM_HAS_SNIFF(features)) {
            *policy &= ~BTM_POLICY_SNIFF;
            BTM_LOG(API, LogMsg_1(BTM_TRACE | BT_TRACE_API, "BTM_SetLinkPolicy sniff not supported (settings: 0x%04x)",
                *policy));
        }
        if (*policy & BTM_POLICY_PARK && !BTM_HAS_PARK(features)) {
            *policy &= ~BTM_POLICY_PARK;
            BTM_LOG(API, LogMsg_1(BTM_TRACE | BT_TRACE_API, "BTM_SetLinkPolicy park not supported (settings: 0x%04x)",
                *policy));
        }
    }
    if ((link = btm_bda_to_acl(address)) != NULL) {
        return btsnd_hcic_write_policy_set(link->handle, *policy) ? BTM_STARTED : BTM_NO_MEMORY;
    }
    return BTM_BAD_ADDRESS;
}

void BTM_SetDefaultLinkPolicy(u16 policy) {
    gBtm.linkPolicy = policy;
}

u8 BTM_ReadLinkPolicy(BD_ADDR address, BtmCallback callback) {
    BtmLink* link;

    BTM_LOG(API, LogMsg_6(BTM_TRACE | BT_TRACE_API, "BTM_ReadLinkPolicy: RemBdAddr: %02x%02x%02x%02x%02x%02x",
        address[0], address[1], address[2], address[3], address[4], address[5]));
    if (gBtm.controller.policyCallback) {
        return BTM_IS_BUSY;
    }
    if ((link = btm_bda_to_acl(address)) != NULL) {
        btu_start_timer(&gBtm.controller.policyTimer, BTU_TIMER_ACL, REPLY_TIME);
        gBtm.controller.policyCallback = callback;
        if (!btsnd_hcic_read_policy_set(link->handle)) {
            gBtm.controller.policyCallback = NULL;
            btu_stop_timer(&gBtm.controller.policyTimer);
            return BTM_NO_MEMORY;
        }
        return BTM_STARTED;
    }
    return BTM_BAD_ADDRESS;
}

void btm_read_link_policy_complete(u8* data) {
    BtmCallback callback = gBtm.controller.policyCallback;
    PolicyResult result;
    u16 handle;
    BtmLink* link = gBtm.links;
    u16 i;

    btu_stop_timer(&gBtm.controller.policyTimer);
    gBtm.controller.policyCallback = NULL;
    if (callback) {
        BT_GET8(data, result.hciStatus);
        if (result.hciStatus == HCI_OK) {
            result.status = BTM_OK;
            BT_GET16(data, handle);
            BT_GET16(data, result.policy);
            for (i = 0; i < BTM_LINKS; i++, link++) {
                if (link->isUsed && handle == link->handle) {
                    memcpy(result.address, link->address, BD_ADDR_LEN);
                    break;
                }
            }
        } else {
            result.status = BTM_FAILED;
        }
        callback(&result);
    }
}

u8 BTM_SetLinkSuperTout(BD_ADDR address, u16 timeout) {
    BtmLink* link;

    if ((link = btm_bda_to_acl(address)) != NULL) {
        link->timeout = timeout;
        if (link->role == ROLE_MASTER) {
            if (!btsnd_hcic_write_link_super_tout(link->handle, timeout)) {
                return BTM_NO_MEMORY;
            }
            return BTM_STARTED;
        } else {
            return BTM_OK;
        }
    }
    return BTM_BAD_ADDRESS;
}

u8 btm_set_packet_types(BtmLink* link, u16 types) {
    u16 result = PACKET_TYPES & types & gBtm.packetTypes;

    if (gBtm.controller.version.hci_version >= VERSION_2_0) {
        result |= (types & PACKET_LIMITS) | (gBtm.packetTypes & PACKET_LIMITS);
    } else {
        result &= ~PACKET_LIMITS;
    }
    BTM_LOG(EVENT, LogMsg_1(BTM_TRACE | BT_TRACE_EVENT, "SetPacketType Mask -> 0x%04x", result));
    if (!btsnd_hcic_change_conn_type(link->handle, result)) {
        return BTM_NO_MEMORY;
    }
    link->packetTypes = result;
    return BTM_STARTED;
}

void btm_read_remote_version_complete(u8* data) {
    BtmLink* link = gBtm.links;
    u8 status;
    u16 handle;
    int i;

    BT_GET8(data, status);
    if (status == HCI_OK) {
        BT_GET16(data, handle);
        for (i = 0; i < BTM_LINKS; i++, link++) {
            if (link->isUsed && link->handle == handle) {
                BT_GET8(data, link->version);
                BT_GET16(data, link->manufacturer);
                BT_GET16(data, link->subversion);
                break;
            }
        }
    }
}

void btm_read_remote_features_complete(u8* data) {
    BtmLink* link = gBtm.links;
    BtmDevice* device;
    u8 status;
    u16 handle;
    int i;
    int byte;

    BT_GET8(data, status);
    if (status == HCI_OK) {
        BT_GET16(data, handle);
        for (i = 0; i < BTM_LINKS; i++, link++) {
            if (link->isUsed && link->handle == handle) {
                for (byte = 0; byte < (int)sizeof(BD_FEATURES); byte++) {
                    BT_GET8(data, link->features[byte]);
                }
                device = btm_find_dev_by_handle(handle);
                if (device != NULL) {
                    memcpy(device->features, link->features, sizeof(BD_FEATURES));
                }
                SetUp(link);
                break;
            }
        }
    }
}

static void SetUp(BtmLink* link) {
    btm_set_packet_types(link, gBtm.packetTypes);
    if (gBtm.linkPolicy) {
        BTM_SetLinkPolicy(link->address, &gBtm.linkPolicy);
    }
    BTM_SetLinkSuperTout(link->address, gBtm.linkTimeout);
    if (gBtm.linksCallback) {
        gBtm.linksCallback(link->address, link->deviceClass, link->name, link->features, TRUE);
    }
}

void BTM_SetDefaultLinkSuperTout(u16 timeout) {
    gBtm.linkTimeout = timeout;
}

u8 BTM_IsAclConnectionUp(BD_ADDR address) {
    BtmLink* link;

    BTM_LOG(API, LogMsg_6(BTM_TRACE | BT_TRACE_API, "BTM_ReadClockOffset: RemBdAddr: %02x%02x%02x%02x%02x%02x",
        address[0], address[1], address[2], address[3], address[4], address[5]));
    link = btm_bda_to_acl(address);
    if (link != NULL) {
        return TRUE;
    }
    return FALSE;
}

u16 BTM_GetNumAclLinks(void) {
    BtmLink* link = gBtm.links;
    u16 i;
    u16 count;

    for (i = count = 0; i < BTM_LINKS; i++, link++) {
        if (link->isUsed) {
            count++;
        }
    }
    return count;
}

u16 btm_get_acl_disc_reason_code(void) {
    u8 reason = gBtm.reason;
    return reason;
}

u16 BTM_GetHCIConnHandle(BD_ADDR address) {
    BtmLink* link;

    if ((link = btm_bda_to_acl(address)) != NULL) {
        return link->handle;
    }
    return HCI_NO_HANDLE;
}

void btm_process_clk_off_comp_evt(u16 handle, u16 clockOffset) {
    u8 i;

    if ((i = btm_handle_to_acl_index(handle)) < BTM_LINKS) {
        gBtm.links[i].clockOffset = clockOffset;
    }
}

void btm_acl_role_changed(u8 status, BD_ADDR address, u8 role) {
    u8* device = address ? address : gBtm.connectAddress;
    BtmLink* link = btm_bda_to_acl(device);
    BtmSwitchEnd* end = &gBtm.controller.switchEnd;

    if (!link) {
        return;
    }
    end->status = status;
    if (status == HCI_OK) {
        end->role = role;
        memcpy(end->address, device, BD_ADDR_LEN);
        link->role = role;
    }
    if (address) {
        BTM_SetLinkSuperTout(link->address, link->timeout);
    }
    if (link->switchState == BTM_SWITCH_STARTED && btsnd_hcic_set_conn_encrypt(link->handle, TRUE)) {
        link->switchState = BTM_SWITCH_ENCRYPTION_ON;
        return;
    }
    if (link && link->switchState == BTM_SWITCH_IN_PROGRESS) {
        link->switchState = BTM_SWITCH_NONE;
    }
    if (gBtm.controller.switchCallback) {
        gBtm.controller.switchCallback(end);
        gBtm.controller.switchCallback = NULL;
    }
    BTM_LOG(EVENT, LogMsg_2(BTM_TRACE | BT_TRACE_EVENT, "Role Switch Event: new_role 0x%02x, HCI Status 0x%02x",
        end->role, end->status));
}

void btm_acl_timeout(BtTimer* timer) {
    u32 type = timer->param;

    if (type == TIMER_POLICY) {
        BtmCallback callback = gBtm.controller.policyCallback;
        PolicyResult result;

        result.status = BTM_FAILED;
        result.policy = 0;
        gBtm.controller.policyCallback = NULL;
        if (callback) {
            callback(&result);
        }
    }
}

u16 btm_get_max_packet_size(BD_ADDR address) {
    BtmLink* link = btm_bda_to_acl(address);
    u16 types = 0;
    u16 size = 0;

    if (link) {
        types = link->packetTypes;
    } else if (memcmp(gBtm.controller.address, address, BD_ADDR_LEN) == 0) {
        types = gBtm.packetTypes;
    }
    if (types) {
        if (!(types & BTM_PACKET_NO_3_DH5)) {
            size = 1021;
        } else if (!(types & BTM_PACKET_NO_2_DH5)) {
            size = 679;
        } else if (!(types & BTM_PACKET_NO_3_DH3)) {
            size = 552;
        } else if (types & BTM_PACKET_DH5) {
            size = 339;
        } else if (!(types & BTM_PACKET_NO_2_DH3)) {
            size = 367;
        } else if (types & BTM_PACKET_DM5) {
            size = 224;
        } else if (types & BTM_PACKET_DH3) {
            size = 183;
        } else if (types & BTM_PACKET_DM3) {
            size = 121;
        } else if (!(types & BTM_PACKET_NO_3_DH1)) {
            size = 83;
        } else if (!(types & BTM_PACKET_NO_2_DH1)) {
            size = 54;
        } else if (types & BTM_PACKET_DH1) {
            size = 27;
        } else if (types & BTM_PACKET_DM1) {
            size = 17;
        }
    }
    if (size == 1021 && gBtu.aclDataSize == 1017) {
        size = 1017;
    }
    return size;
}

u8 BTM_AclRegisterForChanges(BtmLinksCallback callback) {
    if (!callback) {
        gBtm.linksCallback = NULL;
    } else if (gBtm.linksCallback) {
        return BTM_IS_BUSY;
    } else {
        gBtm.linksCallback = callback;
    }
    return BTM_OK;
}

u8 BTM_SetQoS(BD_ADDR address, L2cFlow* flow, BtmCallback callback) {
    BtmLink* link;

    BTM_LOG(API, LogMsg_6(BTM_TRACE | BT_TRACE_API, "BTM_SetQoS: BdAddr: %02x%02x%02x%02x%02x%02x",
        address[0], address[1], address[2], address[3], address[4], address[5]));
    if (gBtm.controller.qosCallback) {
        return BTM_IS_BUSY;
    }
    if ((link = btm_bda_to_acl(address)) != NULL) {
        btu_start_timer(&gBtm.controller.qosTimer, BTU_TIMER_ACL, REPLY_TIME);
        gBtm.controller.qosCallback = callback;
        if (!btsnd_hcic_qos_setup(link->handle, flow->flags, flow->type, flow->tokenRate, flow->peakBandwidth,
                                  flow->latency, flow->delayVariation)) {
            gBtm.controller.qosCallback = NULL;
            btu_stop_timer(&gBtm.controller.qosTimer);
            return BTM_NO_MEMORY;
        }
        return BTM_STARTED;
    }
    return BTM_BAD_ADDRESS;
}

void btm_qos_setup_complete(u8 status, u16 handle, L2cFlow* flow) {
    BtmCallback callback = gBtm.controller.qosCallback;
    QosResult result;

    btu_stop_timer(&gBtm.controller.qosTimer);
    gBtm.controller.qosCallback = NULL;
    if (callback) {
        result.status = status;
        result.handle = handle;
        if (flow) {
            result.flow.flags = flow->flags;
            result.flow.type = flow->type;
            result.flow.tokenRate = flow->tokenRate;
            result.flow.peakBandwidth = flow->peakBandwidth;
            result.flow.latency = flow->latency;
            result.flow.delayVariation = flow->delayVariation;
        }
        BTM_LOG(DEBUG, LogMsg_1(BTM_TRACE | BT_TRACE_DEBUG, "BTM: p_flow->delay_variation: 0x%02x",
            flow->delayVariation));
        callback(&result);
    }
}

u8 BTM_ReadRSSI(BD_ADDR address, BtmCallback callback) {
    BtmLink* link;

    BTM_LOG(API, LogMsg_6(BTM_TRACE | BT_TRACE_API, "BTM_ReadRSSI: RemBdAddr: %02x%02x%02x%02x%02x%02x",
        address[0], address[1], address[2], address[3], address[4], address[5]));
    if (gBtm.controller.rssiCallback) {
        return BTM_IS_BUSY;
    }
    if ((link = btm_bda_to_acl(address)) != NULL) {
        btu_start_timer(&gBtm.controller.rssiTimer, BTU_TIMER_ACL, REPLY_TIME);
        gBtm.controller.rssiCallback = callback;
        if (!btsnd_hcic_read_rssi(link->handle)) {
            gBtm.controller.rssiCallback = NULL;
            btu_stop_timer(&gBtm.controller.rssiTimer);
            return BTM_NO_MEMORY;
        }
        return BTM_STARTED;
    }
    return BTM_BAD_ADDRESS;
}

u8 BTM_ReadLinkQuality(BD_ADDR address, BtmCallback callback) {
    BtmLink* link;

    BTM_LOG(API, LogMsg_6(BTM_TRACE | BT_TRACE_API, "BTM_ReadLinkQuality: RemBdAddr: %02x%02x%02x%02x%02x%02x",
        address[0], address[1], address[2], address[3], address[4], address[5]));
    if (gBtm.controller.qualityCallback) {
        return BTM_IS_BUSY;
    }
    if ((link = btm_bda_to_acl(address)) != NULL) {
        btu_start_timer(&gBtm.controller.qualityTimer, BTU_TIMER_ACL, REPLY_TIME);
        gBtm.controller.qualityCallback = callback;
        if (!btsnd_hcic_get_link_quality(link->handle)) {
            btu_stop_timer(&gBtm.controller.qualityTimer);
            gBtm.controller.qualityCallback = NULL;
            return BTM_NO_MEMORY;
        }
        return BTM_STARTED;
    }
    return BTM_BAD_ADDRESS;
}

void btm_read_rssi_complete(u8* data) {
    BtmCallback callback = gBtm.controller.rssiCallback;
    SignalResult result;
    u16 handle;
    BtmLink* link = gBtm.links;
    u16 i;

    btu_stop_timer(&gBtm.controller.rssiTimer);
    gBtm.controller.rssiCallback = NULL;
    if (callback) {
        BT_GET8(data, result.hciStatus);
        if (result.hciStatus == HCI_OK) {
            result.status = BTM_OK;
            BT_GET16(data, handle);
            BT_GET8(data, result.rssi);
            BTM_LOG(EVENT, LogMsg_2(BTM_TRACE | BT_TRACE_EVENT, "BTM RSSI Complete: rssi %d, hci status 0x%02x",
                result.rssi, result.hciStatus));
            for (i = 0; i < BTM_LINKS; i++, link++) {
                if (link->isUsed && handle == link->handle) {
                    memcpy(result.address, link->address, BD_ADDR_LEN);
                    break;
                }
            }
        } else {
            result.status = BTM_FAILED;
        }
        callback(&result);
    }
}

// Stops the timer of the signal and not its own
void btm_read_link_quality_complete(u8* data) {
    BtmCallback callback = gBtm.controller.qualityCallback;
    QualityResult result;
    u16 handle;
    BtmLink* link = gBtm.links;
    u16 i;

    btu_stop_timer(&gBtm.controller.rssiTimer);
    gBtm.controller.qualityCallback = NULL;
    if (callback) {
        BT_GET8(data, result.hciStatus);
        if (result.hciStatus == HCI_OK) {
            result.status = BTM_OK;
            BT_GET16(data, handle);
            BT_GET8(data, result.quality);
            BTM_LOG(EVENT, LogMsg_2(BTM_TRACE | BT_TRACE_EVENT,
                "BTM Link Quality Complete: Link Quality %d, hci status 0x%02x", result.quality, result.hciStatus));
            for (i = 0; i < BTM_LINKS; i++, link++) {
                if (link->isUsed && handle == link->handle) {
                    memcpy(result.address, link->address, BD_ADDR_LEN);
                    break;
                }
            }
        } else {
            result.status = BTM_FAILED;
        }
        callback(&result);
    }
}

u8 btm_remove_acl(BD_ADDR address) {
    if (!btsnd_hcic_disconnect(BTM_GetHCIConnHandle(address), HCI_ERROR_USER_ENDED)) {
        return BTM_NO_MEMORY;
    }
    return BTM_OK;
}

// While there is voice, the data goes in small packets
void btm_chg_all_acl_pkt_types(u8 isVoiceStarting) {
    BtmLink* link = gBtm.links;
    u8 i;
    u8 mode;
    BtmPowerMode power;
    u16 types;

    if (isVoiceStarting) {
        for (i = 0; i < BTM_LINKS; i++, link++) {
            if (link->isUsed) {
                BTM_LOG(DEBUG, LogMsg_1(BTM_TRACE | BT_TRACE_DEBUG, "btm BEFORE SCO setting to 1 slot; hci hdl 0x%x",
                    link->handle));
                link->oldPacketTypes = link->packetTypes;
                types = BTM_PACKET_DM1 | BTM_PACKET_DH1;
                if (gBtm.controller.version.hci_version >= VERSION_2_0) {
                    types |= BTM_PACKET_NO_2_DH3 | BTM_PACKET_NO_3_DH3 | BTM_PACKET_NO_2_DH5 | BTM_PACKET_NO_3_DH5;
                }
                btm_set_packet_types(link, types);
            }
        }
    } else {
        for (i = 0; i < BTM_LINKS; i++, link++) {
            if (link->isUsed && link->oldPacketTypes && BTM_ReadPowerMode(link->address, &mode) == BTM_OK) {
                if (mode == BTM_POWER_SNIFF) {
                    BTM_LOG(DEBUG, LogMsg_1(BTM_TRACE | BT_TRACE_DEBUG, "btm last SCO removed; unsniffing hci hdl 0x%x",
                        link->handle));
                    power.mode = BTM_POWER_ACTIVE;
                    BTM_SetPowerMode(BTM_POWER_ONLY_ID, link->address, &power);
                } else {
                    BTM_LOG(DEBUG, LogMsg_2(BTM_TRACE | BT_TRACE_DEBUG,
                        "btm last SCO removed; hci hdl 0x%x, types 0x%02x", link->handle, link->packetTypes));
                    btm_set_packet_types(link, link->oldPacketTypes);
                    link->oldPacketTypes = 0;
                }
            }
        }
    }
}
