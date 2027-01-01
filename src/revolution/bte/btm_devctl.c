#include "revolution/bte_l2cap_private.h"

#include <string.h>

// The controller: its start, its version and its features

#define DEFAULT_CLASS "\x00\x1f\x00"
#define DEFAULT_PAGE_TIMEOUT 0x1400
#define DEFAULT_SCAN_WINDOW 18
#define DEFAULT_SCAN_PERIOD 2048
#define RESET_TIME 4
#define REPLY_TIME 1
#define RETRIES 5
#define VERSION_2_0 3
#define MAKER_ZEEVO 18

// What each timer waits for
#define TIMER_RESET 1
#define TIMER_NAME 2
#define TIMER_POLICY 4

#define DATA_SIZE 1691
#define DATA_COUNT 20
#define VOICE_SIZE 30
#define VOICE_COUNT 10
#define DATA_HEADER_SIZE 4
#define VOICE_SETTINGS 0x3FF

#define FILTER_FOR_LINKS 2
#define ALWAYS_ACCEPT 2

enum {
    EVENT_STORED_KEYS_READ = 2,
    EVENT_STORED_KEYS_WRITTEN,
    EVENT_STORED_KEYS_DELETED,
};

typedef struct ReadKeysEnd {
    u8 event;
    u8 status;
    u16 max;
    u16 count;
} ReadKeysEnd;

typedef struct WriteKeysEnd {
    u8 event;
    u8 status;
    u8 count;
} WriteKeysEnd;

typedef struct DeleteKeysEnd {
    u8 event;
    u8 status;
    u16 count;
} DeleteKeysEnd;

static void ResetData(void);
static void StartReset(void);
static void ContinueReset(void);
static void AfterReset(void);

void btm_dev_init(void) {
    memcpy(gBtm.controller.deviceClass, (u8*)DEFAULT_CLASS, DEV_CLASS_LEN);
    gBtm.controller.pageTimeout = DEFAULT_PAGE_TIMEOUT;
    gBtm.controller.resetTimer.param = TIMER_RESET;
    gBtm.controller.nameTimer.param = TIMER_NAME;
    gBtm.controller.policyTimer.param = TIMER_POLICY;
    gBtm.packetTypes =
        BTM_PACKET_DH1 | BTM_PACKET_DM1 | BTM_PACKET_DH3 | BTM_PACKET_DM3 | BTM_PACKET_DH5 | BTM_PACKET_DM5;
    gBtm.voicePacketTypes =
        BTM_VOICE_HV1 | BTM_VOICE_HV2 | BTM_VOICE_HV3 | BTM_VOICE_EV3 | BTM_VOICE_EV4 | BTM_VOICE_EV5;
    gBtm.firstOffChannel = BTM_NO_CHANNEL;
    gBtm.lastOffChannel = BTM_NO_CHANNEL;
    StartReset();
}

// Everyone who waits for an answer gets one
static void ResetData(void) {
    BtmCallback callback;
    u8 status = BTM_WAS_RESET;

    btm_inq_db_reset();
    btm_discovery_db_reset();
    if (gBtm.controller.nameCallback) {
        callback = gBtm.controller.nameCallback;
        gBtm.controller.nameCallback = NULL;
        if (callback) {
            callback(NULL);
        }
    }
    if (gBtm.controller.policyCallback) {
        callback = gBtm.controller.policyCallback;
        gBtm.controller.policyCallback = NULL;
        if (callback) {
            callback(&status);
        }
    }
    if (gBtm.controller.rssiCallback) {
        callback = gBtm.controller.rssiCallback;
        gBtm.controller.rssiCallback = NULL;
        if (callback) {
            callback(&status);
        }
    }
}

void BTM_DeviceReset(BtmCallback callback) {
    if (!gBtm.controller.resetCallback || gBtm.controller.resetCallback == callback) {
        btm_acl_device_down();
        ResetData();
        gBtm.controller.resetCallback = callback;
        StartReset();
        btm_report_device_status(BTM_DEV_STATUS_DOWN);
    }
}

