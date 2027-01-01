#ifndef REVOLUTION_BTE_MANAGER_PRIVATE_H
#define REVOLUTION_BTE_MANAGER_PRIVATE_H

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

typedef u8 BD_FEATURES[8];
typedef u8 PIN_CODE[16];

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

#ifdef __cplusplus
}
#endif

#endif
