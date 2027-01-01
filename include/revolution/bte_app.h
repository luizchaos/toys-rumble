#ifndef REVOLUTION_BTE_APP_H
#define REVOLUTION_BTE_APP_H

#include "revolution/bte.h"
#include "revolution/bte_hid.h"
#include "revolution/bte_manager_private.h"

#ifdef __cplusplus
extern "C" {
#endif

// The layer that the applications use (BTA): the messages that it sends to the Bluetooth task, and its states

// -------------------------------------------------------------------------------------------------------- HID devices

#define HH_DEVICES HID_DEVICES
#define HH_NO_HANDLE 0xFF
#define HH_NO_DEVICE HH_DEVICES
#define HH_REPORT_SIZE 8

enum {
    HH_EVENT_OPEN = BTA_EVENT(BTA_ID_HID_HOST, 0),
    HH_EVENT_CLOSE,
    HH_EVENT_OPENED,
    HH_EVENT_CLOSED,
    HH_EVENT_DATA,
    HH_EVENT_CONTROL_DATA,
    HH_EVENT_HANDSHAKE,
    HH_EVENT_SEARCH_DONE,
    HH_EVENT_WRITE,
    HH_EVENT_DESCRIPTOR,
    HH_EVENT_EDIT,
    HH_EVENT_OPEN_DONE,
    HH_EVENT_ENABLE,
    HH_EVENT_DISABLE,
    HH_EVENT_QUEUE,
    HH_EVENT_DISABLE_DONE,
    HH_EVENT_NONE,
};

enum {
    HH_STATE_NONE,
    HH_STATE_IDLE,
    HH_STATE_CONNECTING,
    HH_STATE_CONNECTED,
};

typedef struct HhEnable {
    BT_HDR header;
    u8 security;
    u8 name[36];
    tBTA_HH_CBACK* callback;
} HhEnable;

typedef struct HhOpen {
    BT_HDR header;
    BD_ADDR address;
    u8 security;
    u8 mode;
} HhOpen;

typedef struct HhWrite {
    BT_HDR header;
    u8 type;
    u8 param;
    u8 report;
    u16 value;
    BT_HDR* data;
} HhWrite;

typedef struct HhReceived {
    BT_HDR header;
    u32 result;
    BT_HDR* data;
} HhReceived;

typedef struct HhEdit {
    BT_HDR header;
    BD_ADDR address;
    u16 attributes;
    u16 action; // BTA_HH_ADD_DEV_EVT or BTA_HH_RMV_DEV_EVT
    u8 subclass;
    u8 app;
    HidDescriptor descriptor;
} HhEdit;

typedef union HhMessage {
    BT_HDR header;
    HhEnable enable;
    HhOpen open;
    HhWrite write;
    HhReceived received;
    u8 status;
    HhEdit edit;
} HhMessage;

typedef struct HhDevice {
    HidDescriptor descriptor;
    BD_ADDR address;
    u16 attributes;
    u16 waitedEvent;
    u8 index;
    u8 subclass;
    u8 security;
    u8 app;
    u8 handle;
    u8 isUnplugged;
    u8 isUsed;
    u8 isIncoming;
    u8 isOpen;
    u8 mode;
    u8 state;
} HhDevice;

typedef struct HhKeyboard {
    u8 isShift;
    u8 isControl;
    u8 isAlt;
    u8 isNumLock;
    u8 isCapsLock;
    u8 last[HH_REPORT_SIZE];
} HhKeyboard;

typedef struct Hh {
    HhKeyboard keyboard;
    HhDevice devices[HH_DEVICES];
    HhDevice* current;
    u8 indices[HH_DEVICES]; // By handle
    tBTA_HH_CBACK* callback;
    SdpSearch* search;
    u8 traceLevel;
    u8 openCount;
    u8 isDisabling;
} Hh;

typedef struct HhKind {
    u8 kind; // Subclass without its two low bits
    u8 app;
} HhKind;

typedef struct HhConfig {
    u8 kindCount;
    HhKind* kinds;
    u16 searchSize;
} HhConfig;

// A report of a keyboard or of a mouse, as Windows would say it
typedef struct HhInput {
    u8 type;

    union {
        struct {
            u8 key;
            u8 isCapsLock;
            u8 isShift;
            u8 isControl;
            u8 isAlt;
            u8 isNumLock;
        } keyboard;

        struct {
            u8 buttons;
            s8 x;
            s8 y;
        } mouse;
    } data;
} HhInput;

extern Hh gHh;
extern HhConfig* gHhConfig;

void BTA_HhDisable(void);

u8 bta_hh_hdl_event(BT_HDR* message);
void bta_hh_sm_execute(HhDevice* device, u16 event, HhMessage* message);

u8 bta_hh_find_cb(BD_ADDR address);
void bta_hh_clean_up_kdev(HhDevice* device);
void bta_hh_add_device_to_list(HhDevice* device, u8 handle, u16 attributes, HidDescriptor* descriptor, u8 subclass,
                               u8 app);
u8 bta_hh_tod_spt(HhDevice* device, u8 subclass);
void bta_hh_trace_dev_db(void);

void bta_hh_api_enable(HhMessage* message);
void bta_hh_api_disable(void);
void bta_hh_disc_cmpl(void);
void bta_hh_get_acl_q_info(void);
void bta_hh_api_disc_act(HhDevice* device, HhMessage* message);
void bta_hh_open_act(HhDevice* device, HhMessage* message);
void bta_hh_close_act(HhDevice* device, HhMessage* message);
void bta_hh_data_act(HhDevice* device, HhMessage* message);
void bta_hh_ctrl_dat_act(HhDevice* device, HhMessage* message);
void bta_hh_handsk_act(HhDevice* device, HhMessage* message);
void bta_hh_start_sdp(HhDevice* device, HhMessage* message);
void bta_hh_sdp_cmpl(HhDevice* device, HhMessage* message);
void bta_hh_write_dev_act(HhDevice* device, HhMessage* message);
void bta_hh_get_dscp_act(HhDevice* device, HhMessage* message);
void bta_hh_maint_dev_act(HhDevice* device, HhMessage* message);
void bta_hh_open_cmpl_act(HhDevice* device, HhMessage* message);

// ---------------------------------------------------------------------------------------------------- Our own device

#define DM_LINKS 7
#define DM_SERVICES 5
#define DM_POWER_TIMERS 3
#define DM_POWER_EVENTS 9
#define DM_NAME_SIZE 32
#define DM_PIN_SIZE 16
#define DM_MAX_SERVICE 23
#define DM_ANY_APP 0xFF

enum {
    DM_EVENT_ENABLE = BTA_EVENT(BTA_ID_DEVICE, 0),
    DM_EVENT_DISABLE,
    DM_EVENT_SET_NAME,
    DM_EVENT_SET_VISIBILITY,
    DM_EVENT_SIGNAL,
    DM_EVENT_LINK_CHANGED,
    DM_EVENT_BOND,
    DM_EVENT_PIN_REPLY,
    DM_EVENT_AUTHORIZE_REPLY,
    DM_EVENT_POWER_STATUS,
    DM_EVENT_POWER_TIMER,
    DM_EVENT_KEEP_LINKS,
    DM_EVENT_RESET,
    DM_EVENT_END,
};

enum {
    DM_EVENT_SEARCH = BTA_EVENT(BTA_ID_SEARCH, 0),
    DM_EVENT_SEARCH_CANCEL,
    DM_EVENT_DISCOVER,
    DM_EVENT_INQUIRY_DONE,
    DM_EVENT_NAME,
    DM_EVENT_NAME_CANCELLED,
    DM_EVENT_SERVICES,
    DM_EVENT_SEARCH_DONE,
    DM_EVENT_RESULT,
};

enum {
    DM_SEARCH_IDLE,
    DM_SEARCH_ACTIVE,
    DM_SEARCH_CANCELLING,
    DM_SEARCH_DISCOVERING,
};

typedef struct DmEnable {
    BT_HDR header;
    tBTA_DM_SEC_CBACK* callback;
} DmEnable;

typedef struct DmSetName {
    BT_HDR header;
    char name[DM_NAME_SIZE];
} DmSetName;

typedef struct DmSetVisibility {
    BT_HDR header;
    u8 discoverable;
    u8 connectable;
} DmSetVisibility;

typedef struct DmStartSearch {
    BT_HDR header;
    tBTA_DM_INQ inquiry;
    u32 services;
    tBTA_DM_SEARCH_CBACK* callback;
} DmStartSearch;

typedef struct DmDiscover {
    BT_HDR header;
    BD_ADDR address;
    u32 services;
    tBTA_DM_SEARCH_CBACK* callback;
} DmDiscover;

typedef struct DmBond {
    BT_HDR header;
    BD_ADDR address;
    u8 size;
    u8 pin[DM_PIN_SIZE];
} DmBond;

typedef struct DmPinReply {
    BT_HDR header;
    BD_ADDR address;
    u8 isAccepted;
    u8 size;
    u8 pin[DM_PIN_SIZE];
} DmPinReply;

typedef struct DmAuthorizeReply {
    BT_HDR header;
    BD_ADDR address;
    u8 service;
    u8 answer;
} DmAuthorizeReply;

typedef struct DmResult {
    BT_HDR header;
    tBTA_DM_SEARCH result;
} DmResult;

typedef struct DmInquiryDone {
    BT_HDR header;
    u8 count;
} DmInquiryDone;

typedef struct DmServices {
    BT_HDR header;
    u16 result;
} DmServices;

typedef struct DmSignal {
    BT_HDR header;
    u8 mask;
    u16 period;
    u8 isStart;
} DmSignal;

typedef struct DmLinkChanged {
    BT_HDR header;
    u8 event;
    u8 level;
    u8 isNew;
    BD_ADDR address;
} DmLinkChanged;

typedef struct DmPowerStatus {
    BT_HDR header;
    BD_ADDR address;
    u8 status;
    u16 value;
    u8 error;
} DmPowerStatus;

typedef struct DmPowerTimer {
    BT_HDR header;
    BD_ADDR address;
} DmPowerTimer;

typedef union DmMessage {
    BT_HDR header;
    DmEnable enable;
    DmSetName setName;
    DmSetVisibility setVisibility;
    DmStartSearch search;
    DmDiscover discover;
    DmBond bond;
    DmPinReply pinReply;
    DmAuthorizeReply authorizeReply;
    DmResult result;
    DmInquiryDone inquiryDone;
    DmServices services;
    DmSignal signal;
    DmLinkChanged linkChanged;
    DmPowerStatus powerStatus;
    DmPowerTimer powerTimer;
} DmMessage;

typedef struct DmLink {
    BD_ADDR address;
    u8 state;
    u8 role;
    u8 isUsed;
    u8 triedModes;
    u8 failedModes;
} DmLink;

typedef struct DmLinks {
    DmLink links[DM_LINKS];
    u8 count;
} DmLinks;

typedef struct DmService {
    BD_ADDR address;
    u8 id;
    u8 app;
    u8 state;
} DmService;

typedef struct DmServiceList {
    u8 count;
    DmService services[DM_SERVICES];
} DmServiceList;

typedef struct DmTimer {
    BtTimer timer;
    BD_ADDR address;
    u8 isUsed;
} DmTimer;

typedef struct Dm {
    DmLinks links;
    tBTA_DM_SEC_CBACK* callback;
    BtTimer signalTimer;
    u8 signalMask;
    u16 state;
    u16 signalPeriod;
    u8 isDisabling;
    BtTimer disableTimer;
    u8 masterCount;
    u32 recordHandle;
    u8 channel;
    u8 powerId;
    DmTimer powerTimers[DM_POWER_TIMERS];
    BD_ADDR pinAddress;
    DEV_CLASS pinClass;
    u8 mustKeepLinks;
} Dm;

typedef struct DmSearch {
    tBTA_DM_SEARCH_CBACK* callback;
    BtmInquiryInfo* info;
    u32 services;
    u32 servicesLeft;
    u32 servicesFound;
    SdpSearch* search;
    u16 state;
    BD_ADDR address;
    char name[DM_NAME_SIZE];
    BtTimer searchTimer;
    BtTimer nameTimer;
    u8 serviceIndex;
    DmMessage* queue;
    u8 mustWait;
    u8 hasResults;
} DmSearch;

// How each service wants the links

enum {
    DM_POWER_NONE = 0,
    DM_POWER_PARK = 1,
    DM_POWER_SNIFF = 2,
    DM_POWER_ACTIVE = 4,
    DM_POWER_ANY = 0x10,
};

enum {
    DM_ROLE_ANY,
    DM_ROLE_PREFERS_MASTER,
    DM_ROLE_MASTER,
};

enum {
    DM_LINK_CONNECTED = 1,
    DM_LINK_UNPAIRING = 2,
};

typedef struct DmConfig {
    DEV_CLASS deviceClass;
    u16 policy;
    u16 pageTimeout;
    u16 linkTimeout;
} DmConfig;

// The first entry of each table has the number of the others in `app`
typedef struct DmRoleConfig {
    u8 id;
    u8 app;
    u8 role;
} DmRoleConfig;

typedef struct DmCompressConfig {
    u8 id;
    u8 app;
    u8 mask;
} DmCompressConfig;

typedef struct DmPowerConfig {
    u8 id;
    u8 app;
    u8 spec;
} DmPowerConfig;

typedef struct DmPowerAction {
    u8 mode;
    u16 time;
} DmPowerAction;

typedef struct DmPowerSpec {
    u8 allowed;
    DmPowerAction actions[DM_POWER_EVENTS][2];
} DmPowerSpec;

extern Dm gDm;
extern DmSearch gDmSearch;
extern DmServiceList gDmServices;
extern const DmConfig gDmConfig;
extern DmRoleConfig* gDmRoles;
extern DmCompressConfig* gDmCompress;
extern DmPowerConfig* gDmPower;
extern DmPowerSpec* gDmPowerSpecs;
extern BtmPowerMode* gDmPowerModes;
extern const u16 bta_service_id_to_uuid_lkup_tbl[];
extern const u32 bta_service_id_to_btm_srv_id_lkup_tbl[];

u8 WBT_ExtCreateRecord(void);

u8 bta_dm_sm_execute(BT_HDR* message);
u8 bta_dm_search_sm_execute(BT_HDR* message);

void bta_dm_enable(DmMessage* message);
void bta_dm_disable(DmMessage* message);
void bta_dm_set_dev_name(DmMessage* message);
void bta_dm_set_visibility(DmMessage* message);
void bta_dm_bond(DmMessage* message);
void bta_dm_pin_reply(DmMessage* message);
void bta_dm_auth_reply(DmMessage* message);
void bta_dm_signal_strength(DmMessage* message);
void bta_dm_acl_change(DmMessage* message);
void bta_dm_keep_acl(DmMessage* message);
void bta_dm_send_hci_reset(DmMessage* message);
void bta_dm_pm_btm_status(DmMessage* message);
void bta_dm_pm_timer(DmMessage* message);
void bta_dm_init_pm(void);
void bta_dm_disable_pm(void);

void bta_dm_search_start(DmMessage* message);
void bta_dm_search_cancel(DmMessage* message);
void bta_dm_discover(DmMessage* message);
void bta_dm_inq_cmpl(DmMessage* message);
void bta_dm_rmt_name(DmMessage* message);
void bta_dm_sdp_result(DmMessage* message);
void bta_dm_search_cmpl(DmMessage* message);
void bta_dm_free_sdp_db(DmMessage* message);
void bta_dm_disc_result(DmMessage* message);
void bta_dm_search_result(DmMessage* message);
void bta_dm_queue_search(DmMessage* message);
void bta_dm_queue_disc(DmMessage* message);
void bta_dm_search_clear_queue(DmMessage* message);
void bta_dm_search_cancel_cmpl(DmMessage* message);
void bta_dm_search_cancel_notify(DmMessage* message);
void bta_dm_search_cancel_transac_cmpl(DmMessage* message);
void bta_dm_disc_rmt_name(DmMessage* message);
void bta_dm_cancel_rmt_name(DmMessage* message);

#ifdef __cplusplus
}
#endif

#endif