void BTM_SendHciReset(BtmCallback callback) {
    if (!gBtm.controller.resetCallback || gBtm.controller.resetCallback == callback ||
        gBtm.controller.onlyResetCallback == callback) {
        btm_acl_device_down();
        ResetData();
        gBtm.controller.onlyResetCallback = callback;
        StartReset();
        btm_report_device_status(BTM_DEV_STATUS_DOWN);
    }
}

u8 BTM_IsDeviceUp(void) {
    return gBtm.controller.state == BTM_CONTROLLER_READY;
}

u8 BTM_SetAfhChannels(u8 first, u8 last) {
    BTM_LOG(API, LogMsg_4(BTM_TRACE | BT_TRACE_API, "BTM_SetAfhChannels first: %d (%d) last: %d (%d)",
        first, gBtm.firstOffChannel, last, gBtm.lastOffChannel));
    if (!BTM_HAS_HOPPING(gBtm.controller.features) && !BTM_HAS_HOPPING_SLAVE(gBtm.controller.features) &&
        !BTM_HAS_HOPPING_MASTER(gBtm.controller.features)) {
        return BTM_NOT_SUPPORTED;
    }
    if (gBtm.firstOffChannel != first || gBtm.lastOffChannel != last) {
        if (btsnd_hcic_set_afh_channels(first, last)) {
            gBtm.firstOffChannel = first;
            gBtm.lastOffChannel = last;
        } else {
            return BTM_NO_MEMORY;
        }
    }
    return BTM_OK;
}

static void StartReset(void) {
    gBtm.controller.state = BTM_CONTROLLER_WAIT_RESET;
    gBtm.controller.retries = RETRIES;
    btu_start_timer(&gBtm.controller.resetTimer, BTU_TIMER_DEVICE, RESET_TIME);
    btsnd_hcic_reset();
}

void btm_get_hci_buf_size(void) {
    void* message;

    if (--gBtm.controller.retries == 0) {
        StartReset();
    } else {
        btu_start_timer(&gBtm.controller.resetTimer, BTU_TIMER_DEVICE, REPLY_TIME);
        if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
            btsnd_hcic_read_buffer_size(message);
        }
    }
}

void btm_get_local_version(void) {
    if (--gBtm.controller.retries == 0) {
        StartReset();
    } else {
        btu_start_timer(&gBtm.controller.resetTimer, BTU_TIMER_DEVICE, REPLY_TIME);
        btsnd_hcic_read_local_ver();
        btsnd_hcic_read_bd_addr();
        btm_pm_reset();
    }
}

void btm_get_local_features(void) {
    if (--gBtm.controller.retries == 0) {
        StartReset();
    } else {
        btu_start_timer(&gBtm.controller.resetTimer, BTU_TIMER_DEVICE, REPLY_TIME);
        btsnd_hcic_read_local_features();
    }
}

void btm_dev_timeout(BtTimer* timer) {
    u32 type = timer->param;

    if (type == TIMER_RESET) {
        switch (gBtm.controller.state) {
            case BTM_CONTROLLER_WAIT_RESET:
                StartReset();
                break;
            case BTM_CONTROLLER_AFTER_RESET:
                AfterReset();
                break;
            case BTM_CONTROLLER_WAIT_BUFFERS:
                btm_get_hci_buf_size();
                break;
            case BTM_CONTROLLER_WAIT_VERSION:
                btm_get_local_version();
                break;
        }
    } else if (type == TIMER_NAME) {
        BtmCallback callback = gBtm.controller.nameCallback;

        gBtm.controller.nameCallback = NULL;
        if (callback) {
            callback(NULL);
        }
    }
}

void btm_reset_complete(void) {
    BTM_LOG(EVENT, LogMsg_0(BTM_TRACE | BT_TRACE_EVENT, "btm_reset_complete"));
    if (gBtm.controller.onlyResetCallback) {
        BtmCallback callback = gBtm.controller.onlyResetCallback;

        gBtm.controller.onlyResetCallback = NULL;
        callback(NULL);
    } else if (gBtm.controller.state == BTM_CONTROLLER_WAIT_RESET) {
        l2cu_device_reset();
        gBtm.inquiry.inquiryWindow = DEFAULT_SCAN_WINDOW;
        gBtm.inquiry.inquiryPeriod = DEFAULT_SCAN_PERIOD;
        gBtm.inquiry.inquiryScanType = 0;
        gBtm.inquiry.pageWindow = DEFAULT_SCAN_WINDOW;
        gBtm.inquiry.pagePeriod = DEFAULT_SCAN_PERIOD;
        gBtm.inquiry.pageScanType = 0;
        AfterReset();
    }
}

