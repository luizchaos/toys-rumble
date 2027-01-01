#ifndef REVOLUTION_BTE_HID_H
#define REVOLUTION_BTE_HID_H

#include "revolution/bte_manager.h"
#include "revolution/bte_sdp.h"

#ifdef __cplusplus
extern "C" {
#endif

// The controllers, keyboards... (HID): we are the host

#define HID_SERVICE_CONTROL 0x11
#define HID_SERVICE_INTERRUPT 0x13

enum {
    HID_OK,
    HID_NOT_REGISTERED,
    HID_ALREADY_REGISTERED,
    HID_NO_RESOURCES,
    HID_NO_CONNECTION,
    HID_BAD_ARGUMENT,
    HID_NOT_SUPPORTED,
    HID_UNKNOWN_COMMAND,
    HID_CONGESTED,
    HID_CONNECTING,
    HID_ALREADY_CONNECTED,
    HID_DISCONNECTING,
    HID_CONNECTABLE_FAILED,
    HID_UNKNOWN_HOST,
    HID_CHANNEL_FAILED,
    HID_AUTHENTICATION_FAILED,
    HID_SEARCH_BUSY,
};

// Reasons of a close
enum {
    HID_REASON_CONNECT = 0x100,
    HID_REASON_REQUEST = 0x200,
    HID_REASON_CONFIG = 0x400,
};

enum {
    HID_MESSAGE_HANDSHAKE = 0,
    HID_MESSAGE_CONTROL = 1,
    HID_MESSAGE_GET_REPORT = 4,
    HID_MESSAGE_SET_REPORT = 5,
    HID_MESSAGE_GET_PROTOCOL = 6,
    HID_MESSAGE_SET_PROTOCOL = 7,
    HID_MESSAGE_GET_IDLE = 8,
    HID_MESSAGE_SET_IDLE = 9,
    HID_MESSAGE_DATA = 10,
    HID_MESSAGE_MORE_DATA = 11,
};

#define HID_CONTROL_UNPLUG 5

#define HID_MESSAGE_TYPE(header) (((header) >> 4) & 0xF)
#define HID_MESSAGE_PARAM(header) ((header)&0xF)
#define HID_HEADER(type, param) (u8)(((type) << 4) | ((param)&0xF))

enum {
    HID_STATE_IDLE,
    HID_STATE_CONTROL,
    HID_STATE_INTERRUPT,
    HID_STATE_CONFIG,
    HID_STATE_CONNECTED,
    HID_STATE_DISCONNECTING,
    HID_STATE_SECURITY,
};

enum {
    HID_FLAG_IS_OUT = 1,
    HID_FLAG_PEER_CONTROL = 2, // Configured
    HID_FLAG_OUR_CONTROL = 4,
    HID_FLAG_PEER_INTERRUPT = 8,
    HID_FLAG_OUR_INTERRUPT = 0x10,
    HID_FLAG_ALL_CONFIGURED = 0x1E,
    HID_FLAG_CONGESTED = 0x20,
};

typedef struct HidConnection {
    u8 state;
    u8 flags;
    u8 controlRequest;
    u16 control;
    u16 interrupt;
    u16 peerMtu;
    u16 reason;
    BtTimer timer;
} HidConnection;

// What a device says of itself

#define HID_NAME_SIZE 32

typedef struct HidDescriptor {
    u16 size;
    u8* data;
} HidDescriptor;

typedef struct HidInfo {
    char name[HID_NAME_SIZE];
    char description[HID_NAME_SIZE];
    char provider[HID_NAME_SIZE];
    u16 release;
    u16 parserVersion;
    u8 subclass;
    u8 country;
    u16 timeout;
    HidDescriptor descriptor;
    SdpFoundRecord* record;
} HidInfo;

enum {
    HID_HAS_VIRTUAL_CABLE = 1,
    HID_IS_CONNECTABLE = 2,
    HID_RECONNECTS = 4,
    HID_DISABLES_SDP = 8,
    HID_HAS_BATTERY = 0x10,
    HID_WAKES = 0x20,
    HID_HAS_TIMEOUT = 0x40,
    HID_IS_SECURE = 0x8000,
};

// --------------------------------------------------------------------------------------------------------------- Host

#define HID_DEVICES 16
#define HID_HOST_MTU 640
#define HID_LOG(level, call) BT_LOG(gHidHost.traceLevel, level, call)

enum {
    HID_SEARCH_NO_SERVICE = SDP_BAD_ARGUMENT + 1,
    HID_SEARCH_NO_DESCRIPTOR,
};

enum {
    HID_EVENT_OPEN,
    HID_EVENT_CLOSE,
    HID_EVENT_RETRY,
    HID_EVENT_INTERRUPT_DATA,
    HID_EVENT_INTERRUPT_MORE,
    HID_EVENT_CONTROL_DATA,
    HID_EVENT_CONTROL_MORE,
    HID_EVENT_HANDSHAKE,
    HID_EVENT_UNPLUG,
};

typedef void (*HidSearchCallback)(u16 result, u16 attributes, HidInfo* info);
typedef void (*HidCallback)(u8 device, u8 event, u32 data, BT_HDR* message);

typedef struct HidDevice {
    u8 isUsed;
    BD_ADDR address;
    u16 attributes;
    u8 isConnected;
    u8 substate;
    u8 tries;
    HidConnection connection;
} HidDevice;

typedef struct HidHost {
    HidDevice devices[HID_DEVICES];
    HidCallback callback;
    L2cConfig config;
    u8 isSearching;
    HidSearchCallback searchCallback;
    SdpSearch* search;
    HidInfo info;
    u8 isRegistered;
    u8 traceLevel;
} HidHost;

extern HidHost gHidHost;

void HID_HostInit(void);
u8 HID_HostRegister(HidCallback callback);
u8 HID_HostDeregister(void);
u8 HID_HostGetSDPRecord(BD_ADDR address, SdpSearch* search, u32 size, HidSearchCallback callback);
u8 HID_HostAddDev(BD_ADDR address, u16 attributes, u8* device);
u8 HID_HostRemoveDev(u8 device);
u8 HID_HostOpenDev(u8 device);
u8 HID_HostWriteDev(u8 device, u8 type, u8 param, u16 value, u8 report, BT_HDR* message);
u8 HID_HostCloseDev(u8 device);
u8 HID_HostSetSecurityLevel(char* name, u8 level);

u8 hidh_conn_reg(void);
void hidh_conn_dereg(void);
u8 hidh_conn_initiate(u8 device);
u8 hidh_conn_disconnect(u8 device);
u8 hidh_conn_snd_data(u8 device, u8 type, u8 param, u16 value, u8 report, BT_HDR* message);

// ------------------------------------------------------------------------------------------------------------- Device

// The other side, that we never are

#define HIDD_TRACE HID_TRACE
#define HIDD_LOG(level, call) BT_LOG(gHidDevice.traceLevel, level, call)

enum {
    HIDD_EVENT_OPEN,
    HIDD_EVENT_CLOSE,
    HIDD_EVENT_RETRY,
    HIDD_EVENT_POWER_MODE,
    HIDD_EVENT_POWER_FAILED,
};

#define HIDD_POWER_ACTIVE 0
#define HIDD_POWER_SNIFF 2
#define HIDD_POWER_PARK 3
#define HIDD_POWER_NONE 0xFF

enum {
    HIDD_IS_ACTIVE,
    HIDD_IS_IDLE,
    HIDD_IS_SUSPENDED,
    HIDD_ACTIVITIES,
};

typedef struct HiddPower {
    u8 mode;
    u16 interval;
} HiddPower;

typedef struct HiddFlows {
    L2cFlow control;
    L2cFlow interrupt;
    L2cFlow link;
} HiddFlows;

typedef void (*HiddCallback)(u8 event, u32 data, void* more);

typedef struct HiddControl {
    BD_ADDR host;
    u8 isHostKnown;
    u8 hasVirtualCable;
    u8 isConnected;
    u8 tries;
    u8 security;
    u16 reportSize;
    HidConnection connection;
    BtTimer idleTimer;
    BtmPowerMode powerModes[HIDD_ACTIVITIES];
    HiddPower power;
    u8 isPowerBusy;
    u8 activity;
    BtmPowerMode wantedPower;
    u8 usesQos;
    u8 isUnplugging;
    HiddFlows flows;
    HiddCallback callback;
    L2cConfig controlConfig;
    L2cConfig interruptConfig;
    u8 isRegistered;
    u8 traceLevel;
} HiddControl;

extern HiddControl gHidDevice;

void HID_DevInit(void);
u8 hidd_conn_initiate(void);
void hidd_proc_repage_timeout(void);
u8 hidd_pm_set_now(BtmPowerMode* mode);
u8 hidd_pm_set_power_mode(BtmPowerMode* mode);
void hidd_pm_proc_mode_change(u8 status, u8 mode, u16 interval);
void hidd_pm_inact_timeout(void);
u8 hidd_pm_start(void);

#ifdef __cplusplus
}
#endif

#endif
