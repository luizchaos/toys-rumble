#ifndef REVOLUTION_BTE_H
#define REVOLUTION_BTE_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// The part of the Bluetooth stack that the Wii Remote libraries use. Type and constant names are the ones of the
// Bluetooth stack, so they do not follow the naming of the rest of the SDK.

#define BD_ADDR_LEN 6
#define LINK_KEY_LEN 16
#define DEV_CLASS_LEN 3
#define BD_NAME_LEN 248

typedef u8 BD_ADDR[BD_ADDR_LEN];
typedef u8* BD_ADDR_PTR;
typedef u8 LINK_KEY[LINK_KEY_LEN];
typedef u8 DEV_CLASS[DEV_CLASS_LEN];
typedef u8 BD_NAME[BD_NAME_LEN];

typedef u8 tBTA_STATUS;
typedef u8 tBTM_STATUS;
typedef u8 tBTA_SYS_ID;
typedef u8 tBTA_SEC;
typedef u32 tBTA_SERVICE_MASK;

#define BTA_SUCCESS 0
#define BTA_FAILURE 1

// Authentication for both incoming and outgoing connections
#define BTA_SEC_AUTHENTICATE 0x12

typedef struct {
    u16 event;
    u16 len;
    u16 offset;
    u16 layer_specific;
} BT_HDR;

typedef struct {
    u16 len;

    union {
        u16 uuid16;
        u32 uuid32;
        u8 uuid128[16];
    } uu;
} tBT_UUID;

// Device discovery
#define BTM_GENERAL_INQUIRY 0
#define BTM_LIMITED_INQUIRY 1

typedef struct {
    u8 mode;
    u8 duration;
    u8 max_resps;
    u8 filter_type;

    union {
        BD_ADDR bd_addr;

        struct {
            DEV_CLASS dev_class;
            DEV_CLASS dev_class_mask;
        } dev_class_cond;
    } filter_cond;
} tBTA_DM_INQ;

#define BTA_DM_INQ_RES_EVT 0
#define BTA_DM_INQ_CMPL_EVT 1
#define BTA_DM_DISC_RES_EVT 2
#define BTA_DM_DISC_CMPL_EVT 3
#define BTA_DM_SEARCH_CANCEL_CMPL_EVT 4

typedef struct {
    BD_ADDR bd_addr;
    DEV_CLASS dev_class;
    s8 rssi;
    u8 remt_name_not_required;
} tBTA_DM_INQ_RES;

typedef struct {
    u8 num_resps;
} tBTA_DM_INQ_CMPL;

typedef struct {
    BD_ADDR bd_addr;
    BD_NAME bd_name;
    tBTA_SERVICE_MASK services;
    tBTA_STATUS result;
} tBTA_DM_DISC_RES;

typedef union {
    tBTA_DM_INQ_RES inq_res;
    tBTA_DM_INQ_CMPL inq_cmpl;
    tBTA_DM_DISC_RES disc_res;
} tBTA_DM_SEARCH;

typedef u8 tBTA_DM_SEARCH_EVT;
typedef void(tBTA_DM_SEARCH_CBACK)(tBTA_DM_SEARCH_EVT event, tBTA_DM_SEARCH* p_data);

// Security events
#define BTA_DM_ENABLE_EVT 0
#define BTA_DM_DISABLE_EVT 1
#define BTA_DM_PIN_REQ_EVT 2
#define BTA_DM_AUTH_CMPL_EVT 3
#define BTA_DM_AUTHORIZE_EVT 4
#define BTA_DM_LINK_UP_EVT 5
#define BTA_DM_LINK_DOWN_EVT 6
#define BTA_DM_SIG_STRENGTH_EVT 7
#define BTA_DM_BUSY_LEVEL_EVT 8

#define HCI_LKEY_TYPE_COMBINATION 0
#define HCI_ERR_PEER_POWER_OFF 0x15

typedef struct {
    BD_ADDR bd_addr;
} tBTA_DM_ENABLE;

typedef struct {
    BD_ADDR bd_addr;
    BD_NAME bd_name;
    DEV_CLASS dev_class;
} tBTA_DM_PIN_REQ;