static void ContinueReset(void) {
    gBtm.controller.state = BTM_CONTROLLER_WAIT_BUFFERS;
    gBtm.controller.retries = RETRIES;
    btm_get_hci_buf_size();
    BTM_SetDeviceClass(gBtm.controller.deviceClass);
    BTM_SetLocalDeviceName(gBtm.config.name);
    BTM_SetPinType(gBtm.config.isPinFixed, gBtm.config.pin, gBtm.config.pinSize);
}

static void AfterReset(void) {
    ContinueReset();
}

void btm_read_hci_buf_size_complete(u8* data, u16 size) {
    u8 status;
    u8 voiceSize;
    u16 dataCount;
    u16 voiceCount;
    u16 dataSize;

    BT_GET8(data, status);
    if (status == HCI_OK) {
        BT_GET16(data, gBtu.aclDataSize);
        BT_GET8(data, voiceSize);
        BT_GET16(data, dataCount);
        BT_GET16(data, voiceCount);
        gBtu.aclPacketSize = gBtu.aclDataSize + DATA_HEADER_SIZE;
        l2c_link_processs_num_bufs(dataCount);
        dataSize = DATA_SIZE;
        btsnd_hcic_set_host_buf_size(dataSize, VOICE_SIZE, DATA_COUNT, VOICE_COUNT);
    }
    gBtm.controller.state = BTM_CONTROLLER_WAIT_VERSION;
    gBtm.controller.retries = RETRIES;
    btm_get_local_version();
}

void btm_read_local_version_complete(u8* data, u16 size) {
    tBTM_VERSION_INFO* version = &gBtm.controller.version;
    u8 status;

    BT_GET8(data, status);
    if (status == HCI_OK) {
        BT_GET8(data, version->hci_version);
        BT_GET16(data, version->hci_revision);
        BT_GET8(data, version->lmp_version);
        BT_GET16(data, version->manufacturer);
        BT_GET16(data, version->lmp_subversion);
    }
    gBtm.controller.state = BTM_CONTROLLER_WAIT_FEATURES;
    gBtm.controller.retries = RETRIES;
    btm_get_local_features();
}

