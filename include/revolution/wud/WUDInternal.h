#ifndef REVOLUTION_WUD_INTERNAL_H
#define REVOLUTION_WUD_INTERNAL_H

#include "revolution/bte.h"
#include "revolution/os/OSAlarm.h"
#include "revolution/wud.h"
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ADDRESS_FORMAT "%02x:%02x:%02x:%02x:%02x:%02x"
#define ADDRESS_ARGS(a) (a)[0], (a)[1], (a)[2], (a)[3], (a)[4], (a)[5]

#define CompareAddress(lhs, rhs) memcmp(lhs, rhs, BD_ADDR_LEN)
#define CopyAddress(dst, src) memcpy(dst, src, BD_ADDR_LEN)

// Names that the Wii Remote and the balance board give to the Bluetooth stack
#define IsRemoteName(name) (memcmp(name, "Nintendo RVL-CNT", 16) == 0)
#define IsBoardName(name) (memcmp(name, "Nintendo RVL-WBC", 16) == 0)

// WUDDevInfo status
#define WUD_DEV_UNUSED 0
#define WUD_DEV_REGISTERED 1
#define WUD_DEV_OPENING 2
#define WUD_DEV_LINKED 3
#define WUD_DEV_ACTIVE 8
#define WUD_DEV_SNIFF 9
#define WUD_DEV_AUTHENTICATED 12

// WUDDevInfo pairing: how the device was paired, and if it was already known
#define WUD_PAIR_STANDARD 0
#define WUD_PAIR_SIMPLE 1
#define WUD_PAIR_STANDARD_KNOWN 2
#define WUD_PAIR_SIMPLE_KNOWN 3
#define WUD_PAIR_STANDARD_RENEWED 4
#define WUD_PAIR_SIMPLE_TO_STANDARD 5

// WUDDevInfo linkKeyStorage
#define WUD_KEY_NOT_STORED 0
#define WUD_KEY_IN_MODULE 1
#define WUD_KEY_IN_SETTINGS 2
#define WUD_KEY_IN_BOTH 3

#define WUD_SYNC_STANDARD 0
#define WUD_SYNC_SIMPLE 1

#define SYNC_IDLE 0
#define SYNC_PREPARE_SEARCH 1
#define SYNC_START_SEARCH 2
#define SYNC_WAIT_SEARCH_RESULT 3
#define SYNC_CHECK_SEARCH_RESULT 4
#define SYNC_FIND_DEVICE 5
#define SYNC_CONNECTING 6
#define SYNC_STORE_LINK_KEY 7
#define SYNC_WAIT_LINK_KEY_STORED 8
#define SYNC_WAIT_LINK_KEY_READ 10
#define SYNC_FLUSHING_SETTINGS 13
#define SYNC_DONE 14
#define SYNC_CONNECT 15
#define SYNC_PREPARE_KNOWN_DEVICE 16
#define SYNC_PREPARE_UNKNOWN_DEVICE 17
#define SYNC_REGISTER_DEVICE 18
#define SYNC_NEW_SIMPLE_DEVICE 19
#define SYNC_NEW_STANDARD_DEVICE 20
#define SYNC_SIMPLE_TO_STANDARD 21
#define SYNC_STORE_DEVICE_INFO 22
#define SYNC_COMPLETE 23
#define SYNC_WAIT_INCOMING 24
#define SYNC_FLUSH_SETTINGS 25
#define SYNC_CANCEL_SEARCH 26
#define SYNC_WAIT_START_SEARCH 29
#define SYNC_ERROR 255

#define DELETE_IDLE 0
#define DELETE_REFUSE_CONNECTIONS 1
#define DELETE_DISCONNECT 2
#define DELETE_DEVICES 3
#define DELETE_SETTINGS 5
#define DELETE_FLUSHING_SETTINGS 6
#define DELETE_WAITING 7
#define DELETE_DONE 8

// The balance board pairing is copied to the save data of its game, during a sync or a delete
#define BOARD_SAVE_OPEN 100
#define BOARD_SAVE_SEEK 101
#define BOARD_SAVE_WRITE 102
#define BOARD_SAVE_CLOSE 103