typedef struct {
    BD_ADDR bd_addr;
    BD_NAME bd_name;
    u8 key_present;
    LINK_KEY key;
    u8 success;
} tBTA_DM_AUTH_CMPL;

typedef struct {
    BD_ADDR bd_addr;
    BD_NAME bd_name;
    u8 service;
} tBTA_DM_AUTHORIZE;

typedef struct {
    BD_ADDR bd_addr;
} tBTA_DM_LINK_UP;

typedef struct {
    BD_ADDR bd_addr;
    u8 status;
} tBTA_DM_LINK_DOWN;

typedef struct {
    BD_ADDR bd_addr;
    u8 mask;
    s8 rssi_value;
    u8 link_quality_value;
} tBTA_DM_SIG_STRENGTH;

typedef union {
    tBTA_DM_ENABLE enable;
    tBTA_DM_PIN_REQ pin_req;
    tBTA_DM_AUTH_CMPL auth_cmpl;
    tBTA_DM_AUTHORIZE authorize;
    tBTA_DM_LINK_UP link_up;
    tBTA_DM_LINK_DOWN link_down;
    tBTA_DM_SIG_STRENGTH sig_strength;
} tBTA_DM_SEC;

typedef u8 tBTA_DM_SEC_EVT;
typedef void(tBTA_DM_SEC_CBACK)(tBTA_DM_SEC_EVT event, tBTA_DM_SEC* p_data);

// HID host
#define BTA_HH_PROTO_RPT_MODE 0
#define BTA_HH_PROTO_BOOT_MODE 1

#define BTA_HH_ENABLE_EVT 0
#define BTA_HH_DISABLE_EVT 1
#define BTA_HH_OPEN_EVT 2
#define BTA_HH_CLOSE_EVT 3
#define BTA_HH_GET_RPT_EVT 4
#define BTA_HH_SET_RPT_EVT 5
#define BTA_HH_GET_PROTO_EVT 6
#define BTA_HH_SET_PROTO_EVT 7
#define BTA_HH_GET_IDLE_EVT 8
#define BTA_HH_SET_IDLE_EVT 9
#define BTA_HH_GET_DSCP_EVT 10
#define BTA_HH_ADD_DEV_EVT 11
#define BTA_HH_RMV_DEV_EVT 12
#define BTA_HH_VC_UNPLUG_EVT 13
#define BTA_HH_ACL_QUEUE_INFO_EVT 15

enum {
    BTA_HH_OK = 0,
    BTA_HH_HS_ERROR = 5,
    BTA_HH_ERR = 6,
    BTA_HH_ERR_SDP = 7,
    BTA_HH_ERR_PROTO = 8,
    BTA_HH_ERR_DB_FULL = 9,
    BTA_HH_ERR_TOD_UNKNOWN = 10,
    BTA_HH_ERR_AUTH_FAILED = 12,
    BTA_HH_ERR_HDL = 13,
    BTA_HH_ERR_BUSY = 16,
    BTA_HH_ERR_TOD_UNSPT = 255,
};

#define BTA_HH_RECONN_INIT 0x0004
#define BTA_HH_BATTERY_POWER 0x0010
#define BTA_HH_REMOTE_WAKE 0x0020
#define BTA_HH_SUP_TOUT_AVLBL 0x0040
#define BTA_HH_SEC_REQUIRED 0x8000

typedef u8 tBTA_HH_PROTO_MODE;
typedef u8 tBTA_HH_STATUS;
typedef u16 tBTA_HH_ATTR_MASK;

typedef struct {
    BD_ADDR bda;
    tBTA_HH_STATUS status;
    u8 handle;
} tBTA_HH_CONN;

typedef struct {
    tBTA_HH_STATUS status;
    u8 handle;
} tBTA_HH_CBDATA;

typedef struct {
    u16 dl_len;
    u8* dsc_list;
} tBTA_HH_DEV_DESCR;

typedef struct {
    tBTA_HH_STATUS status;
    u8 handle;

    union {
        tBTA_HH_PROTO_MODE proto_mode;
        BT_HDR rpt_data;
        u8 idle_rate;
    } rsp_data;
} tBTA_HH_HSDATA;