// The last step: now the controller is ready
void btm_read_local_features_complete(u8* data, u16 size) {
    BtmController* controller = &gBtm.controller;
    BtmCallback callback = controller->resetCallback;
    u8 status;
    u16 i;
    u8 last;
    u8 first;

    controller->resetCallback = NULL;
    BT_GET8(data, status);
    if (status != HCI_OK) {
        return;
    }
    controller->state = BTM_CONTROLLER_READY;
    for (i = 0; i < sizeof(BD_FEATURES); i++) {
        BT_GET8(data, controller->features[i]);
    }

    gBtm.packetTypes = BTM_PACKET_DH1 | BTM_PACKET_DM1;
    if (BTM_HAS_3_SLOTS(controller->features)) {
        gBtm.packetTypes |= BTM_PACKET_DH3 | BTM_PACKET_DM3;
    }
    if (BTM_HAS_5_SLOTS(controller->features)) {
        gBtm.packetTypes |= BTM_PACKET_DH5 | BTM_PACKET_DM5;
    }
    if (gBtm.controller.version.hci_version >= VERSION_2_0) {
        if (!BTM_HAS_2_MBPS(controller->features)) {
            gBtm.packetTypes |= BTM_PACKET_NO_2_DH1 | BTM_PACKET_NO_2_DH3 | BTM_PACKET_NO_2_DH5;
        }
        if (!BTM_HAS_3_MBPS(controller->features)) {
            gBtm.packetTypes |= BTM_PACKET_NO_3_DH1 | BTM_PACKET_NO_3_DH3 | BTM_PACKET_NO_3_DH5;
        }
        if (BTM_HAS_2_MBPS(controller->features) || BTM_HAS_3_MBPS(controller->features)) {
            if (!BTM_HAS_FAST_3_SLOTS(controller->features)) {
                gBtm.packetTypes |= BTM_PACKET_NO_2_DH3 | BTM_PACKET_NO_3_DH3;
            }
            if (!BTM_HAS_FAST_5_SLOTS(controller->features)) {
                gBtm.packetTypes |= BTM_PACKET_NO_2_DH5 | BTM_PACKET_NO_3_DH5;
            }
        }
    }
    BTM_LOG(DEBUG, LogMsg_1(BTM_TRACE | BT_TRACE_DEBUG, "Local supported ACL packet types: 0x%04x", gBtm.packetTypes));

    gBtm.voicePacketTypes = 0;
    gBtm.voice.isSupported = FALSE;
    if (BTM_HAS_VOICE(controller->features)) {
        gBtm.voicePacketTypes = BTM_VOICE_HV1;
        if (BTM_HAS_HV2(controller->features)) {
            gBtm.voicePacketTypes |= BTM_VOICE_HV2;
        }
        if (BTM_HAS_HV3(controller->features)) {
            gBtm.voicePacketTypes |= BTM_VOICE_HV3;
        }
    }
    if (BTM_HAS_EV3(controller->features)) {
        gBtm.voicePacketTypes |= BTM_VOICE_EV3;
    }
    if (BTM_HAS_EV4(controller->features)) {
        gBtm.voicePacketTypes |= BTM_VOICE_EV4;
    }
    if (BTM_HAS_EV5(controller->features)) {
        gBtm.voicePacketTypes |= BTM_VOICE_EV5;
    }
    if (gBtm.voicePacketTypes & BTM_VOICE_EXTENDED) {
        gBtm.voice.isSupported = TRUE;
        if (BTM_HAS_VOICE_2_MBPS(controller->features)) {
            if (!BTM_HAS_FAST_VOICE_3_SLOTS(controller->features)) {
                gBtm.voicePacketTypes |= BTM_VOICE_NO_2_EV5;
            }
        } else {
            gBtm.voicePacketTypes |= BTM_VOICE_NO_2_EV3 | BTM_VOICE_NO_2_EV5;
        }
        if (BTM_HAS_VOICE_3_MBPS(controller->features)) {
            if (!BTM_HAS_FAST_VOICE_3_SLOTS(controller->features)) {
                gBtm.voicePacketTypes |= BTM_VOICE_NO_3_EV5;
            }
        } else {
            gBtm.voicePacketTypes |= BTM_VOICE_NO_3_EV3 | BTM_VOICE_NO_3_EV5;
        }
    }
    BTM_LOG(DEBUG, LogMsg_1(BTM_TRACE | BT_TRACE_DEBUG, "Local supported SCO packet types: 0x%04x",
        gBtm.voicePacketTypes));

    if (BTM_HAS_SWITCH(controller->features)) {
        gBtm.linkPolicy |= BTM_POLICY_SWITCH;
    } else {
        gBtm.linkPolicy &= ~BTM_POLICY_SWITCH;
    }
    if (BTM_HAS_HOLD(controller->features)) {
        gBtm.linkPolicy |= BTM_POLICY_HOLD;
    } else {
        gBtm.linkPolicy &= ~BTM_POLICY_HOLD;
    }
    if (BTM_HAS_SNIFF(controller->features)) {
        gBtm.linkPolicy |= BTM_POLICY_SNIFF;
    } else {
        gBtm.linkPolicy &= ~BTM_POLICY_SNIFF;
    }
    if (BTM_HAS_PARK(controller->features)) {
        gBtm.linkPolicy |= BTM_POLICY_PARK;
    } else {
        gBtm.linkPolicy &= ~BTM_POLICY_PARK;
    }
    btm_sec_dev_reset();
    if (gBtm.lastOffChannel != BTM_NO_CHANNEL) {
        last = gBtm.lastOffChannel;
        first = gBtm.firstOffChannel;
        gBtm.lastOffChannel = BTM_NO_CHANNEL;
        gBtm.firstOffChannel = BTM_NO_CHANNEL;
        BTM_SetAfhChannels(first, last);
    }
    if (BTM_HAS_INQUIRY_SIGNAL(controller->features)) {
        BTM_SetInquiryMode(1);
    }
    BTM_SetPageScanType(1);
    BTM_SetInquiryScanType(1);
    btm_report_device_status(BTM_DEV_STATUS_UP);
    if (callback) {
        callback(NULL);
    }
}

