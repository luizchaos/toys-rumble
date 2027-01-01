#ifndef REVOLUTION_BTE_MANAGER_PRIVATE_H
#define REVOLUTION_BTE_MANAGER_PRIVATE_H

#include "revolution/bte_commands.h"
#include "revolution/bte_l2cap.h"
#include "revolution/bte_manager.h"
#include "revolution/bte_sdp.h"

#ifdef __cplusplus
extern "C" {
#endif

// What only the units of the manager use

#define BTM_LOG(level, call) BT_LOG(gBtm.traceLevel, level, call)

#define BTM_LINKS 4
#define BTM_CHANNELS 31
#define BTM_POWER_USERS 2
#define BTM_FOUND_DEVICES 12
#define BTM_VOICE_LINKS 3
#define BTM_SERVICES 24
#define BTM_DEVICES 16
#define BTM_SERVICE_NAME_SIZE 22
#define BTM_TRUST_WORDS 2
#define BTM_DISCOVERY_SIZE 4000
#define BTM_UUID_FILTERS 3
#define BTM_ATTRIBUTE_FILTERS 12
#define BTM_CALLBACKS 2

// States of the controller
#define BTM_CONTROLLER_WAIT_RESET 0
#define BTM_CONTROLLER_AFTER_RESET 1
#define BTM_CONTROLLER_WAIT_BUFFERS 2
#define BTM_CONTROLLER_WAIT_VERSION 3
#define BTM_CONTROLLER_WAIT_FEATURES 4
#define BTM_CONTROLLER_READY 5

#define BTM_NO_CHANNEL 255

// States of the change of who leads the link
#define BTM_SWITCH_NONE 0
#define BTM_SWITCH_WAIT_MODE 1
#define BTM_SWITCH_ENCRYPTION_OFF 2
#define BTM_SWITCH_STARTED 3
#define BTM_SWITCH_ENCRYPTION_ON 4
#define BTM_SWITCH_IN_PROGRESS 5

// Flags of a device
#define BTM_DEVICE_AUTHORIZED 1
#define BTM_DEVICE_AUTHENTICATED 2
#define BTM_DEVICE_ENCRYPTED 4
#define BTM_DEVICE_HAS_NAME 8
#define BTM_DEVICE_HAS_KEY 0x10
#define BTM_DEVICE_IN_USE 0x80

// Modes and states of the power
#define BTM_POWER_ACTIVE 0
#define BTM_POWER_HOLD 1
#define BTM_POWER_SNIFF 2
#define BTM_POWER_PARK 3
#define BTM_POWER_PENDING 4
#define BTM_POWER_ERROR 5
#define BTM_POWER_FORCE 0x10

#define BTM_POWER_USER_SETS 1
#define BTM_POWER_USER_LISTENS 2
#define BTM_POWER_USER_LEAVES 4

// What the links accept, and for the faster ones, what they do not
#define BTM_PACKET_NO_2_DH1 0x0002
#define BTM_PACKET_NO_3_DH1 0x0004
#define BTM_PACKET_DM1 0x0008
#define BTM_PACKET_DH1 0x0010
#define BTM_PACKET_NO_2_DH3 0x0100
#define BTM_PACKET_NO_3_DH3 0x0200
#define BTM_PACKET_DM3 0x0400
#define BTM_PACKET_DH3 0x0800
#define BTM_PACKET_NO_2_DH5 0x1000
#define BTM_PACKET_NO_3_DH5 0x2000
#define BTM_PACKET_DM5 0x4000
#define BTM_PACKET_DH5 0x8000

#define BTM_VOICE_HV1 0x001
#define BTM_VOICE_HV2 0x002
#define BTM_VOICE_HV3 0x004
#define BTM_VOICE_EV3 0x008
#define BTM_VOICE_EV4 0x010
#define BTM_VOICE_EV5 0x020
#define BTM_VOICE_NO_2_EV3 0x040
#define BTM_VOICE_NO_3_EV3 0x080
#define BTM_VOICE_NO_2_EV5 0x100
#define BTM_VOICE_NO_3_EV5 0x200
#define BTM_VOICE_EXTENDED (BTM_VOICE_EV3 | BTM_VOICE_EV4 | BTM_VOICE_EV5)

#define BTM_POLICY_SWITCH 1
#define BTM_POLICY_HOLD 2
#define BTM_POLICY_SNIFF 4
#define BTM_POLICY_PARK 8

// A bit of the features of a controller
#define BTM_HAS(features, byte, bit) ((features)[byte] & (1 << (bit)))
#define BTM_HAS_3_SLOTS(f) BTM_HAS(f, 0, 0)
#define BTM_HAS_5_SLOTS(f) BTM_HAS(f, 0, 1)
#define BTM_HAS_SWITCH(f) BTM_HAS(f, 0, 5)
#define BTM_HAS_HOLD(f) BTM_HAS(f, 0, 6)
#define BTM_HAS_SNIFF(f) BTM_HAS(f, 0, 7)
#define BTM_HAS_PARK(f) BTM_HAS(f, 1, 0)
#define BTM_HAS_VOICE(f) BTM_HAS(f, 1, 3)
#define BTM_HAS_HV2(f) BTM_HAS(f, 1, 4)
#define BTM_HAS_HV3(f) BTM_HAS(f, 1, 5)
#define BTM_HAS_2_MBPS(f) BTM_HAS(f, 3, 1)
#define BTM_HAS_3_MBPS(f) BTM_HAS(f, 3, 2)
#define BTM_HAS_INTERLACED_INQUIRY_SCAN(f) BTM_HAS(f, 3, 4)
#define BTM_HAS_INTERLACED_PAGE_SCAN(f) BTM_HAS(f, 3, 5)
#define BTM_HAS_INQUIRY_SIGNAL(f) BTM_HAS(f, 3, 6)
#define BTM_HAS_EV3(f) BTM_HAS(f, 3, 7)
#define BTM_HAS_EV4(f) BTM_HAS(f, 4, 0)
#define BTM_HAS_EV5(f) BTM_HAS(f, 4, 1)
#define BTM_HAS_HOPPING_SLAVE(f) BTM_HAS(f, 4, 4)
#define BTM_HAS_FAST_3_SLOTS(f) BTM_HAS(f, 4, 7)
#define BTM_HAS_FAST_5_SLOTS(f) BTM_HAS(f, 5, 0)
#define BTM_HAS_HOPPING(f) BTM_HAS(f, 5, 3)
#define BTM_HAS_HOPPING_MASTER(f) BTM_HAS(f, 5, 4)
#define BTM_HAS_VOICE_2_MBPS(f) BTM_HAS(f, 5, 5)
#define BTM_HAS_VOICE_3_MBPS(f) BTM_HAS(f, 5, 6)
#define BTM_HAS_FAST_VOICE_3_SLOTS(f) BTM_HAS(f, 5, 7)

// Who waits for the name of a device
#define BTM_NAME_FOR_USER 1
#define BTM_NAME_FOR_SECURITY 2
#define BTM_NAME_FOR_INQUIRY 4

#define BTM_CLOCK_IS_VALID 0x8000

typedef u8 BD_FEATURES[8];
typedef u8 PIN_CODE[16];

// The services that a device uses without asking
#define BTM_COPY_TRUST(dst, src)                                                                                       \
    do {                                                                                                               \
        int word;                                                                                                      \
        for (word = 0; word < BTM_TRUST_WORDS; word++) {                                                               \
            (dst)[word] = (src)[word];                                                                                 \
        }                                                                                                              \
    } while (0)

typedef u8 (*BtmFilter)(BD_ADDR address, DEV_CLASS deviceClass);
typedef void (*BtmVoiceCallback)(u16 link);
typedef void (*BtmLinksCallback)(BD_ADDR address, DEV_CLASS deviceClass, BD_NAME name, BD_FEATURES features, u8 isNew);
typedef u8 (*BtmKeyCallback)(BD_ADDR address, DEV_CLASS deviceClass, BtmName name, u8* key, u8 type);
typedef void (*BtmNameCallback)(BD_ADDR address, DEV_CLASS deviceClass, BtmName name);
typedef void (*BtmMasterKeyCallback)(BD_ADDR address, u8 status, u8 flag);

typedef struct BtmConfig {
    char name[32];
    u8 isPinFixed;
    u8 pinSize;
    PIN_CODE pin;
    u8 isConnectable;
    u8 scanMode;
} BtmConfig;

typedef struct BtmLink {
    u16 handle;
    u16 packetTypes;
    u16 oldPacketTypes;
    u16 clockOffset;
    BD_ADDR address;
    DEV_CLASS deviceClass;
    BD_NAME name;
    u16 manufacturer;
    u16 subversion;
    u16 timeout;
    BD_FEATURES features;
    u8 version;
    u8 isUsed;
    u8 role;
    u8 switchState;
} BtmLink;

typedef struct BtmPowerLink {
    BtmPowerMode wanted[BTM_POWER_USERS];
    BtmPowerMode set;
    u16 interval;
    u8 state;
    u8 hasChanged;
} BtmPowerLink;

typedef struct BtmPowerUser {
    tBTM_PM_STATUS_CBACK* callback;
    u8 mask;
} BtmPowerUser;

typedef struct BtmSwitchEnd {
    u8 status;
    u8 role;
    BD_ADDR address;
} BtmSwitchEnd;

typedef struct BtmController {
    tBTM_DEV_STATUS_CB* statusCallback;
    tBTM_VS_EVT_CB* vendorCallback;
    BtmCallback storedKeyCallback;
    BtTimer resetTimer;
    BtmCallback resetCallback;
    BtTimer nameTimer;
    BtmCallback nameCallback;
    BtTimer policyTimer;
    BtmCallback policyCallback;
    BtTimer rssiTimer;
    BtmCallback rssiCallback;
    BtTimer qualityTimer;
    BtmCallback qualityCallback;
    BtTimer qosTimer;
    BtmCallback qosCallback;
    BtmCallback commandCallback;
    BtmCallback onlyResetCallback;
    BtmSwitchEnd switchEnd;
    BtmCallback switchCallback;
    BD_ADDR address;
    tBTM_VERSION_INFO version;
    BD_FEATURES features;
    DEV_CLASS deviceClass;
    u16 pageTimeout;
    u8 state;
    u8 retries;
    u8 isCommandBusy;
} BtmController;

typedef struct BtmDiscovery {
    BtTimer timer;
    u16 uuids;
    SdpUuid uuid[BTM_UUID_FILTERS];
    u16 attributes;
    u16 attribute[BTM_ATTRIBUTE_FILTERS];
    BtmInquiryInfo* current;
    BtmCallback callback;
    u8 memory[BTM_DISCOVERY_SIZE];
    u8 isActive;
} BtmDiscovery;

typedef union BtmInquiryCondition {
    BD_ADDR address;

    struct {
        DEV_CLASS deviceClass;
        DEV_CLASS mask;
    } classes;
} BtmInquiryCondition;

typedef struct BtmInquiryParams {
    u8 mode;
    u8 duration;
    u8 maxCount;
    u8 filter;
    BtmInquiryCondition condition;
} BtmInquiryParams;

typedef struct BtmFoundDevice {
    u32 time;
    u32 inquiry;
    BtmInquiryInfo info;
    u8 isUsed;
} BtmFoundDevice;

typedef struct BtmSeenDevice {
    u32 inquiry;
    BD_ADDR address;
} BtmSeenDevice;

typedef struct BtmInquiry {
    BtmCallback nameCallback;
    BtTimer nameTimer;
    u16 discoverable;
    u16 connectable;
    u16 pageWindow;
    u16 pagePeriod;
    u16 inquiryWindow;
    u16 inquiryPeriod;
    u16 inquiryScanType;
    u16 pageScanType;
    BD_ADDR nameAddress;
    u8 nameFlags;
    BtmCallback callback;
    BtmCallback resultCallback;
    BtmCallback filterCallback;
    void (*changeCallback)(void* info, u8 isNew);
    u32 counter;
    BtTimer timer;
    BtmSeenDevice* seen;
    u16 seenCount;
    u16 maxSeen;
    BtmFoundDevice devices[BTM_FOUND_DEVICES];
    BtmInquiryParams params;
    BtmInquiryEnd end;
    u16 minDelay;
    u16 maxDelay;
    u8 isFilterActive;
    u8 waitingFilterEvents;
    u8 filter;
    u8 state;
    u8 active;
} BtmInquiry;

typedef struct BtmVoiceParams {
    u32 sendBandwidth;
    u32 receiveBandwidth;
    u16 latency;
    u16 format;
    u16 packetTypes;
    u8 effort;
} BtmVoiceParams;

typedef struct BtmVoiceData {
    u16 receiveSize;
    u16 sendSize;
    BD_ADDR address;
    u8 type;
    u8 interval;
    u8 window;
    u8 airMode;
} BtmVoiceData;

typedef struct BtmVoiceChange {
    u16 link;
    u16 receiveSize;
    u16 sendSize;
    BD_ADDR address;
    u8 status;
    u8 interval;
    u8 window;
} BtmVoiceChange;

typedef struct BtmVoiceRequest {
    u16 link;
    BD_ADDR address;
    DEV_CLASS deviceClass;
    u8 type;
} BtmVoiceRequest;

typedef union BtmVoiceEvent {
    BtmVoiceChange change;
    BtmVoiceRequest request;
} BtmVoiceEvent;

typedef void (*BtmVoiceEventCallback)(u8 event, BtmVoiceEvent* data);

typedef struct BtmVoiceInfo {
    BtmVoiceEventCallback callback;
    BtmVoiceParams params;
    BtmVoiceData data;
    u8 status;
} BtmVoiceInfo;

typedef struct BtmVoiceLink {
    BtmVoiceCallback onConnected;
    BtmVoiceCallback onDisconnected;
    u16 state;
    u16 handle;
    u8 isOut;
    u8 isAddressKnown;
    BtmVoiceInfo info;
} BtmVoiceLink;

typedef struct BtmVoice {
    BtmVoiceCallback requestCallback;
    BtmVoiceLink links[BTM_VOICE_LINKS];
    BD_ADDR address;
    u16 reason;
    BtmVoiceParams params;
    u8 isSupported;
    u8 wantedMode;
    u8 type;
} BtmVoice;

typedef struct BtmSecurityCallbacks {
    u8 (*onAuthorize)(BD_ADDR address, DEV_CLASS deviceClass, BtmName name, u8* service, u8 id, u8 isOut);
    u8 (*onPin)(BD_ADDR address, DEV_CLASS deviceClass, BtmName name);
    BtmKeyCallback onKey;
    u8 (*onKeyRequest)(BD_ADDR address, LINK_KEY key);
    u8 (*onEnd)(BD_ADDR address, DEV_CLASS deviceClass, BtmName name, int result);
    u8 (*onAbort)(BD_ADDR address, DEV_CLASS deviceClass, BtmName name);
} BtmSecurityCallbacks;

typedef struct BtmService {
    u32 protocol;
    u32 outChannel;
    u32 inChannel;
    u16 service;
    u8 flags;
    u8 id;
    u8 outName[BTM_SERVICE_NAME_SIZE];
    u8 inName[BTM_SERVICE_NAME_SIZE];
} BtmService;

typedef struct BtmDevice {
    BtmService* service;
    BtmSecurityCallback callback;
    void* data;
    u32 time;
    u32 trusted[BTM_TRUST_WORDS];
    u16 handle;
    u16 clockOffset;
    BD_ADDR address;
    DEV_CLASS deviceClass;
    LINK_KEY key;
    BtmName name;
    u8 flags;
    BD_FEATURES features;
    u8 state;
    u8 isOut;
    u8 security;
    u8 isKeyNotSent;
    u8 keyType;
    u8 hasKeyChanged;
    u8 isConnected;
} BtmDevice;

typedef struct Btm {
    BtmConfig config;
    BtmLink links[BTM_LINKS];
    u8 channels[BTM_CHANNELS];
    u16 linkPolicy;
    u16 linkTimeout;
    BtmLinksCallback linksCallback;
    BtmPowerLink power[BTM_LINKS];
    BtmPowerUser powerUsers[BTM_POWER_USERS];
    u8 powerLink;
    u8 powerUser;
    BtmController controller;
    u16 packetTypes;
    u16 voicePacketTypes;
    BtmDiscovery discovery;
    SdpSearch* search;
    BtmInquiry inquiry;
    BtmFilter inquiryFilter;
    BtmVoice voice;
    BtmSecurityCallbacks callbacks;
    BtmKeyCallback keyCallbacks[BTM_CALLBACKS];
    BtmNameCallback nameCallbacks[BTM_CALLBACKS];
    BtmFilter connectFilter;
    BtmDevice* collided;
    BtTimer pinTimer;
    BD_ADDR pinAddress;
    BtTimer collisionTimer;
    u32 deviceCount;
    u8 securityMode;
    u8 isPairingOff;
    u8 acceptsOnlyPaired;
    u8 hasModeChanged;
    u8 hasPinTypeChanged;
    u8 hasBondConnected;
    u8 bondReason;
    u8 pinSize;
    PIN_CODE pin;
    BtmService services[BTM_SERVICES];
    BtmDevice devices[BTM_DEVICES];
    BtmMasterKeyCallback masterKeyCallback;
    BD_ADDR connectAddress;
    DEV_CLASS connectClass;
    u8 firstOffChannel;
    u8 lastOffChannel;
    u8 reason;
    u8 traceLevel;
} Btm;

extern Btm gBtm;

// The event of the keys that the controller holds, over its data
typedef struct BtmStoredKeys {
    u8 event;
    u8 count;
} BtmStoredKeys;

// bte_manager.h has what the other layers use, and here is what only the events of the controller call

u8 BTM_IsDeviceUp(void);
u8* BTM_ReadLocalFeatures(void);
u8 BTM_ReadPowerMode(BD_ADDR address, u8* mode);
u8 BTM_SwitchRole(BD_ADDR address, u8 role, BtmCallback callback);
BtmInquiryInfo* BTM_InqDbRead(BD_ADDR address);

u8 BTM_StartInquiry(BtmInquiryParams* params, BtmCallback onResult, BtmCallback onEnd);
u8 BTM_AclRegisterForChanges(BtmLinksCallback callback);
u8 BTM_SetQoS(BD_ADDR address, L2cFlow* flow, BtmCallback callback);

// btm_acl.c
BtmLink* btm_bda_to_acl(BD_ADDR address);
u8 btm_set_packet_types(BtmLink* link, u16 types);
void btm_acl_init(void);
void btm_acl_created(BD_ADDR address, DEV_CLASS deviceClass, BD_NAME name, u16 handle, u8 role);
void btm_acl_removed(BD_ADDR address);
void btm_acl_device_down(void);
void btm_acl_encrypt_change(u16 handle, u8 status, u8 isOn);
void btm_acl_role_changed(u8 status, BD_ADDR address, u8 role);
void btm_acl_timeout(BtTimer* timer);
void btm_read_remote_version_complete(u8* data);
void btm_read_remote_features_complete(u8* data);
void btm_read_link_policy_complete(u8* data);
void btm_process_clk_off_comp_evt(u16 handle, u16 clockOffset);
void btm_qos_setup_complete(u8 status, u16 handle, L2cFlow* flow);
void btm_read_rssi_complete(u8* data);
void btm_read_link_quality_complete(u8* data);
u8 btm_remove_acl(BD_ADDR address);
u8 btm_handle_to_acl_index(u16 handle);
void btm_chg_all_acl_pkt_types(u8 isVoiceStarting);
u16 btm_get_max_packet_size(BD_ADDR address);

// btm_dev.c
BtmDevice* btm_find_dev(BD_ADDR address);
BtmDevice* btm_find_dev_by_handle(u16 handle);
BtmDevice* btm_sec_alloc_dev(BD_ADDR address);
void btm_sec_free_dev(BtmDevice* device);

// btm_devctl.c
void btm_dev_init(void);
void btm_dev_absent(void);
void btm_dev_timeout(BtTimer* timer);
void btm_reset_complete(void);
void btm_get_hci_buf_size(void);
void btm_get_local_version(void);
void btm_get_local_features(void);
u8 btm_get_voice_coding_support(void);
u8 btm_get_hci_version(void);
void btm_read_hci_buf_size_complete(u8* data, u16 size);
void btm_read_local_version_complete(u8* data, u16 size);
void btm_read_local_features_complete(u8* data, u16 size);
void btm_read_local_name_complete(u8* data, u16 size);
void btm_read_local_addr_complete(u8* data, u16 size);
void btm_vsc_complete(u8* data, u16 command, u16 size);
void btm_vendor_specific_evt(u8* data, u8 size);
void btm_read_stored_link_key_complete(u8* data);
void btm_write_stored_link_key_complete(u8* data);
void btm_delete_stored_link_key_complete(u8* data);
void btm_return_link_keys_evt(BtmStoredKeys* keys);
void btm_report_device_status(u8 status);

// btm_discovery.c and btm_inq.c
void btm_discovery_db_reset(void);
void btm_discovery_timeout(void);
void btm_inq_db_init(void);
void btm_inq_db_reset(void);
void btm_clr_inq_db(BD_ADDR address);
void btm_inq_check_ageing(void);
void btm_inq_rmt_name_failed(void);
void btm_event_filter_complete(u8* data);
void btm_process_inq_results(u8* data, u8 hasSignal);
void btm_process_inq_complete(u8 status);
void btm_process_remote_name(BD_ADDR address, u8* name, u16 size, u8 status);
u8 btm_initiate_rem_name(BD_ADDR address, BtmInquiryInfo* info, u8 user, u32 timeout, BtmCallback callback);

// btm_pm.c
void btm_pm_reset(void);
void btm_pm_sm_alloc(u8 link);
void btm_pm_proc_cmd_status(u8 status);
void btm_pm_proc_mode_change(u8 status, u16 handle, u8 mode, u16 interval);

typedef struct BtmVoiceSettings {
    u16 latency;
    u16 packetTypes;
    u8 effort;
} BtmVoiceSettings;

// btm_sco.c
u8 BTM_CreateSco(BD_ADDR address, u8 isOut, u16 types, u16* result, BtmVoiceCallback onConnected,
                 BtmVoiceCallback onDisconnected);
u8 BTM_RemoveSco(u16 index);
u8 BTM_SetEScoMode(u8 type, BtmVoiceParams* params);
u8 BTM_ReadEScoLinkParms(u16 index, BtmVoiceData* data);
u8 BTM_ChangeEScoLinkParms(u16 index, BtmVoiceSettings* settings);
void btm_accept_sco_link(u16 index, BtmVoiceParams* params, BtmVoiceCallback onConnected,
                         BtmVoiceCallback onDisconnected);
void btm_route_sco_data(BT_HDR* message);
void btm_sco_init(void);
void btm_sco_chk_pend_unpark(u8 status, u16 handle, u8 mode);
void btm_sco_conn_req(BD_ADDR address, DEV_CLASS deviceClass, u8 type);
void btm_sco_connected(u8 status, BD_ADDR address, u16 handle, BtmVoiceData* voice);
void btm_sco_removed(u16 handle, u8 reason);
void btm_sco_acl_removed(BD_ADDR address);
void btm_remove_sco_links(BD_ADDR address);
void btm_esco_proc_conn_chg(u8 status, u16 handle, u8 interval, u8 window, u16 receiveSize, u16 sendSize);
u8 btm_is_sco_active(u16 handle);
u8 btm_is_sco_active_by_bdaddr(BD_ADDR address);
u8 btm_is_any_sco_active(void);
u8 btm_num_sco_links_active(void);

// btm_sec.c
u8 BTM_SecRegister(BtmSecurityCallbacks* callbacks);
u8 BTM_SecAddRmtNameNotifyCallback(BtmNameCallback callback);
u8 BTM_SecDeleteRmtNameNotifyCallback(BtmNameCallback callback);
void BTM_SetSecurityMode(u8 mode);
void BTM_PINCodeReply(BD_ADDR address, u8 result, u8 size, u8* pin, u32* trusted);
void BTM_DeviceAuthorized(BD_ADDR address, u8 result, u32* trusted);
u8 BTM_SecBond(BD_ADDR address, u8 size, u8* pin, u32* trusted);
u8 BTM_SetEncryption(BD_ADDR address, BtmSecurityCallback callback, void* data);
u32* btm_read_trusted_mask(BD_ADDR address);
void btm_sec_init(u8 mode);
void btm_sec_dev_reset(void);
u8 btm_sec_is_bonding(u16 handle);
u8 btm_sec_l2cap_access_req(BD_ADDR address, u16 service, u16 handle, u8 isOut, BtmSecurityCallback callback);
void btm_sec_abort_access_req(BD_ADDR address);
u8 btm_sec_disconnect(u16 handle, u8 reason);
void btm_sec_conn_req(BD_ADDR address, DEV_CLASS deviceClass);
void btm_sec_connected(BD_ADDR address, u16 handle, u8 status, u8 isEncrypted);
void btm_sec_disconnected(u16 handle, u8 reason);
void btm_sec_auth_complete(u16 handle, u8 status);
void btm_sec_encrypt_change(u16 handle, u8 status, u8 isOn);
void btm_sec_mkey_comp_event(u16 handle, u8 status, u8 flag);
void btm_sec_rmt_name_request_complete(u8* address, u8* name, u8 status);
void btm_sec_link_key_notification(u8* address, u8* key, u8 type);
void btm_sec_link_key_request(u8* address);
void btm_sec_pin_code_request(u8* address);
void btm_sec_pin_code_request_timeout(void);
void btm_sec_update_clock_offset(u16 handle, u16 clockOffset);
void btm_sec_change_link_key(u16 handle);

#ifdef __cplusplus
}
#endif

#endif