typedef struct {
    u8 handle;
    u16 num_queued;
    u16 num_not_acked;
} tBTA_HH_ACL_QUEUE;

typedef struct {
    u16 num_avail_buffs;
    u16 num_buffs;
    u16 num_links;
    tBTA_HH_ACL_QUEUE queue_info[4];
} tBTA_HH_ACL_QUEUE_INFO;

typedef union {
    tBTA_HH_CONN dev_info;
    tBTA_HH_CONN conn;
    tBTA_HH_CBDATA dev_status;
    tBTA_HH_STATUS status;
    tBTA_HH_DEV_DESCR dscp_info;
    tBTA_HH_HSDATA hs_data;
    tBTA_HH_ACL_QUEUE_INFO acl_queue_info;
} tBTA_HH;

typedef u16 tBTA_HH_EVT;
typedef void(tBTA_HH_CBACK)(tBTA_HH_EVT event, tBTA_HH* p_data);

// Bluetooth module
#define BTM_DEV_STATUS_UP 0
#define BTM_DEV_STATUS_DOWN 1
#define BTM_DEV_STATUS_CMD_TOUT 2

typedef struct {
    u8 hci_version;
    u16 hci_revision;
    u8 lmp_version;
    u16 manufacturer;
    u16 lmp_subversion;
} tBTM_VERSION_INFO;

typedef struct {
    u16 opcode;
    u16 param_len;
    u8 param_buf[255];
} tBTM_VSC_CMPL;

typedef u8 tBTM_DEV_STATUS;
typedef void(tBTM_CMPL_CB)(void* p1);
typedef void(tBTM_DEV_STATUS_CB)(tBTM_DEV_STATUS status);
typedef void(tBTM_VS_EVT_CB)(u8 len, u8* p);
typedef void(tBTM_VSC_CMPL_CB)(tBTM_VSC_CMPL* p1);

// Power modes
#define HCI_ENABLE_MASTER_SLAVE_SWITCH 1
#define HCI_ENABLE_SNIFF_MODE 4

#define BTM_PM_STS_ACTIVE 0
#define BTM_PM_STS_SNIFF 2

#define BTM_PM_MD_ACTIVE 0
#define BTM_PM_MD_SNIFF 2

#define BTM_PM_REG_SET 1
#define BTM_PM_REG_NOTIF 2

typedef struct {
    u16 max;
    u16 min;
    u16 attempt;
    u16 timeout;
    u8 mode;
} tBTM_PM_PWR_MD;

typedef u8 tBTM_PM_STATUS;
typedef void(tBTM_PM_STATUS_CBACK)(BD_ADDR p_bda, tBTM_PM_STATUS status, u16 value, u8 hci_status);

// Link keys stored in the module
#define BTM_CB_EVT_RETURN_LINK_KEYS 1
#define BTM_CB_EVT_READ_STORED_LINK_KEYS 2
#define BTM_CB_EVT_WRITE_STORED_LINK_KEYS 3
#define BTM_CB_EVT_DELETE_STORED_LINK_KEYS 4

typedef struct {
    u8 event;
} tBTM_STORED_LINK_KEYS_EVT;

typedef struct {
    u8 event;
    u8 num_keys;
} tBTM_RETURN_LINK_KEYS_EVT;

typedef struct {
    BD_ADDR bd_addr;
    LINK_KEY link_key;
} tBTM_BD_ADDR_LINK_KEY_PAIR;

typedef struct {
    u8 event;
    u8 status;
    u16 max_keys;
    u16 read_keys;
} tBTM_READ_STORED_LINK_KEY_COMPLETE;

typedef struct {
    u8 event;
    u8 status;
    u8 num_keys;
} tBTM_WRITE_STORED_LINK_KEY_COMPLETE;

typedef struct {
    u8 event;
    u8 status;
    u16 num_keys;
} tBTM_DELETE_STORED_LINK_KEY_COMPLETE;

u8 BTA_Init(void);
void BTA_CleanUp(void (*p_cb)(tBTA_STATUS status));
tBTA_STATUS BTA_EnableBluetooth(tBTA_DM_SEC_CBACK* p_cback);
void BTA_DisableBluetooth(void);