u8 BTM_SetLocalDeviceName(char* name) {
    void* message;
    u8* copy;

    if (!name) {
        return BTM_BAD_VALUE;
    }
    if (gBtm.controller.state == BTM_CONTROLLER_WAIT_RESET || gBtm.controller.state == BTM_CONTROLLER_AFTER_RESET) {
        return BTM_WAS_RESET;
    }
    if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
        copy = (u8*)gBtm.config.name;
        if (copy != (u8*)name) {
            memset(gBtm.config.name, 0, sizeof(gBtm.config.name));
            strncpy(gBtm.config.name, name, sizeof(gBtm.config.name) - 1);
        }
        btsnd_hcic_change_name(message, copy);
        return BTM_STARTED;
    } else {
        return BTM_NO_MEMORY;
    }
}

void btm_read_local_name_complete(u8* data, u16 size) {
    BtmCallback callback = gBtm.controller.nameCallback;
    u8 status;

    btu_stop_timer(&gBtm.controller.nameTimer);
    gBtm.controller.nameCallback = NULL;
    if (callback) {
        BT_GET8(data, status);
        if (status == HCI_OK) {
            callback(data);
        } else {
            callback(NULL);
        }
    }
}

u8 BTM_ReadLocalDeviceAddr(BtmCallback callback) {
    if (callback) {
        callback(gBtm.controller.address);
    }
    return BTM_OK;
}

void btm_read_local_addr_complete(u8* data, u16 size) {
    u8 status;

    BT_GET8(data, status);
    if (status == HCI_OK) {
        BT_GET_ADDRESS(data, gBtm.controller.address);
    }
}

u8 BTM_ReadLocalVersion(tBTM_VERSION_INFO* version) {
    if (gBtm.controller.state < BTM_CONTROLLER_WAIT_FEATURES) {
        return BTM_WAS_RESET;
    }
    *version = gBtm.controller.version;
    return BTM_OK;
}

u8 BTM_SetDeviceClass(DEV_CLASS deviceClass) {
    void* message;

    memcpy(gBtm.controller.deviceClass, deviceClass, DEV_CLASS_LEN);
    if (gBtm.controller.state == BTM_CONTROLLER_WAIT_RESET || gBtm.controller.state == BTM_CONTROLLER_AFTER_RESET) {
        return BTM_WAS_RESET;
    }
    if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
        btsnd_hcic_write_dev_class(message, deviceClass);
        return BTM_OK;
    }
    return BTM_NO_MEMORY;
}

u8* BTM_ReadDeviceClass(void) {
    return gBtm.controller.deviceClass;
}

u8* BTM_ReadLocalFeatures(void) {
    return gBtm.controller.features;
}

tBTM_DEV_STATUS_CB* BTM_RegisterForDeviceStatusNotif(tBTM_DEV_STATUS_CB* callback) {
    tBTM_DEV_STATUS_CB* old = gBtm.controller.statusCallback;

    gBtm.controller.statusCallback = callback;
    return old;
}

u8 BTM_VendorSpecificCommand(u16 command, u8 size, u8* bytes, tBTM_VSC_CMPL_CB* callback) {
    void* message;

    BTM_LOG(EVENT, LogMsg_2(BTM_TRACE | BT_TRACE_EVENT, "BTM: BTM_VendorSpecificCommand: Opcode: 0x%04X, ParamLen: %i.",
        command, size));
    if (gBtm.controller.isCommandBusy) {
        BTM_LOG(EVENT, LogMsg_0(BTM_TRACE | BT_TRACE_EVENT,
            "BTM: Unable to send vendor specific command (controller is busy)."));
        return BTM_IS_BUSY;
    }
    if ((message = GKI_getbuf(sizeof(BT_HDR) + size + HCI_COMMAND_HEADER_SIZE)) != NULL) {
        gBtm.controller.commandCallback = (BtmCallback)callback;
        if (callback) {
            gBtm.controller.isCommandBusy = TRUE;
        }
        btsnd_hcic_vendor_spec_cmd(message, command, size, bytes);
        if (callback) {
            return BTM_STARTED;
        } else {
            return BTM_OK;
        }
    } else {
        return BTM_NO_MEMORY;
    }
}

