#ifndef REVOLUTION_WUD_H
#define REVOLUTION_WUD_H

#include "revolution/bte.h"
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// Devices paired with the sync button are kept in the settings, the others are forgotten at power off
#define WUD_MAX_STANDARD_DEVICES 10
#define WUD_MAX_SIMPLE_DEVICES 6
#define WUD_MAX_DEVICES (WUD_MAX_STANDARD_DEVICES + WUD_MAX_SIMPLE_DEVICES)
#define WUD_MAX_CHANNELS 4
#define WUD_DEV_HANDLE_INVALID -1

#define WUD_LIB_OFF 0
#define WUD_LIB_ENABLING 1
#define WUD_LIB_ENABLED 2
#define WUD_LIB_READY 3
#define WUD_LIB_DISABLING 4

#define WUD_SYNC_WAITING 0
#define WUD_SYNC_DONE 1

#define WUD_CLEAR_BUSY -1
#define WUD_CLEAR_WAITING 0
#define WUD_CLEAR_DONE 1

// Description of a device as it is kept in the settings
typedef struct WUDDevConfig {
    char name[20];
    u8 linkKey[LINK_KEY_LEN];
    u8 reserved[28];
} WUDDevConfig;

typedef struct WUDDevInfo {
    WUDDevConfig config;
    BD_ADDR address;
    LINK_KEY linkKey;
    u8 handle;
    u8 subclass;
    u8 appId;
    u8 status;
    s8 pinCodeSent;
    u8 pairing;
    u8 linkKeyStorage;
    u16 attributes;
} WUDDevInfo;

typedef void* (*WUDAllocFunc)(u32 size);
typedef u8 (*WUDFreeFunc)(void* block);
typedef void (*WUDSyncDeviceCallback)(s32 result, s32 count);
typedef void (*WUDClearDeviceCallback)(s32 result);
typedef void (*WUDHidConnCallback)(WUDDevInfo* info, u8 open);
typedef void (*WUDHidRecvCallback)(u8 handle, u8* report, u16 length);

BOOL WUDInit(void);
void WUDShutdown(BOOL saveSimpleDevices);
void WUDRegisterAllocator(WUDAllocFunc alloc, WUDFreeFunc free);
int WUDGetStatus(void);
u8 WUDGetBufferStatus(void);
BOOL WUDIsBusy(void);

WUDSyncDeviceCallback WUDSetSyncSimpleCallback(WUDSyncDeviceCallback callback);
WUDClearDeviceCallback WUDSetClearDeviceCallback(WUDClearDeviceCallback callback);
WUDHidRecvCallback WUDSetHidRecvCallback(WUDHidRecvCallback callback);
WUDHidConnCallback WUDSetHidConnCallback(WUDHidConnCallback callback);

BOOL WUDStartSyncSpDevice(void);
BOOL WUDStartFastSyncSimple(void);
BOOL WUDCancelSyncDevice(void);
BOOL WUDStopSyncSimple(void);
BOOL WUDStartClearDevice(void);

void WUDSetSniffMode(BD_ADDR address, s32 interval);
BOOL WUDSetDisableChannel(s8 channel);
void WUDSetVisibility(u8 discoverable, u8 connectable);
void WUDSetDeviceHistory(s32 chan, BD_ADDR address);
BOOL WUDIsLatestDevice(s32 chan, BD_ADDR address);
void WUDUpdateSCSetting(void);
BOOL WUDIsLinkedWBC(void);

BD_ADDR_PTR _WUDGetDevAddr(u8 handle);
u16 _WUDGetQueuedSize(s8 handle);
u16 _WUDGetNotAckedSize(s8 handle);
u8 _WUDGetLinkNumber(void);

#ifdef __cplusplus
}
#endif

#endif