tBTA_STATUS BTA_DmAddDevice(BD_ADDR bd_addr, LINK_KEY link_key, tBTA_SERVICE_MASK trusted_mask, u8 is_trusted);
tBTA_STATUS BTA_DmRemoveDevice(BD_ADDR bd_addr);
void BTA_DmSearch(tBTA_DM_INQ* p_dm_inq, tBTA_SERVICE_MASK services, tBTA_DM_SEARCH_CBACK* p_cback);
void BTA_DmSearchCancel(void);
void BTA_DmPinReply(BD_ADDR bd_addr, u8 accept, u8 pin_len, u8* p_pin);
void BTA_DmSetDeviceName(char* p_name);
void BTA_DmSetVisibility(u8 disc_mode, u8 conn_mode);
void BTA_DmSendHciReset(void);

void BTA_HhEnable(tBTA_SEC sec_mask, tBTA_HH_CBACK* p_cback);
void BTA_HhAddDev(BD_ADDR bda, tBTA_HH_ATTR_MASK attr_mask, u8 sub_class, u8 app_id, tBTA_HH_DEV_DESCR descr);
void BTA_HhRemoveDev(u8 dev_handle);
void BTA_HhOpen(BD_ADDR dev_bda, tBTA_HH_PROTO_MODE mode, tBTA_SEC sec_mask);
void BTA_HhClose(u8 dev_handle);
void BTA_HhSendData(u8 dev_handle, BT_HDR* p_data);
void BTA_HhGetAclQueueInfo(void);

void bta_sys_set_trace_level(u8 level);
u8 L2CA_SetTraceLevel(u8 trace_level);
u8 SDP_SetTraceLevel(u8 new_level);

void BTM_DeviceReset(tBTM_CMPL_CB* p_cb);
tBTM_STATUS BTM_EnableTestMode(void);
tBTM_STATUS BTM_ReadStoredLinkKey(BD_ADDR bd_addr, tBTM_CMPL_CB* p_cb);
tBTM_STATUS BTM_WriteStoredLinkKey(u8 num_keys, BD_ADDR* bd_addr, LINK_KEY* link_key, tBTM_CMPL_CB* p_cb);
tBTM_STATUS BTM_DeleteStoredLinkKey(BD_ADDR bd_addr, tBTM_CMPL_CB* p_cb);
tBTM_STATUS BTM_SetPowerMode(u8 pm_id, BD_ADDR remote_bda, tBTM_PM_PWR_MD* p_mode);
tBTM_STATUS BTM_SetAfhChannels(u8 first, u8 last);
tBTM_STATUS BTM_VendorSpecificCommand(u16 opcode, u8 param_len, u8* p_param_buf, tBTM_VSC_CMPL_CB* p_cb);
tBTM_STATUS BTM_ReadLocalVersion(tBTM_VERSION_INFO* p_vers);
tBTM_STATUS BTM_SetDeviceClass(DEV_CLASS dev_class);
tBTM_STATUS BTM_RegisterForVSEvents(tBTM_VS_EVT_CB* p_cb);
tBTM_DEV_STATUS_CB* BTM_RegisterForDeviceStatusNotif(tBTM_DEV_STATUS_CB* p_cb);
tBTM_STATUS BTM_PmRegister(u8 mask, u8* p_pm_id, tBTM_PM_STATUS_CBACK* p_cb);
tBTM_STATUS BTM_WritePageTimeout(u16 timeout);
void BTM_SetDefaultLinkPolicy(u16 settings);
void BTM_SetDefaultLinkSuperTout(u16 timeout);
tBTM_STATUS btm_remove_acl(BD_ADDR bd_addr);

void* GKI_getbuf(u16 size);

// Provided by the application of the stack
void bta_hh_co_data(u8 dev_handle, u8* p_rpt, u16 len, tBTA_HH_PROTO_MODE mode, u8 sub_class, u8 app_id);
void bta_hh_co_open(u8 dev_handle, u8 sub_class, u16 attr_mask, u8 app_id);
void bta_hh_co_close(u8 dev_handle, u8 app_id);
u8 bta_dm_co_get_compress_memory(tBTA_SYS_ID id, u8** memory_p, u32* memory_size);

#ifdef __cplusplus
}
#endif

#endif