void btm_vsc_complete(u8* data, u16 command, u16 size) {
    BtmCallback callback = gBtm.controller.commandCallback;
    tBTM_VSC_CMPL result;
    u8* copy = result.param_buf;

    gBtm.controller.isCommandBusy = FALSE;
    gBtm.controller.commandCallback = NULL;
    if (callback) {
        result.opcode = command;
        result.param_len = size;
        memcpy(copy, data, size);
        callback(&result);
    }
}

u8 BTM_RegisterForVSEvents(tBTM_VS_EVT_CB* callback) {
    if (gBtm.controller.vendorCallback && callback) {
        return BTM_IS_BUSY;
    }
    gBtm.controller.vendorCallback = callback;
    return BTM_OK;
}

void btm_vendor_specific_evt(u8* data, u8 size) {
    BtmController* controller = &gBtm.controller;

    if (controller->version.manufacturer != MAKER_ZEEVO) {
        BTM_LOG(EVENT, LogMsg_0(BTM_TRACE | BT_TRACE_EVENT,
            "BTM Event: Received a vendor specific event from controller"));
    }
    controller->commandCallback = NULL;
    controller->isCommandBusy = FALSE;
    if (controller->vendorCallback) {
        controller->vendorCallback(size, data);
    }
}

u8 BTM_WritePageTimeout(u16 timeout) {
    void* message;

    BTM_LOG(EVENT, LogMsg_1(BTM_TRACE | BT_TRACE_EVENT, "BTM: BTM_WritePageTimeout: Timeout: %d.", timeout));
    gBtm.controller.pageTimeout = timeout * 625 / 1000;
    if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
        btsnd_hcic_write_page_tout(message, timeout);
        return BTM_OK;
    } else {
        return BTM_NO_MEMORY;
    }
}

u8 BTM_WriteVoiceSettings(u16 settings) {
    void* message;

    BTM_LOG(EVENT, LogMsg_1(BTM_TRACE | BT_TRACE_EVENT, "BTM: BTM_WriteVoiceSettings: Settings: 0x%04x.", settings));
    if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
        btsnd_hcic_write_voice_settings(message, settings & VOICE_SETTINGS);
        return BTM_OK;
    } else {
        return BTM_NO_MEMORY;
    }
}

u8 BTM_EnableTestMode(void) {
    void* message;
    u8 answer;

    BTM_LOG(EVENT, LogMsg_0(BTM_TRACE | BT_TRACE_EVENT, "BTM: BTM_EnableTestMode"));
    if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
        answer = ALWAYS_ACCEPT;
        btsnd_hcic_set_event_filter(message, FILTER_FOR_LINKS, 0, &answer, sizeof(answer));
    } else {
        return BTM_NO_MEMORY;
    }
    if (BTM_SetConnectability(1, DEFAULT_SCAN_WINDOW, DEFAULT_SCAN_PERIOD) != BTM_OK) {
        return BTM_NO_MEMORY;
    }
    if (BTM_SetDiscoverability(2, DEFAULT_SCAN_WINDOW, DEFAULT_SCAN_PERIOD) != BTM_OK) {
        return BTM_NO_MEMORY;
    }
    if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
        btsnd_hcic_enable_test_mode(message);
        return BTM_OK;
    } else {
        return BTM_NO_MEMORY;
    }
}

u8 BTM_ReadStoredLinkKey(BD_ADDR address, BtmCallback callback) {
    void* message;
    BD_ADDR none;
    u8 isAll = FALSE;

    if (gBtm.controller.storedKeyCallback) {
        return BTM_IS_BUSY;
    }
    if (!address) {
        isAll = TRUE;
        address = none;
    }
    BTM_LOG(EVENT, LogMsg_1(BTM_TRACE | BT_TRACE_EVENT, "BTM: BTM_ReadStoredLinkKey: Read_All: %s",
        (u32)(isAll ? "TRUE" : "FALSE")));
    if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
        gBtm.controller.storedKeyCallback = callback;
        btsnd_hcic_read_stored_key(message, address, isAll);
        return BTM_OK;
    } else {
        return BTM_NO_MEMORY;
    }
}