#define LINK_KEY_IDLE 0
#define LINK_KEY_READING 1
#define LINK_KEY_WRITING 2
#define LINK_KEY_DELETING 3

#define STACK_IDLE 0
#define STACK_READ_LINK_KEYS 1
#define STACK_CHECK_DEVICES 2
#define STACK_DONE 3
#define STACK_READY 4

#define INIT_IDLE 0
#define INIT_WAIT 1
#define INIT_LOAD_BOARD_SAVE 2
#define INIT_LOAD_DEVICES 3
#define INIT_FLUSHING_SETTINGS 4
#define INIT_ENABLE_BLUETOOTH 5
#define INIT_READY 6

#define SHUTDOWN_IDLE 0
#define SHUTDOWN_STORE_SETTINGS 1
#define SHUTDOWN_FLUSHING_SETTINGS 2
#define SHUTDOWN_DONE 3

typedef struct WUDDevInfoList {
    WUDDevInfo* info;
    struct WUDDevInfoList* prev;
    struct WUDDevInfoList* next;
} WUDDevInfoList;

typedef struct WUDControlBlock {
    WUDSyncDeviceCallback syncStandardCallback;
    WUDSyncDeviceCallback syncSimpleCallback;
    WUDClearDeviceCallback clearCallback;
    u8 syncState;
    u8 deleteState;
    u8 linkKeyState;
    u8 stackState;
    u8 initState;
    u8 shutdownState;
    u8 standardCount;
    u8 simpleCount;
    // Both lists go from the most to the least recently used device
    WUDDevInfoList* simpleHead;
    WUDDevInfoList* simpleTail;
    WUDDevInfoList simpleList[WUD_MAX_SIMPLE_DEVICES];
    WUDDevInfoList* standardHead;
    WUDDevInfoList* standardTail;
    WUDDevInfoList standardList[WUD_MAX_STANDARD_DEVICES];
    WUDDevInfo standardDevices[WUD_MAX_STANDARD_DEVICES];
    WUDDevInfo simpleDevices[WUD_MAX_SIMPLE_DEVICES];
    u8 connectedCount;
    u8 linkedCount;
    u8 syncedCount;
    u8 fastSync;
    s8 syncLoops;
    u8 syncType;
    u8 connectable;
    u8 discoverable;
    WUDHidRecvCallback receiveCallback;
    WUDHidConnCallback connectCallback;
    WUDAllocFunc alloc;
    WUDFreeFunc free;
    BD_ADDR lastKeyAddress;
    BD_ADDR hostAddress;
    s8 libStatus;
    u8 serialPortStatus;
    u8 powerId;
    s8 minRssi;
    OSAlarm alarm;
    u32 hidFlags;
    u16 availableBuffers;
    u16 totalBuffers;
    s16 searchDelay;
    s16 incomingDelay;
} WUDControlBlock;

extern WUDControlBlock _wcb;

void WUD_DEBUGPrint(const char* format, ...);
void WUDHidHostCallback(tBTA_HH_EVT event, tBTA_HH* data);

void WUDiRegisterDevice(BD_ADDR address);
void WUDiRemoveDevice(BD_ADDR address);
WUDDevInfo* WUDiGetDevInfo(BD_ADDR address);
WUDDevInfo* WUDiGetDiscoverDevice(void);

void WUDiMoveTopSmpDevInfoPtr(WUDDevInfo* info);
void WUDiMoveBottomSmpDevInfoPtr(WUDDevInfo* info);
void WUDiMoveTopOfDisconnectedSmpDevice(WUDDevInfo* info);
void WUDiMoveTopStdDevInfoPtr(WUDDevInfo* info);
void WUDiMoveBottomStdDevInfoPtr(WUDDevInfo* info);
void WUDiMoveTopOfDisconnectedStdDevice(WUDDevInfo* info);
void WUDiMoveTopOfUnusedStdDevice(WUDDevInfo* info);

void WUDiSetDevAddrForHandle(u8 handle, BD_ADDR address);
BD_ADDR_PTR WUDiGetDevAddrForHandle(u8 handle);
void WUDiSetQueueSizeForHandle(u8 handle, u16 size);
void WUDiSetNotAckNumForHandle(u8 handle, u16 count);

#ifdef __cplusplus
}
#endif

#endif