u8 BTM_WriteStoredLinkKey(u8 count, BD_ADDR* addresses, LINK_KEY* keys, BtmCallback callback) {
    void* message;

    if (gBtm.controller.storedKeyCallback) {
        return BTM_IS_BUSY;
    }
    BTM_LOG(EVENT, LogMsg_1(BTM_TRACE | BT_TRACE_EVENT, "BTM: BTM_WriteStoredLinkKey: num_keys: %d", count));
    if (count > HCI_MAX_COMMAND_KEYS) {
        count = HCI_MAX_COMMAND_KEYS;
    }
    if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
        gBtm.controller.storedKeyCallback = callback;
        btsnd_hcic_write_stored_key(message, count, addresses, keys);
        return BTM_OK;
    } else {
        return BTM_NO_MEMORY;
    }
}

u8 BTM_DeleteStoredLinkKey(BD_ADDR address, BtmCallback callback) {
    BD_ADDR none;
    u8 isAll = FALSE;

    if (gBtm.controller.storedKeyCallback) {
        return BTM_IS_BUSY;
    }
    if (!address) {
        isAll = TRUE;
        address = none;
    }
    BTM_LOG(EVENT, LogMsg_1(BTM_TRACE | BT_TRACE_EVENT, "BTM: BTM_DeleteStoredLinkKey: delete_all_flag: %s",
        (u32)(isAll ? "TRUE" : "FALSE")));
    gBtm.controller.storedKeyCallback = callback;
    if (!btsnd_hcic_delete_stored_key(address, isAll)) {
        return BTM_NO_MEMORY;
    } else {
        return BTM_OK;
    }
}

void btm_read_stored_link_key_complete(u8* data) {
    BtmCallback callback = gBtm.controller.storedKeyCallback;
    ReadKeysEnd result;

    gBtm.controller.storedKeyCallback = NULL;
    if (callback) {
        result.event = EVENT_STORED_KEYS_READ;
        BT_GET8(data, result.status);
        BT_GET16(data, result.max);
        BT_GET16(data, result.count);
        callback(&result);
    }
}

void btm_write_stored_link_key_complete(u8* data) {
    BtmCallback callback = gBtm.controller.storedKeyCallback;
    WriteKeysEnd result;

    gBtm.controller.storedKeyCallback = NULL;
    if (callback) {
        result.event = EVENT_STORED_KEYS_WRITTEN;
        BT_GET8(data, result.status);
        BT_GET8(data, result.count);
        callback(&result);
    }
}

void btm_delete_stored_link_key_complete(u8* data) {
    BtmCallback callback = gBtm.controller.storedKeyCallback;
    DeleteKeysEnd result;

    gBtm.controller.storedKeyCallback = NULL;
    if (callback) {
        result.event = EVENT_STORED_KEYS_DELETED;
        BT_GET8(data, result.status);
        BT_GET16(data, result.count);
        callback(&result);
    }
}

// The bytes come in the opposite order, and change place inside the event
void btm_return_link_keys_evt(BtmStoredKeys* keys) {
    BtmCallback callback = gBtm.controller.storedKeyCallback;
    u8 i;
    u8* data;
    u8* source;
    BD_ADDR address;
    LINK_KEY key;

    if (callback) {
        data = (u8*)(keys + 1);
        for (i = 0; i < keys->count; i++) {
            source = data;
            BT_GET_REVERSED(source, address, BD_ADDR_LEN);
            BT_GET_REVERSED(source, key, 16);
            BT_PUT_ARRAY(data, address, BD_ADDR_LEN);
            BT_PUT_ARRAY(data, key, 16);
        }
        callback(keys);
    }
}

void btm_report_device_status(u8 status) {
    tBTM_DEV_STATUS_CB* callback = gBtm.controller.statusCallback;

    if (callback) {
        callback(status);
    }
}
