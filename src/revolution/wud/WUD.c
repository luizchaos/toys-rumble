#include "revolution/nand.h"
#include "revolution/os.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSError.h"
#include "revolution/sc.h"
#include "revolution/wud/WUDInternal.h"
#include "stddef.h"
#include "string.h"

#define KEY_FORMAT "%02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x"
#define KEY_ARGS(k) \
    (k)[0], (k)[1], (k)[2], (k)[3], (k)[4], (k)[5], (k)[6], (k)[7], (k)[8], (k)[9], (k)[10], (k)[11], (k)[12], \
        (k)[13], (k)[14], (k)[15]
#define HALF_KEY_ARGS(k) (k)[0], (k)[1], (k)[2], (k)[3], (k)[4], (k)[5], (k)[6], (k)[7]

// Vendor commands of the Bluetooth module
#define VENDOR_SUPER_PEEK_POKE 0xFC0A
#define VENDOR_WRITE_RAM 0xFC4C
#define VENDOR_INSTALL_PATCHES 0xFC4F
#define VENDOR_MAX_LENGTH 255

// Vendor events of the Bluetooth module
#define EVENT_START_PAIRING 8
#define EVENT_DELETE_ALL_KEYS 9
#define EVENT_SERIAL_PORT_STATUS 10
#define EVENT_WATCHDOG_RESET 16

// The runtime patch is made for this revision of the firmware
#define PATCHED_FIRMWARE 167

#define REMOTE_ATTRIBUTES \
    (BTA_HH_BATTERY_POWER | BTA_HH_REMOTE_WAKE | BTA_HH_SUP_TOUT_AVLBL | BTA_HH_SEC_REQUIRED | BTA_HH_RECONN_INIT)
#define REMOTE_SUBCLASS 2
#define REMOTE_APP_ID 3

#define MIN_RSSI -65
#define SNIFF_INTERVAL 8
#define BOOT_DELAY 500

#define PAGE_TIMEOUT_SHORT 6400
#define PAGE_TIMEOUT_DEFAULT 32768
#define LINK_SUPERVISION_TIMEOUT 3200

// The settings have room for 16 devices: 10 paired ones, the last one of each channel and the balance board
#define HISTORY_ENTRY(chan) (WUD_MAX_STANDARD_DEVICES + (chan))
#define BOARD_ENTRY 14
#define CONFIG_NAME_LENGTH 19

// The Japanese release of the balance board game keeps the pairing in its save data
#define BOARD_GAME_REGION 0
#define BOARD_GAME_CODE "RFNJ"
#define BOARD_SAVE_PATH "/title/00010004/52464e4a/data/RPHealth.dat"
#define BOARD_SAVE_SIZE 0x4B000
#define BOARD_PAIRING_OFFSET 0x4AF18
#define BOARD_PAIRING_SIZE 128
#define BOARD_WRITE_SIZE (BOARD_PAIRING_SIZE + 4)

#define NAND_PHASE_START 0
#define NAND_PHASE_OPEN 1
#define NAND_PHASE_SEEK 2
#define NAND_PHASE_READ 3
#define NAND_PHASE_PARSE 4
#define NAND_PHASE_CLOSE 5
#define NAND_PHASE_DONE 6
#define NAND_PHASE_ERROR 255

typedef struct PatchCommand {
    u8 slot;
    u8 address[4];
    u8 code[8];
} PatchCommand;

typedef struct PatchCommandList {
    u8 count;
    PatchCommand commands[1];
} PatchCommandList;

#define MAX_PATCHES (VENDOR_MAX_LENGTH / (s32)sizeof(PatchCommand))

// Followed by the code to copy
typedef struct PatchHeader {
    u8 address[4];
    u8 size[4];
} PatchHeader;

typedef struct BoardPairing {
    BD_ADDR address;
    LINK_KEY linkKey;
    WUDDevConfig config;
    u8 reserved[42];
    u32 checksum;
    u8 padding[28];
} BoardPairing;

typedef struct DiscoveredDevice {
    BD_ADDR address;
    char name[64];
    u8 unknown46[186];
    tBTA_SERVICE_MASK services;
    u8 unknown104[4];
} DiscoveredDevice;

extern OSTime __OSStartTime;

void __wudSyncHandler0(OSAlarm* alarm, OSContext* context);
void __wudEnableStackHandler0(OSAlarm* alarm, OSContext* context);
void __wudInitHandler0(OSAlarm* alarm, OSContext* context);
void __wudInitSub(void);
void __wudInstallPatchCallback(tBTM_VSC_CMPL* p1);
void __wudWritePatchCallback(tBTM_VSC_CMPL* p1);
void __wudRemovePatchCallback(tBTM_VSC_CMPL* p1);
void __wudSuperPeekPokeCallback(tBTM_VSC_CMPL* p1);
void __wudSecurityEventStackCallback(tBTA_DM_SEC_EVT event, tBTA_DM_SEC* data);
void __wudSearchEventStackCallback(tBTA_DM_SEARCH_EVT event, tBTA_DM_SEARCH* data);
void __wudDeviceStatusEventStackCallback(tBTM_DEV_STATUS status);
void __wudLinkKeyEventStackCallback(void* p1);
void __wudPowerMangeEventStackCallback(BD_ADDR address, tBTM_PM_STATUS status, u16 value, u8 hciStatus);
void WUDVendorSpecificCallback(u8 length, u8* data);

static WUDDevInfo* GetDeviceByIndex(int index);
static WUDDevInfo* GetNewDevice(void);
static WUDDevInfo* GetOldestSimpleDevice(void);
static WUDDevInfo* GetOldestStandardDevice(void);
static WUDDevInfo* GetBoardDevice(void);
static u8 GetStandardCount(void);
static u8 GetSimpleCount(void);
static u8 GetConnectedCount(void);
static u8 GetConnectable(void);
static void ForgetDevice(BD_ADDR address);
static void ClearDevices(void);
static void ClearControlBlock(void);
static void ResetAuthFailures(void);
static void CheckFirmwareVersion(void);
static void InstallPatches(void);
static void WritePatch(void);
static u32 UpdateBoardChecksum(void* data, u32 length, u32 checksum);
static u8 LoadBoardSave(void);

// HID report descriptor of the Wii Remote. It never sends it, so the host has its own copy
static u8 sRemoteDescriptor[] = {
    0x05, 0x01, 0x09, 0x05, 0xA1, 0x01,
    // Output reports
    0x85, 0x10, 0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x01, 0x06, 0x00, 0xFF, 0x09, 0x01, 0x91, 0x00,
    0x85, 0x11, 0x95, 0x01, 0x09, 0x01, 0x91, 0x00,
    0x85, 0x12, 0x95, 0x02, 0x09, 0x01, 0x91, 0x00,
    0x85, 0x13, 0x95, 0x01, 0x09, 0x01, 0x91, 0x00,
    0x85, 0x14, 0x95, 0x01, 0x09, 0x01, 0x91, 0x00,
    0x85, 0x15, 0x95, 0x01, 0x09, 0x01, 0x91, 0x00,
    0x85, 0x16, 0x95, 0x15, 0x09, 0x01, 0x91, 0x00,
    0x85, 0x17, 0x95, 0x06, 0x09, 0x01, 0x91, 0x00,
    0x85, 0x18, 0x95, 0x15, 0x09, 0x01, 0x91, 0x00,
    0x85, 0x19, 0x95, 0x01, 0x09, 0x01, 0x91, 0x00,
    0x85, 0x1A, 0x95, 0x01, 0x09, 0x01, 0x91, 0x00,
    // Input reports
    0x85, 0x20, 0x95, 0x06, 0x09, 0x01, 0x81, 0x00,
    0x85, 0x21, 0x95, 0x15, 0x09, 0x01, 0x81, 0x00,
    0x85, 0x22, 0x95, 0x04, 0x09, 0x01, 0x81, 0x00,
    0x85, 0x30, 0x95, 0x02, 0x09, 0x01, 0x81, 0x00,
    0x85, 0x31, 0x95, 0x05, 0x09, 0x01, 0x81, 0x00,
    0x85, 0x32, 0x95, 0x0A, 0x09, 0x01, 0x81, 0x00,
    0x85, 0x33, 0x95, 0x11, 0x09, 0x01, 0x81, 0x00,
    0x85, 0x34, 0x95, 0x15, 0x09, 0x01, 0x81, 0x00,
    0x85, 0x35, 0x95, 0x15, 0x09, 0x01, 0x81, 0x00,
    0x85, 0x36, 0x95, 0x15, 0x09, 0x01, 0x81, 0x00,
    0x85, 0x37, 0x95, 0x15, 0x09, 0x01, 0x81, 0x00,
    0x85, 0x3D, 0x95, 0x15, 0x09, 0x01, 0x81, 0x00,
    0x85, 0x3E, 0x95, 0x15, 0x09, 0x01, 0x81, 0x00,
    0x85, 0x3F, 0x95, 0x15, 0x09, 0x01, 0x81, 0x00,
    0xC0,
};

static u8 sPeekPokeCommand[] = {0x05, 0x00, 0x9A, 0x0E, 0x00, 0x01, 0x00, 0x00, 0x00};

// Firmware patch of the Bluetooth module, taken from the original executable
static u8 sPatchData[] = {
#include "assets/revolution/wud/sPatchData.inc"
};

static u8 sPatchCommands[] = {
#include "assets/revolution/wud/sPatchCommands.inc"
};

// Clears 24 bytes of the module RAM, at 0x00083630
static u8 sResetAuthCommand[28] = {0x30, 0x36, 0x08, 0x00};

static u8 sDiscoveredCount;
static s8 sDiscoveredRssi;
static u8 sSyncTarget;
static u8 sSettingsChanged;
static u32 sPatchSize;
static s32 sPatchOffset;
static u32 sPatchAddress;
static u8 sPatchCount;
static u8 sPatchesInstalled;
static u8 sNandBusy;
static int sNandPhase;
static u32 sBoardSaveChecksum;
__declspec(weak) BOOL _linkedWBC;
__declspec(weak) void (*_initWBC)(void);
static u8* sBoardSaveBuffer;
static u8 sTraceLevel;
static u8 sRemovePatchCommand;
static BOOL sSyncCanceled;
static BOOL sSettingsLoaded;
static BOOL sInitialized;

static BoardPairing sBoardPairing __attribute__((aligned(32)));
static NANDFileInfo sBoardSaveFile;
static NANDCommandBlock sBoardSaveCommand;
static u8 sAlarmStack[0x1000] __attribute__((aligned(32)));
static SCBtCmpDevInfoArray sSimpleSettings;

WUDControlBlock _wcb;
static DiscoveredDevice sDiscovered;
WUDDevInfo _work;
SCBtDeviceInfoArray _scArray;
BD_ADDR_PTR _dev_handle_to_bda[WUD_MAX_DEVICES];
u16 _dev_handle_queue_size[WUD_MAX_DEVICES];
u16 _dev_handle_notack_num[WUD_MAX_DEVICES];

// The alarm handlers run in an own stack
#define RunOnAlarmStack(alarm, context, handler) \
    OSSwitchFiberEx((u32)(alarm), (u32)(context), 0, 0, (u32)(handler), (u32)sAlarmStack + sizeof(sAlarmStack))

BOOL WUDIsLinkedWBC(void) {
    return _linkedWBC;
}

void* App_MEMalloc(u32 size) {
    WUD_DEBUGPrint("App_MEMalloc\n");
    return _wcb.alloc(size);
}

u8 App_MEMfree(void* block) {
    WUDControlBlock* wcb = &_wcb;
    u8 result;

    WUD_DEBUGPrint("App_MEMfree\n");
    result = wcb->free(block);
    return result;
}

static void ReverseAddress(BD_ADDR_PTR dst, BD_ADDR src) {
    BOOL enabled;
    int i;

    enabled = OSDisableInterrupts();
    for (i = 0; i < BD_ADDR_LEN; i++) {
        dst[i] = src[BD_ADDR_LEN - 1 - i];
    }
    OSRestoreInterrupts(enabled);
}

// The PIN code is the address of the console for the sync button, and the one of the remote for its 1 and 2 buttons
static int SendPinCode(BD_ADDR address) {
    BD_ADDR pin;
    BD_ADDR_PTR source = _wcb.syncType == WUD_SYNC_STANDARD ? _wcb.hostAddress : address;

    if (_work.pairing == WUD_PAIR_STANDARD_RENEWED) {
        WUDiRemoveDevice(_work.address);
        btm_remove_acl(_work.address);
    }

    _work.pinCodeSent = TRUE;
    ReverseAddress(pin, source);
    BTA_DmPinReply(address, TRUE, BD_ADDR_LEN, pin);
    return 0;
}

static void ClearDiscovered(void) {
    sDiscoveredCount = 0;
    memset(&sDiscovered, 0, sizeof(sDiscovered));
}

static BOOL IsLinkKeyBusy(void) {
    return _wcb.linkKeyState != LINK_KEY_IDLE ? TRUE : FALSE;
}

static BOOL IsSettingsBusy(void) {
    return SCCheckStatus() == SC_STATUS_BUSY ? TRUE : FALSE;
}

static void SetBoardPairing(BD_ADDR address, LINK_KEY linkKey, void* config) {
    u32 checksum;

    if (address) {
        memcpy(sBoardPairing.address, address, BD_ADDR_LEN);
    }
    if (linkKey) {
        memcpy(sBoardPairing.linkKey, linkKey, LINK_KEY_LEN);
    }
    if (config) {
        memcpy(&sBoardPairing.config, config, sizeof(WUDDevConfig));
    }

    checksum = UpdateBoardChecksum(&sBoardPairing, BOARD_PAIRING_SIZE, sBoardSaveChecksum);
    memcpy(&sBoardPairing.checksum, &checksum, sizeof(checksum));
}

static void SyncFlushCallback(u32 result) {
    WUDControlBlock* wcb = &_wcb;

    WUD_DEBUGPrint("__wudSyncFlushCallback() : %d, Sync: %d\n", result, _wcb.syncState);

    if (wcb->syncState == SYNC_IDLE) {
        return;
    }

    if (result == SC_STATUS_OK) {
        wcb->syncState = SYNC_COMPLETE;
    } else {
        wcb->syncState = SYNC_ERROR;
    }
}

static u8 SyncPrepareSearch(void) {
    WUDControlBlock* wcb = &_wcb;
    int i;
    WUDDevInfo* info;

    WUDSetVisibility(FALSE, FALSE);

    if (wcb->syncLoops == 0) {
        return SYNC_DONE;
    }

    if (_WUDGetLinkNumber() == WUD_MAX_CHANNELS && GetConnectedCount() == WUD_MAX_CHANNELS) {
        return SYNC_DONE;
    }

    // A fast sync wakes up the connected remotes first, one per call
    if (wcb->fastSync) {
        for (i = 0; i < WUD_MAX_DEVICES; i++) {
            info = GetDeviceByIndex(i);
            if (info->status == WUD_DEV_SNIFF) {
                WUDSetSniffMode(info->address, 0);
                return SYNC_PREPARE_SEARCH;
            }
        }
    }

    if (wcb->syncLoops > 0) {
        wcb->syncLoops--;
    }

    wcb->searchDelay = 50;
    return SYNC_WAIT_START_SEARCH;
}

static u8 SyncWaitStartSearch(void) {
    WUDControlBlock* wcb = &_wcb;

    if (wcb->syncLoops == 0) {
        return SYNC_DONE;
    }

    if (_WUDGetLinkNumber() == WUD_MAX_CHANNELS && GetConnectedCount() == WUD_MAX_CHANNELS) {
        return SYNC_DONE;
    }

    if (--wcb->searchDelay < 0) {
        return SYNC_START_SEARCH;
    }

    return SYNC_WAIT_START_SEARCH;
}

static u8 SyncStartSearch(void) {
    WUDControlBlock* wcb = &_wcb;
    tBTA_DM_INQ inquiry;

    inquiry.mode = BTM_LIMITED_INQUIRY;
    inquiry.max_resps = 1;
    inquiry.report_dup = FALSE;

    if (wcb->fastSync) {
        inquiry.duration = 3;
    } else if (wcb->syncType == WUD_SYNC_STANDARD) {
        inquiry.duration = _WUDGetLinkNumber() == WUD_MAX_CHANNELS - 1 ? 10 : 5;
        inquiry.duration -= wcb->syncLoops;
    } else {
        inquiry.duration = _WUDGetLinkNumber() == WUD_MAX_CHANNELS - 1 ? 8 : 3;
    }

    ClearDiscovered();
    BTA_DmSearch(&inquiry, 0, __wudSearchEventStackCallback);
    return SYNC_WAIT_SEARCH_RESULT;
}

static u8 SyncWaitSearchResult(void) {
    if (_WUDGetLinkNumber() == WUD_MAX_CHANNELS && GetConnectedCount() == WUD_MAX_CHANNELS) {
        WUD_DEBUGPrint("Cancel searching because 4 connections exist.\n");
        BTA_DmSearchCancel();
        return SYNC_CANCEL_SEARCH;
    }

    return SYNC_WAIT_SEARCH_RESULT;
}

static u8 SyncCheckSearchResult(void) {
    u8 next = SYNC_PREPARE_SEARCH;

    if (sDiscoveredCount > 0) {
        if (IsRemoteName(sDiscovered.name)) {
            next = SYNC_FIND_DEVICE;
        }
        if (WUDIsLinkedWBC() && IsBoardName(sDiscovered.name)) {
            next = SYNC_FIND_DEVICE;
        }
        // Too far away
        if (sDiscoveredRssi < _wcb.minRssi) {
            next = SYNC_PREPARE_SEARCH;
        }
    }

    // Nothing new was found, let the known remotes connect before the next search
    if (_wcb.syncType == WUD_SYNC_STANDARD && next == SYNC_PREPARE_SEARCH) {
        next = SYNC_WAIT_INCOMING;
        _wcb.incomingDelay = _WUDGetLinkNumber() == WUD_MAX_CHANNELS - 1 ? 200 : 100;
        WUDSetVisibility(FALSE, TRUE);
    }

    return next;
}

static u8 SyncWaitIncoming(void) {
    u8 next = SYNC_WAIT_INCOMING;

    if (_WUDGetLinkNumber() == WUD_MAX_CHANNELS && GetConnectedCount() == WUD_MAX_CHANNELS) {
        next = SYNC_DONE;
    }

    if (--_wcb.incomingDelay < 0) {
        next = SYNC_PREPARE_SEARCH;
    }

    return next;
}

static u8 SyncFindDevice(void) {
    WUDDevInfo* info;
    int next = SYNC_PREPARE_UNKNOWN_DEVICE;

    info = WUDiGetDevInfo(sDiscovered.address);
    if (info) {
        memcpy(&_work, info, sizeof(WUDDevInfo));
        next = SYNC_PREPARE_KNOWN_DEVICE;
    }

    return next;
}

static u8 SyncPrepareKnownDevice(void) {
    WUDDevInfo* work = &_work;

    work->status = WUD_DEV_REGISTERED;

    switch (work->pairing) {
        case WUD_PAIR_STANDARD:
        case WUD_PAIR_STANDARD_KNOWN:
        case WUD_PAIR_STANDARD_RENEWED:
        case WUD_PAIR_SIMPLE_TO_STANDARD:
            if (_wcb.syncType == WUD_SYNC_STANDARD) {
                WUDiMoveBottomStdDevInfoPtr(work);
                WUDiRemoveDevice(work->address);
                return SYNC_PREPARE_UNKNOWN_DEVICE;
            } else {
                work->pairing = WUD_PAIR_STANDARD_RENEWED;
            }
            break;
        case WUD_PAIR_SIMPLE:
        case WUD_PAIR_SIMPLE_KNOWN:
            WUDiMoveBottomSmpDevInfoPtr(work);
            WUDiRemoveDevice(_wcb.simpleTail->info->address);
            return SYNC_PREPARE_UNKNOWN_DEVICE;
    }

    return SYNC_CONNECT;
}

static u8 SyncPrepareUnknownDevice(void) {
    WUDDevInfo* work = &_work;

    work->status = WUD_DEV_REGISTERED;
    work->pairing = _wcb.syncType == WUD_SYNC_STANDARD ? WUD_PAIR_STANDARD : WUD_PAIR_SIMPLE;
    CopyAddress(work->address, sDiscovered.address);
    memcpy(&work->config, sDiscovered.name, sizeof(work->config));
    memset(work->linkKey, 0, LINK_KEY_LEN);
    return SYNC_CONNECT;
}

static u8 SyncConnect(void) {
    int next = SYNC_ERROR;

    if (IsRemoteName(sDiscovered.name)) {
        _work.status = WUD_DEV_OPENING;
        BTA_HhOpen(_work.address, BTA_HH_PROTO_RPT_MODE, BTA_SEC_AUTHENTICATE);
        next = SYNC_CONNECTING;
    }

    if (WUDIsLinkedWBC() && IsBoardName(sDiscovered.name)) {
        // Only one balance board is kept
        WUDDevInfo* info = GetBoardDevice();

        if (info != NULL) {
            WUD_DEBUGPrint("Found the registered WBC in database\n");

            if (info->status > WUD_DEV_REGISTERED) {
                return next;
            }

            if (CompareAddress(sDiscovered.address, info->address) != 0) {
                WUD_DEBUGPrint("Removed WBC data\n");
                WUDiMoveBottomStdDevInfoPtr(info);
                WUDiRemoveDevice(info->address);
            }
        }

        _work.status = WUD_DEV_OPENING;
        BTA_HhOpen(_work.address, BTA_HH_PROTO_RPT_MODE, BTA_SEC_AUTHENTICATE);
        next = SYNC_CONNECTING;
    }

    return next;
}

static u8 SyncRegisterDevice(void) {
    int next;

    switch (_work.pairing) {
        case WUD_PAIR_SIMPLE:
            next = SYNC_NEW_SIMPLE_DEVICE;
            break;
        case WUD_PAIR_STANDARD:
            next = SYNC_NEW_STANDARD_DEVICE;
            break;
        case WUD_PAIR_SIMPLE_TO_STANDARD:
            next = SYNC_SIMPLE_TO_STANDARD;
            break;
        case WUD_PAIR_SIMPLE_KNOWN:
            next = SYNC_COMPLETE;
            break;
        case WUD_PAIR_STANDARD_RENEWED:
            next = SYNC_STORE_LINK_KEY;
            break;
        case WUD_PAIR_STANDARD_KNOWN:
            next = SYNC_STORE_LINK_KEY;
            break;
        default:
            break;
    }

    return next;
}

static u8 SyncNewSimpleDevice(void) {
    WUDDevInfo* info;

    if (GetSimpleCount() == WUD_MAX_SIMPLE_DEVICES) {
        info = GetOldestSimpleDevice();
        WUDiRemoveDevice(info->address);
    }

    info = GetNewDevice();
    if (!info) {
        return SYNC_ERROR;
    }
    if (info->status != WUD_DEV_UNUSED) {
        return SYNC_ERROR;
    }

    memcpy(info, &_work, sizeof(WUDDevInfo));
    WUDiRegisterDevice(info->address);
    WUDiMoveTopSmpDevInfoPtr(info);
    WUDiSetDevAddrForHandle(info->handle, info->address);
    return SYNC_COMPLETE;
}

static u8 SyncNewStandardDevice(void) {
    WUDControlBlock* wcb = &_wcb;
    WUDDevInfo* info;

    // A remote must not push the balance board out of a full list
    if (WUDIsLinkedWBC() && IsRemoteName(_work.config.name)) {
        info = GetBoardDevice();
        if (info && GetStandardCount() == WUD_MAX_STANDARD_DEVICES) {
            info = wcb->standardTail->prev->info;
            WUDiMoveBottomStdDevInfoPtr(info);
            WUDiRemoveDevice(info->address);
        }
    }

    if (GetStandardCount() == WUD_MAX_STANDARD_DEVICES) {
        info = GetOldestStandardDevice();
        WUDiRemoveDevice(info->address);
    }

    info = GetNewDevice();
    if (!info) {
        return SYNC_ERROR;
    }
    if (info->status != WUD_DEV_UNUSED) {
        return SYNC_ERROR;
    }

    memcpy(info, &_work, sizeof(WUDDevInfo));
    WUDiRegisterDevice(info->address);
    WUDiMoveTopStdDevInfoPtr(info);

    if (WUDIsLinkedWBC() && IsBoardName(info->config.name)) {
        WUDiMoveTopOfUnusedStdDevice(info);

        memset(&_scArray.devices[BOARD_ENTRY], 0, sizeof(_scArray.devices[BOARD_ENTRY]));
        CopyAddress(&_scArray.devices[BOARD_ENTRY].address, info->address);
        memcpy(&_scArray.devices[BOARD_ENTRY].name, info, sizeof(_scArray.devices[BOARD_ENTRY].name));
        memcpy(&((WUDDevConfig*)_scArray.devices[BOARD_ENTRY].name)->linkKey, info->linkKey, LINK_KEY_LEN);
        SetBoardPairing(info->address, info->linkKey, info);
    }

    WUDiSetDevAddrForHandle(info->handle, info->address);
    return SYNC_STORE_LINK_KEY;
}

static u8 SyncSimpleToStandard(void) {
    WUDiMoveBottomSmpDevInfoPtr(&_work);
    WUDiRemoveDevice(_wcb.simpleTail->info->address);
    return SyncNewStandardDevice();
}

static u8 SyncStoreLinkKey(void) {
    WUDControlBlock* wcb = &_wcb;
    WUDDevInfo* info;

    if (IsLinkKeyBusy()) {
        return SYNC_STORE_LINK_KEY;
    }

    // The key of the balance board only goes to the settings
    if (WUDIsLinkedWBC() && IsBoardName(_work.config.name)) {
        return SYNC_STORE_DEVICE_INFO;
    }

    info = WUDiGetDevInfo(_work.address);
    WUD_DEBUGPrint("write stored link key\n");
    WUD_DEBUGPrint("addr : " ADDRESS_FORMAT "\n", ADDRESS_ARGS(info->address));
    WUD_DEBUGPrint("key  : " KEY_FORMAT "\n", KEY_ARGS(info->linkKey));

    wcb->linkKeyState = LINK_KEY_WRITING;
    BTM_WriteStoredLinkKey(1, &info->address, &info->linkKey, __wudLinkKeyEventStackCallback);
    return SYNC_WAIT_LINK_KEY_STORED;
}

static u8 SyncWaitLinkKeyStored(void) {
    return !IsLinkKeyBusy() ? SYNC_STORE_DEVICE_INFO : SYNC_WAIT_LINK_KEY_STORED;
}

static u8 SyncStoreDeviceInfo(void) {
    int next = SYNC_COMPLETE;
    u8 i;
    WUDDevInfoList* entry;

    if (IsSettingsBusy()) {
        return SYNC_STORE_DEVICE_INFO;
    }

    memset(&_scArray.devices, 0, sizeof(_scArray.devices[0]) * WUD_MAX_STANDARD_DEVICES);
    _scArray.count = GetStandardCount();

    for (entry = _wcb.standardHead, i = 0; entry; i++, entry = entry->next) {
        CopyAddress(_scArray.devices[i].address, entry->info->address);
        memcpy(&_scArray.devices[i].name, &entry->info->config, sizeof(WUDDevConfig));
    }

    WUD_DEBUGPrint("%d devices is stored into SC.\n", i);

    if (!SCSetBtDeviceInfoArray(&_scArray)) {
        return SYNC_STORE_DEVICE_INFO;
    }

    next = SYNC_FLUSH_SETTINGS;
    if (WUDIsLinkedWBC() && IsBoardName(_work.config.name) && SCGetProductGameRegion() == BOARD_GAME_REGION) {
        next = BOARD_SAVE_OPEN;
    }

    return next;
}

static void BoardSaveOpenCallback(s32 result, NANDCommandBlock* block) {
    if (_wcb.syncState != SYNC_IDLE) {
        _wcb.syncState = result == NAND_RESULT_OK ? BOARD_SAVE_SEEK : SYNC_FLUSH_SETTINGS;
    }
    if (_wcb.deleteState != DELETE_IDLE) {
        _wcb.deleteState = result == NAND_RESULT_OK ? BOARD_SAVE_SEEK : DELETE_SETTINGS;
    }

    sNandBusy = FALSE;
    WUD_DEBUGPrint("NANDOpen. [%d]\n", result);
}

static void BoardSaveOpen(void) {
    const char* path = BOARD_SAVE_PATH;

    if (sNandBusy) {
        return;
    }

    WUD_DEBUGPrint("WbcSaveData: %s\n", path);
    sNandBusy = TRUE;
    NANDOpenAsync(path, &sBoardSaveFile, NAND_ACCESS_WRITE, BoardSaveOpenCallback, &sBoardSaveCommand);
}

static void BoardSaveSeekCallback(s32 result, NANDCommandBlock* block) {
    if (_wcb.syncState != SYNC_IDLE) {
        _wcb.syncState = result == BOARD_PAIRING_OFFSET ? BOARD_SAVE_WRITE : SYNC_FLUSH_SETTINGS;
    }
    if (_wcb.deleteState != DELETE_IDLE) {
        _wcb.deleteState = result == BOARD_PAIRING_OFFSET ? BOARD_SAVE_WRITE : DELETE_SETTINGS;
    }

    sNandBusy = FALSE;
    WUD_DEBUGPrint("NANDSeek. [%d]\n", result);
}

static void BoardSaveSeek(void) {
    if (sNandBusy) {
        return;
    }

    sNandBusy = TRUE;
    NANDSeekAsync(&sBoardSaveFile, BOARD_PAIRING_OFFSET, NAND_SEEK_SET, BoardSaveSeekCallback, &sBoardSaveCommand);
}

static void BoardSaveWriteCallback(s32 result, NANDCommandBlock* block) {
    if (_wcb.syncState != SYNC_IDLE) {
        _wcb.syncState = result == BOARD_WRITE_SIZE ? BOARD_SAVE_CLOSE : SYNC_FLUSH_SETTINGS;
    }
    if (_wcb.deleteState != DELETE_IDLE) {
        _wcb.deleteState = result == BOARD_WRITE_SIZE ? BOARD_SAVE_CLOSE : DELETE_SETTINGS;
    }

    sNandBusy = FALSE;
    WUD_DEBUGPrint("NANDWrite. [%d]\n", result);
}

static void BoardSaveWrite(void) {
    if (sNandBusy) {
        return;
    }

    WUD_DEBUGPrint("WBC to WiiFit\n");
    WUD_DEBUGPrint(" %02x %02x %02x %02x %02x %02x\n", ADDRESS_ARGS(sBoardPairing.address));
    WUD_DEBUGPrint(" %02x %02x %02x %02x %02x %02x %02x %02x\n", HALF_KEY_ARGS(&sBoardPairing.linkKey[0]));
    WUD_DEBUGPrint(" %02x %02x %02x %02x %02x %02x %02x %02x\n", HALF_KEY_ARGS(&sBoardPairing.linkKey[8]));
    WUD_DEBUGPrint(" %s\n", sBoardPairing.config.name);
    WUD_DEBUGPrint(" %02x%02x%02x%02x\n", ((u8*)&sBoardPairing.checksum)[0], ((u8*)&sBoardPairing.checksum)[1],
                   ((u8*)&sBoardPairing.checksum)[2], ((u8*)&sBoardPairing.checksum)[3]);

    sNandBusy = TRUE;
    NANDWriteAsync(&sBoardSaveFile, &sBoardPairing, BOARD_WRITE_SIZE, BoardSaveWriteCallback, &sBoardSaveCommand);
}

static void BoardSaveCloseCallback(s32 result, NANDCommandBlock* block) {
    if (_wcb.syncState != SYNC_IDLE) {
        _wcb.syncState = SYNC_FLUSH_SETTINGS;
    }
    if (_wcb.deleteState != DELETE_IDLE) {
        _wcb.deleteState = DELETE_SETTINGS;
    }

    sNandBusy = FALSE;
    WUD_DEBUGPrint("NANDClose. [%d]\n", result);
}

static void BoardSaveClose(void) {
    if (sNandBusy) {
        return;
    }

    sNandBusy = TRUE;
    NANDCloseAsync(&sBoardSaveFile, BoardSaveCloseCallback, &sBoardSaveCommand);
}

static void SyncFlushSettings(void) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    wcb->syncState = SYNC_FLUSHING_SETTINGS;
    OSRestoreInterrupts(enabled);

    SCFlushAsync(SyncFlushCallback);
}

static u8 SyncWaitLinkKeyRead(void) {
    int next = SYNC_WAIT_LINK_KEY_READ;

    if (!IsLinkKeyBusy()) {
        next = SYNC_NEW_STANDARD_DEVICE;
        WUDiRemoveDevice(_wcb.lastKeyAddress);
    }

    return next;
}

static u8 SyncComplete(void) {
    _wcb.syncedCount++;
    memset(&_work, 0, sizeof(WUDDevInfo));
    return _wcb.syncType == WUD_SYNC_STANDARD ? SYNC_DONE : SYNC_PREPARE_SEARCH;
}

static u8 SyncError(void) {
    memset(&_work, 0, sizeof(WUDDevInfo));
    return _wcb.syncType == WUD_SYNC_STANDARD ? SYNC_DONE : SYNC_PREPARE_SEARCH;
}

static u8 SyncDone(void) {
    WUDControlBlock* wcb = &_wcb;
    WUDDevInfo* info;
    int i;
    WUDSyncDeviceCallback callback;

    // Put the remotes that a fast sync woke up back to sniff mode, one per call
    if (wcb->fastSync) {
        for (i = 0; i < WUD_MAX_DEVICES; i++) {
            info = GetDeviceByIndex(i);
            if (info->status == WUD_DEV_ACTIVE) {
                WUDSetSniffMode(info->address, SNIFF_INTERVAL);
                return SYNC_DONE;
            }
        }
    }

    OSCancelAlarm(&wcb->alarm);

    if (!sSyncCanceled) {
        WUDSetVisibility(FALSE, TRUE);
    }

    callback = wcb->syncType == WUD_SYNC_STANDARD ? wcb->syncStandardCallback : wcb->syncSimpleCallback;
    if (callback) {
        callback(WUD_SYNC_DONE, wcb->syncedCount);
    }

    WUD_DEBUGPrint("Pairing Done\n");
    return SYNC_IDLE;
}

static void SyncHandler(void) {
    WUDControlBlock* wcb = &_wcb;

    switch (wcb->syncState) {
        case SYNC_PREPARE_SEARCH:
            wcb->syncState = SyncPrepareSearch();
            break;
        case SYNC_WAIT_START_SEARCH:
            wcb->syncState = SyncWaitStartSearch();
            break;
        case SYNC_START_SEARCH:
            wcb->syncState = SyncStartSearch();
            break;
        case SYNC_CHECK_SEARCH_RESULT:
            wcb->syncState = SyncCheckSearchResult();
            break;
        case SYNC_FIND_DEVICE:
            wcb->syncState = SyncFindDevice();
            break;
        case SYNC_PREPARE_KNOWN_DEVICE:
            wcb->syncState = SyncPrepareKnownDevice();
            break;
        case SYNC_PREPARE_UNKNOWN_DEVICE:
            wcb->syncState = SyncPrepareUnknownDevice();
            break;
        case SYNC_CONNECT:
            wcb->syncState = SyncConnect();
            break;
        case SYNC_REGISTER_DEVICE:
            wcb->syncState = SyncRegisterDevice();
            break;
        case SYNC_NEW_SIMPLE_DEVICE:
            wcb->syncState = SyncNewSimpleDevice();
            break;
        case SYNC_NEW_STANDARD_DEVICE:
            wcb->syncState = SyncNewStandardDevice();
            break;
        case SYNC_SIMPLE_TO_STANDARD:
            wcb->syncState = SyncSimpleToStandard();
            break;
        case SYNC_STORE_LINK_KEY:
            wcb->syncState = SyncStoreLinkKey();
            break;
        case SYNC_WAIT_LINK_KEY_STORED:
            wcb->syncState = SyncWaitLinkKeyStored();
            break;
        case SYNC_STORE_DEVICE_INFO:
            wcb->syncState = SyncStoreDeviceInfo();
            break;
        case SYNC_FLUSH_SETTINGS:
            SyncFlushSettings();
            break;
        case SYNC_WAIT_LINK_KEY_READ:
            wcb->syncState = SyncWaitLinkKeyRead();
            break;
        case SYNC_COMPLETE:
            wcb->syncState = SyncComplete();
            break;
        case SYNC_ERROR:
            wcb->syncState = SyncError();
            break;
        case SYNC_DONE:
            wcb->syncState = SyncDone();
            break;
        case SYNC_WAIT_SEARCH_RESULT:
            wcb->syncState = SyncWaitSearchResult();
            break;
        case SYNC_WAIT_INCOMING:
            wcb->syncState = SyncWaitIncoming();
            break;
        case BOARD_SAVE_OPEN:
            BoardSaveOpen();
            break;
        case BOARD_SAVE_SEEK:
            BoardSaveSeek();
            break;
        case BOARD_SAVE_WRITE:
            BoardSaveWrite();
            break;
        case BOARD_SAVE_CLOSE:
            BoardSaveClose();
            break;
        case SYNC_CONNECTING:
        case SYNC_FLUSHING_SETTINGS:
        case SYNC_CANCEL_SEARCH:
            break;
        default:
            WUD_DEBUGPrint("WARNING: Illigal status\n");
            break;
    }
}

void __wudSyncHandler0(OSAlarm* alarm, OSContext* context) {
    RunOnAlarmStack(alarm, context, SyncHandler);
}

static void DeleteFlushCallback(u32 result) {
    WUDControlBlock* wcb = &_wcb;

    WUD_DEBUGPrint("__wudDeleteFlushCallback() : %d, Delete: %d\n", result, _wcb.deleteState);

    if (wcb->deleteState == DELETE_IDLE) {
        return;
    }

    if (result == SC_STATUS_OK) {
        wcb->deleteState = DELETE_DONE;
    } else {
        wcb->deleteState = DELETE_DONE;
    }
}

static int DeleteRefuseConnections(void) {
    BTA_DmSetVisibility(FALSE, FALSE);
    return DELETE_DISCONNECT;
}

static int DeleteDisconnect(void) {
    int i;
    WUDControlBlock* wcb = &_wcb;
    WUDDevInfo* info;

    for (i = 0; i < WUD_MAX_STANDARD_DEVICES; i++) {
        info = &wcb->standardDevices[i];
        if (info->status > WUD_DEV_REGISTERED) {
            btm_remove_acl(info->address);
        }
    }

    for (i = 0; i < WUD_MAX_SIMPLE_DEVICES; i++) {
        info = &wcb->simpleDevices[i];
        if (info->status > WUD_DEV_REGISTERED) {
            btm_remove_acl(info->address);
        }
    }

    return DELETE_DEVICES;
}

static u8 DeleteDevices(void) {
    int i;
    WUDControlBlock* wcb = &_wcb;
    WUDDevInfo* info;

    if (_WUDGetLinkNumber() != 0) {
        return DELETE_DEVICES;
    }

    for (i = 0; i < WUD_MAX_STANDARD_DEVICES; i++) {
        info = &wcb->standardDevices[i];
        if (info->status == WUD_DEV_REGISTERED) {
            WUDiRemoveDevice(info->address);
        }
    }

    for (i = 0; i < WUD_MAX_SIMPLE_DEVICES; i++) {
        info = &wcb->simpleDevices[i];
        if (info->status == WUD_DEV_REGISTERED) {
            WUDiRemoveDevice(info->address);
        }
    }

    if (WUDIsLinkedWBC()) {
        if (SCGetProductGameRegion() == BOARD_GAME_REGION) {
            LINK_KEY emptyKey = {0};

            SetBoardPairing(NULL, emptyKey, NULL);
            return BOARD_SAVE_OPEN;
        } else {
            return DELETE_SETTINGS;
        }
    } else {
        return DELETE_SETTINGS;
    }
}

static void DeleteSettings(void) {
    WUDControlBlock* wcb = &_wcb;
    BOOL changed = FALSE;

    if (SCCheckStatus() == SC_STATUS_BUSY) {
        return;
    }

    memset(&_scArray, 0, sizeof(_scArray));
    memset(&sSimpleSettings, 0, sizeof(sSimpleSettings));
    changed |= SCSetBtDeviceInfoArray(&_scArray);
    changed |= SCSetBtCmpDevInfoArray(&sSimpleSettings);

    if (changed) {
        wcb->deleteState = DELETE_FLUSHING_SETTINGS;
        SCFlushAsync(DeleteFlushCallback);
    } else {
        wcb->deleteState = DELETE_DONE;
    }
}

static int DeleteDone(void) {
    WUDControlBlock* wcb = &_wcb;

    WUDSetVisibility(FALSE, GetConnectable());
    OSCancelAlarm(&wcb->alarm);
    wcb->deleteState = DELETE_IDLE;

    if (wcb->clearCallback) {
        wcb->clearCallback(WUD_CLEAR_DONE);
    }

    return DELETE_IDLE;
}

static void DeleteHandler(void) {
    WUDControlBlock* wcb = &_wcb;

    wcb->syncState = SYNC_IDLE;

    switch (wcb->deleteState) {
        case DELETE_REFUSE_CONNECTIONS:
            wcb->deleteState = DeleteRefuseConnections();
            break;
        case DELETE_DISCONNECT:
            wcb->deleteState = DeleteDisconnect();
            break;
        case DELETE_DEVICES:
            wcb->deleteState = DeleteDevices();
            break;
        case DELETE_SETTINGS:
            DeleteSettings();
            break;
        case DELETE_DONE:
            wcb->deleteState = DeleteDone();
            break;
        case BOARD_SAVE_OPEN:
            BoardSaveOpen();
            break;
        case BOARD_SAVE_SEEK:
            BoardSaveSeek();
            break;
        case BOARD_SAVE_WRITE:
            BoardSaveWrite();
            break;
        case BOARD_SAVE_CLOSE:
            BoardSaveClose();
            break;
        case DELETE_WAITING:
            break;
    }
}

static void DeleteAlarmHandler(OSAlarm* alarm, OSContext* context) {
    RunOnAlarmStack(alarm, context, DeleteHandler);
}

static int StackReadLinkKeys(void) {
    WUDControlBlock* wcb = &_wcb;

    if (wcb->hidFlags == 1) {
        wcb->linkKeyState = LINK_KEY_READING;
        BTM_ReadStoredLinkKey(NULL, __wudLinkKeyEventStackCallback);
    }

    return STACK_CHECK_DEVICES;
}

// Drops the devices that are not both in the settings and in the module
static int StackCheckDevices(void) {
    WUDControlBlock* wcb = &_wcb;
    WUDDevInfo* info;
    int i;

    if (wcb->linkKeyState == LINK_KEY_IDLE) {
        for (i = 0; i < WUD_MAX_DEVICES; i++) {
            info = GetDeviceByIndex(i);
            if (info->status == WUD_DEV_UNUSED) {
                continue;
            }

            if (info->linkKeyStorage == WUD_KEY_IN_MODULE) {
                wcb->linkKeyState = LINK_KEY_DELETING;
                BTM_DeleteStoredLinkKey(info->address, __wudLinkKeyEventStackCallback);
                info->linkKeyStorage = WUD_KEY_NOT_STORED;
                return STACK_CHECK_DEVICES;
            }

            if (info->linkKeyStorage != WUD_KEY_IN_BOTH) {
                ForgetDevice(info->address);
            }
        }

        return STACK_DONE;
    }

    return STACK_CHECK_DEVICES;
}

static int StackDone(void) {
    WUDControlBlock* wcb = &_wcb;

    if (wcb->linkKeyState == LINK_KEY_IDLE) {
        OSCancelAlarm(&wcb->alarm);
        CheckFirmwareVersion();
        return STACK_READY;
    }

    return STACK_CHECK_DEVICES;
}

static void StackHandler(void) {
    WUDControlBlock* wcb = &_wcb;

    switch (wcb->stackState) {
        case STACK_READ_LINK_KEYS:
            wcb->stackState = StackReadLinkKeys();
            break;
        case STACK_CHECK_DEVICES:
            wcb->stackState = StackCheckDevices();
            break;
        case STACK_DONE:
            wcb->stackState = StackDone();
            break;
    }
}

void __wudEnableStackHandler0(OSAlarm* alarm, OSContext* context) {
    RunOnAlarmStack(alarm, context, StackHandler);
}

static void InitFlushCallback(u32 result) {
    WUDControlBlock* wcb = &_wcb;

    WUD_DEBUGPrint("__wudInitFlushCallback() : %d, Init: %d\n", result, wcb->initState);
    wcb->initState = INIT_ENABLE_BLUETOOTH;
}

// The module needs some time after power on
static int InitWait(void) {
    s32 remaining = 0;
    int next = INIT_WAIT;
    OSTime now = __OSGetSystemTime();

    remaining = BOOT_DELAY - OSTicksToMilliseconds((u32)now - (u32)__OSStartTime);

    if (remaining < 0 && SCCheckStatus() != SC_STATUS_BUSY) {
        ClearControlBlock();
        next = INIT_LOAD_DEVICES;

        if (WUDIsLinkedWBC() && SCGetProductGameRegion() == BOARD_GAME_REGION) {
            next = INIT_LOAD_BOARD_SAVE;
            sNandBusy = FALSE;
            sNandPhase = NAND_PHASE_START;
        }
    }

    return next;
}

static BOOL IsStandardDevice(BD_ADDR address) {
    int i;

    for (i = 0; i < _scArray.count; i++) {
        if (CompareAddress(_scArray.devices[i].address, address) == 0) {
            return TRUE;
        }
    }

    return FALSE;
}

u8 __wudInitDevInfo(void) {
    int i;
    int j;
    int remaining;
    u8 count;
    WUDDevInfo* info;
    BD_ADDR empty;

    memset(&_scArray, 0, sizeof(_scArray));
    memset(&sSimpleSettings, 0, sizeof(sSimpleSettings));
    memset(empty, 0, sizeof(empty));

    SCGetBtDeviceInfoArray(&_scArray);
    SCGetBtCmpDevInfoArray(&sSimpleSettings);

    _wcb.syncType = WUD_SYNC_STANDARD;

    for (i = 0, remaining = _scArray.count, count = 0; i < WUD_MAX_STANDARD_DEVICES; i++) {
        if (remaining == 0) {
            break;
        }

        if (memcmp(_scArray.devices[i].name, "Nintendo RVL-CNT", 16)) {
            memset(&_scArray.devices[i], 0, sizeof(_scArray.devices[i]));
        }

        // Fill an empty entry with the next remote of the list
        if (!CompareAddress(_scArray.devices[i].address, empty)) {
            if (i < WUD_MAX_STANDARD_DEVICES - 1) {
                for (j = i + 1; j < WUD_MAX_STANDARD_DEVICES; j++) {
                    if (IsRemoteName(_scArray.devices[j].name)) {
                        memcpy(&_scArray.devices[i], &_scArray.devices[j], sizeof(_scArray.devices[i]));
                        memset(&_scArray.devices[j], 0, sizeof(_scArray.devices[j]));
                        goto add;
                    }
                }
            }
            continue;
        }

    add:
        info = GetNewDevice();
        if (!info) {
            continue;
        }

        CopyAddress(info->address, _scArray.devices[i].address);
        memcpy(&info->config, _scArray.devices[i].name, sizeof(info->config));
        info->status = WUD_DEV_REGISTERED;
        info->pairing = WUD_PAIR_STANDARD;
        info->linkKeyStorage = WUD_KEY_IN_SETTINGS;
        info->subclass = REMOTE_SUBCLASS;
        info->attributes = REMOTE_ATTRIBUTES;
        info->appId = REMOTE_APP_ID;
        WUD_DEBUGPrint("addr : " ADDRESS_FORMAT "\n", ADDRESS_ARGS(info->address));
        WUD_DEBUGPrint("name : %s\n", info->config.name);

        count++;
        remaining--;
    }

    if (WUDIsLinkedWBC() && IsBoardName(_scArray.devices[BOARD_ENTRY].name)) {
        info = GetNewDevice();
        if (!info) {
            info = GetDeviceByIndex(WUD_MAX_STANDARD_DEVICES - 1);
            count--;
        }

        CopyAddress(info->address, _scArray.devices[BOARD_ENTRY].address);
        memcpy(info->config.name, _scArray.devices[BOARD_ENTRY].name, CONFIG_NAME_LENGTH);
        memcpy(info->linkKey, ((WUDDevConfig*)_scArray.devices[BOARD_ENTRY].name)->linkKey, LINK_KEY_LEN);
        info->status = WUD_DEV_REGISTERED;
        info->pairing = WUD_PAIR_STANDARD;
        info->subclass = REMOTE_SUBCLASS;
        info->attributes = REMOTE_ATTRIBUTES;
        info->appId = REMOTE_APP_ID;
        info->linkKeyStorage = WUD_KEY_IN_BOTH;
        WUD_DEBUGPrint("addr : " ADDRESS_FORMAT "\n", ADDRESS_ARGS(info->address));
        WUD_DEBUGPrint("name : %s\n", info->config.name);

        memset(&_scArray.devices[count], 0, sizeof(_scArray.devices[count]));
        CopyAddress(_scArray.devices[count].address, _scArray.devices[BOARD_ENTRY].address);
        memcpy(_scArray.devices[count].name, _scArray.devices[BOARD_ENTRY].name, CONFIG_NAME_LENGTH);
        count++;
    }

    _scArray.count = count;
    _wcb.syncType = WUD_SYNC_SIMPLE;

    for (i = WUD_MAX_SIMPLE_DEVICES - 1, remaining = sSimpleSettings.count; i >= 0; i--) {
        if (remaining == 0) {
            break;
        }

        if (!CompareAddress(sSimpleSettings.devices[i].address, empty)) {
            continue;
        }

        if (!IsStandardDevice(sSimpleSettings.devices[i].address)) {
            info = GetNewDevice();
            if (!info) {
                continue;
            }

            CopyAddress(info->address, sSimpleSettings.devices[i].address);
            memcpy(&info->config, sSimpleSettings.devices[i].name, sizeof(info->config));
            memcpy(info->linkKey, sSimpleSettings.devices[i].linkKey, LINK_KEY_LEN);
            info->status = WUD_DEV_REGISTERED;
            info->pairing = WUD_PAIR_SIMPLE;
            info->linkKeyStorage = WUD_KEY_IN_BOTH;

            if (!memcmp(info->config.name, "Nintendo RVL-CNT-01", 19)) {
                info->subclass = REMOTE_SUBCLASS;
                info->attributes = REMOTE_ATTRIBUTES;
                info->appId = REMOTE_APP_ID;
            }

            WUD_DEBUGPrint("addr : " ADDRESS_FORMAT "\n", ADDRESS_ARGS(info->address));
            WUD_DEBUGPrint("name : %s\n", info->config.name);
            WUDiMoveTopSmpDevInfoPtr(info);
            remaining--;
        }
    }

    _wcb.syncType = WUD_SYNC_STANDARD;
    _wcb.initState = INIT_FLUSHING_SETTINGS;

    // The remotes paired with 1 and 2 are only kept over one restart
    memset(&sSimpleSettings, 0, sizeof(sSimpleSettings));
    SCSetBtDeviceInfoArray(&_scArray);
    SCSetBtCmpDevInfoArray(&sSimpleSettings);
    SCFlushAsync(InitFlushCallback);
    return INIT_ENABLE_BLUETOOTH;
}

static u8 InitDone(void) {
    WUDControlBlock* wcb = &_wcb;

    OSCancelAlarm(&wcb->alarm);
    wcb->libStatus = WUD_LIB_ENABLING;
    BTA_EnableBluetooth(__wudSecurityEventStackCallback);
    return INIT_READY;
}

void __wudNandResultCallback(s32 result, NANDCommandBlock* block) {
    sNandBusy = FALSE;

    switch (sNandPhase) {
        case NAND_PHASE_OPEN:
            sNandPhase = result == NAND_RESULT_OK ? sNandPhase + 1 : NAND_PHASE_ERROR;
            break;
        case NAND_PHASE_SEEK:
            sNandPhase = result == 0 ? sNandPhase + 1 : NAND_PHASE_CLOSE;
            break;
        case NAND_PHASE_READ:
            sNandPhase = result == BOARD_SAVE_SIZE ? sNandPhase + 1 : NAND_PHASE_CLOSE;
            break;
        default:
            sNandPhase = NAND_PHASE_DONE;
            break;
    }
}

void __wudNandFlushCallback(u32 result) {
    sNandBusy = FALSE;
    sNandPhase++;
}

// The high half is the sum of the halfwords and the low half the sum of their complements
static u32 GetBoardChecksum(void* data, u32 length) {
    u16* p = data;
    u32 sum = 0;
    u16 inverse = 0;
    u32 i;
    u32 count = length / sizeof(*p);

    for (i = 0; i < count; ++i, ++p) {
        sum += *p;
        inverse += ~*p;
    }

    return (u16)sum << 16 | inverse;
}

static u32 UpdateBoardChecksum(void* data, u32 length, u32 checksum) {
    u16* p = data;
    u32 sum = (u16)(checksum >> 16);
    u16 inverse = (u16)checksum;
    u32 i;
    u32 count = length / sizeof(*p);

    for (i = 0; i < count; ++i, ++p) {
        sum += *p;
        inverse += ~*p;
    }

    return (u16)sum << 16 | inverse;
}

static u8 LoadBoardSave(void) {
    const char* path = BOARD_SAVE_PATH;
    const char* gameCode = BOARD_GAME_CODE;
    u8 empty[16] = {0};
    u8 next = INIT_LOAD_BOARD_SAVE;
    s32 result;
    u32 stored;
    u32 checksum;

    if (sNandBusy) {
        return next;
    }

    if (!sBoardSaveBuffer || ((u32)sBoardSaveBuffer & 31) != 0) {
        OSPanic("WUD.c", 2704, "Error: the workarea for synchronizing WBC pairing information is not allocated.\n");
    }

    switch (sNandPhase) {
        case NAND_PHASE_START:
            result = NANDInit();
            sNandPhase = result == NAND_RESULT_OK ? NAND_PHASE_OPEN : NAND_PHASE_ERROR;
            WUD_DEBUGPrint("NANDInit. [%d]\n", result);
            break;
        case NAND_PHASE_OPEN:
            if (SCGetProductGameRegion() == BOARD_GAME_REGION) {
                WUD_DEBUGPrint("WbcSaveData: %s\n", path);
                sNandBusy = TRUE;
                sBoardSaveChecksum = 0;
                result = NANDOpenAsync(path, &sBoardSaveFile, NAND_ACCESS_READ, __wudNandResultCallback,
                                       &sBoardSaveCommand);
            } else {
                sNandPhase = NAND_PHASE_DONE;
            }
            break;
        case NAND_PHASE_SEEK:
            sNandBusy = TRUE;
            result = NANDSeekAsync(&sBoardSaveFile, 0, NAND_SEEK_SET, __wudNandResultCallback, &sBoardSaveCommand);
            break;
        case NAND_PHASE_READ:
            sNandBusy = TRUE;
            result = NANDReadAsync(&sBoardSaveFile, sBoardSaveBuffer, BOARD_SAVE_SIZE, __wudNandResultCallback,
                                   &sBoardSaveCommand);
            break;
        case NAND_PHASE_PARSE:
            memcpy(&sBoardPairing, sBoardSaveBuffer + BOARD_PAIRING_OFFSET, BOARD_PAIRING_SIZE);
            memcpy(&stored, sBoardSaveBuffer + BOARD_PAIRING_OFFSET + BOARD_PAIRING_SIZE, sizeof(stored));
            WUD_DEBUGPrint("CRC  = %d:%08x\n", stored, stored);

            sBoardSaveChecksum = GetBoardChecksum(sBoardSaveBuffer, BOARD_PAIRING_OFFSET);
            checksum = UpdateBoardChecksum(sBoardSaveBuffer + BOARD_PAIRING_OFFSET, BOARD_PAIRING_SIZE,
                                           sBoardSaveChecksum);
            WUD_DEBUGPrint("CRC' = %d:%08x\n", checksum, checksum);

            if (stored != checksum) {
                sNandPhase = NAND_PHASE_CLOSE;
                WUD_DEBUGPrint("CRC Error on WiiFit SaveData.\n");
                break;
            }

            if (CompareAddress(sBoardPairing.address, empty) == 0) {
                sNandPhase = NAND_PHASE_CLOSE;
                WUD_DEBUGPrint("WiiFit does not register WBC yet.\n");
                break;
            }

            if (memcmp(OSGetAppGamename(), gameCode, 4) != 0 && memcmp(sBoardPairing.linkKey, empty, 16) == 0) {
                sNandPhase = NAND_PHASE_CLOSE;
                WUD_DEBUGPrint("LinkKey saved in WiiFit SaveData is invalid.\n");
                break;
            }

            memset(sBoardSaveBuffer, 0, BOARD_SAVE_SIZE);
            memset(&_scArray, 0, sizeof(_scArray));
            SCGetBtDeviceInfoArray(&_scArray);
            CopyAddress(_scArray.devices[BOARD_ENTRY].address, sBoardPairing.address);
            memcpy(_scArray.devices[BOARD_ENTRY].name, &sBoardPairing.config,
                   sizeof(_scArray.devices[BOARD_ENTRY].name));
            memcpy(((WUDDevConfig*)_scArray.devices[BOARD_ENTRY].name)->linkKey, sBoardPairing.linkKey, LINK_KEY_LEN);

            WUD_DEBUGPrint("WBC from WiiFit\n");
            WUD_DEBUGPrint(" %02x %02x %02x %02x %02x %02x\n", ADDRESS_ARGS(sBoardPairing.address));
            WUD_DEBUGPrint(" %02x %02x %02x %02x %02x %02x %02x %02x\n", HALF_KEY_ARGS(&sBoardPairing.linkKey[0]));
            WUD_DEBUGPrint(" %02x %02x %02x %02x %02x %02x %02x %02x\n", HALF_KEY_ARGS(&sBoardPairing.linkKey[8]));
            WUD_DEBUGPrint(" %s\n", sBoardPairing.config.name);

            SCSetBtDeviceInfoArray(&_scArray);
            sNandBusy = TRUE;
            SCFlushAsync(__wudNandFlushCallback);
            break;
        case NAND_PHASE_CLOSE:
            sNandBusy = TRUE;
            result = NANDCloseAsync(&sBoardSaveFile, __wudNandResultCallback, &sBoardSaveCommand);
            break;
        default:
            next = INIT_LOAD_DEVICES;
            break;
    }

    return next;
}

void __wudInitHandler(void) {
    WUDControlBlock* wcb = &_wcb;

    switch (wcb->initState) {
        case INIT_WAIT:
            wcb->initState = InitWait();
            break;
        case INIT_LOAD_DEVICES:
            __wudInitDevInfo();
            break;
        case INIT_ENABLE_BLUETOOTH:
            wcb->initState = InitDone();
            break;
        case INIT_LOAD_BOARD_SAVE:
            wcb->initState = LoadBoardSave();
            break;
    }
}

void __wudInitHandler0(OSAlarm* alarm, OSContext* context) {
    RunOnAlarmStack(alarm, context, __wudInitHandler);
}

static void ShutdownFlushCallback(u32 result) {
    WUDControlBlock* wcb = &_wcb;

    WUD_DEBUGPrint("__wudShutdownFlushCallback() : %d, Shutdown: %d\n", result, wcb->shutdownState);
    wcb->shutdownState = SHUTDOWN_DONE;
}

static void ShutdownStoreSettings(void) {
    BOOL changed = sSettingsLoaded;

    if (SCCheckStatus() != SC_STATUS_BUSY) {
        changed &= SCSetBtDeviceInfoArray(&_scArray);
        changed &= SCSetBtCmpDevInfoArray(&sSimpleSettings);

        if (changed) {
            _wcb.shutdownState = SHUTDOWN_FLUSHING_SETTINGS;
            SCFlushAsync(ShutdownFlushCallback);
        } else {
            _wcb.shutdownState = SHUTDOWN_DONE;
        }
    }
}

static void ShutdownDone(void) {
    OSCancelAlarm(&_wcb.alarm);
    BTA_DisableBluetooth();
}

static void ShutdownHandler(void) {
    WUDControlBlock* wcb = &_wcb;

    switch (wcb->shutdownState) {
        case SHUTDOWN_STORE_SETTINGS:
            ShutdownStoreSettings();
            break;
        case SHUTDOWN_DONE:
            ShutdownDone();
            break;
        case SHUTDOWN_FLUSHING_SETTINGS:
            break;
    }
}

static void ShutdownAlarmHandler(OSAlarm* alarm, OSContext* context) {
    RunOnAlarmStack(alarm, context, ShutdownHandler);
}

static void ClearControlBlock(void) {
    WUDControlBlock* wcb = &_wcb;
    int i;

    WUD_DEBUGPrint("__wudClearControlBlock\n");

    for (i = 0; i < WUD_MAX_DEVICES; i++) {
        WUDiSetDevAddrForHandle(i, NULL);
        WUDiSetQueueSizeForHandle(i, 0);
        WUDiSetNotAckNumForHandle(i, 0);
    }

    wcb->simpleTail = &wcb->simpleList[WUD_MAX_SIMPLE_DEVICES - 1];
    wcb->simpleHead = &wcb->simpleList[0];
    for (i = 0; i < WUD_MAX_SIMPLE_DEVICES; i++) {
        wcb->simpleList[i].info = &wcb->simpleDevices[WUD_MAX_SIMPLE_DEVICES - 1 - i];
        wcb->simpleList[i].prev = i == 0 ? NULL : &wcb->simpleList[i - 1];
        wcb->simpleList[i].next = i == WUD_MAX_SIMPLE_DEVICES - 1 ? NULL : &wcb->simpleList[i + 1];
    }

    wcb->standardTail = &wcb->standardList[WUD_MAX_STANDARD_DEVICES - 1];
    wcb->standardHead = &wcb->standardList[0];
    for (i = 0; i < WUD_MAX_STANDARD_DEVICES; i++) {
        wcb->standardList[i].info = &wcb->standardDevices[i];
        wcb->standardList[i].prev = i == 0 ? NULL : &wcb->standardList[i - 1];
        wcb->standardList[i].next = i == WUD_MAX_STANDARD_DEVICES - 1 ? NULL : &wcb->standardList[i + 1];
    }

    wcb->syncState = SYNC_IDLE;
    wcb->linkKeyState = LINK_KEY_IDLE;
    wcb->deleteState = DELETE_IDLE;
    wcb->stackState = STACK_IDLE;
    wcb->initState = INIT_IDLE;
    wcb->shutdownState = SHUTDOWN_IDLE;
    wcb->fastSync = FALSE;
    wcb->syncType = WUD_SYNC_STANDARD;
    wcb->syncLoops = 1;
    wcb->connectable = FALSE;
    wcb->discoverable = FALSE;
    wcb->libStatus = WUD_LIB_OFF;
    wcb->powerId = 0;
    wcb->minRssi = MIN_RSSI;
    memset(wcb->hostAddress, 0, BD_ADDR_LEN);
    memset(wcb->lastKeyAddress, 0, BD_ADDR_LEN);
    wcb->availableBuffers = 0;
    wcb->totalBuffers = 10;
    ClearDevices();
}

BOOL WUDInit(void) {
    WUDControlBlock* wcb = &_wcb;

    if (sInitialized) {
        return FALSE;
    }

    WUD_DEBUGPrint("BTA_Init() is started\n");
    BTA_Init();
    bta_sys_set_trace_level(sTraceLevel);
    L2CA_SetTraceLevel(sTraceLevel);
    SDP_SetTraceLevel(sTraceLevel);
    WUD_DEBUGPrint("BTA_Init() is done\n");

    wcb->syncStandardCallback = NULL;
    wcb->syncSimpleCallback = NULL;
    wcb->clearCallback = NULL;
    wcb->connectCallback = NULL;
    wcb->receiveCallback = NULL;
    wcb->initState = INIT_WAIT;

    SCInit();

    if (_linkedWBC && _initWBC) {
        _initWBC();
    }

    OSCreateAlarm(&wcb->alarm);
    OSSetPeriodicAlarm(&wcb->alarm, OSGetTime(), OSMillisecondsToTicks(10), __wudInitHandler0);

    sInitialized = TRUE;
    sSettingsChanged = FALSE;
    return TRUE;
}

void WUDRegisterAllocator(WUDAllocFunc alloc, WUDFreeFunc free) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    wcb->alloc = alloc;
    wcb->free = free;
    OSRestoreInterrupts(enabled);
}

void WUDShutdown(BOOL saveSimpleDevices) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled;
    int i;
    WUDDevInfoList* entry;

    WUD_DEBUGPrint("WUDShutdown()\n");

    enabled = OSDisableInterrupts();

    if (WUDIsBusy()) {
        OSCancelAlarm(&wcb->alarm);
    }

    memset(_scArray.devices, 0, sizeof(_scArray.devices[0]) * WUD_MAX_STANDARD_DEVICES);
    i = 0;
    entry = _wcb.standardHead;
    while (entry) {
        CopyAddress(_scArray.devices[i].address, entry->info->address);
        memcpy(_scArray.devices[i].name, entry->info->config.name, sizeof(WUDDevConfig));
        entry = entry->next;
        i++;
    }
    _scArray.count = GetStandardCount();

    memset(sSimpleSettings.devices, 0, sizeof(sSimpleSettings.devices));
    if (saveSimpleDevices) {
        i = 0;
        entry = _wcb.simpleHead;
        while (entry) {
            CopyAddress(sSimpleSettings.devices[i].address, entry->info->address);
            memcpy(sSimpleSettings.devices[i].name, entry->info->config.name, sizeof(WUDDevConfig));
            memcpy(sSimpleSettings.devices[i].linkKey, entry->info->linkKey, LINK_KEY_LEN);
            entry = entry->next;
            i++;
        }
        sSimpleSettings.count = GetSimpleCount();
    } else {
        sSimpleSettings.count = 0;
    }

    wcb->shutdownState = SHUTDOWN_STORE_SETTINGS;
    OSCreateAlarm(&wcb->alarm);
    OSSetPeriodicAlarm(&wcb->alarm, OSGetTime(), OSMillisecondsToTicks(10), ShutdownAlarmHandler);
    wcb->libStatus = WUD_LIB_DISABLING;

    OSRestoreInterrupts(enabled);
}

int WUDGetStatus(void) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled = OSDisableInterrupts();
    s8 status = wcb->libStatus;

    OSRestoreInterrupts(enabled);
    return status;
}

u8 WUDGetBufferStatus(void) {
    WUDControlBlock* wcb = &_wcb;
    u8 used;
    BOOL enabled = OSDisableInterrupts();

    used = wcb->totalBuffers - wcb->availableBuffers;
    OSRestoreInterrupts(enabled);
    return used;
}

void WUDSetSniffMode(BD_ADDR address, s32 interval) {
    WUDControlBlock* wcb = &_wcb;
    tBTM_PM_PWR_MD mode;

    if (interval > 0) {
        mode.mode = BTM_PM_MD_SNIFF;
    } else {
        mode.mode = BTM_PM_MD_ACTIVE;
    }

    mode.max = interval;
    mode.min = interval;
    mode.attempt = 1;
    mode.timeout = 0;
    BTM_SetPowerMode(wcb->powerId, address, &mode);
}

WUDSyncDeviceCallback WUDSetSyncSimpleCallback(WUDSyncDeviceCallback callback) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled;
    WUDSyncDeviceCallback old;

    WUD_DEBUGPrint("WUDSetSyncDeviceCallback\n");
    enabled = OSDisableInterrupts();
    old = wcb->syncSimpleCallback;
    wcb->syncSimpleCallback = callback;
    OSRestoreInterrupts(enabled);
    return old;
}

WUDClearDeviceCallback WUDSetClearDeviceCallback(WUDClearDeviceCallback callback) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled;
    WUDClearDeviceCallback old;

    WUD_DEBUGPrint("WUDSetClearDeviceCallback\n");
    enabled = OSDisableInterrupts();
    old = wcb->clearCallback;
    wcb->clearCallback = callback;
    OSRestoreInterrupts(enabled);
    return old;
}

static BOOL StartSync(u8 type, s8 loops, u8 target, BOOL fast) {
    WUDControlBlock* wcb = &_wcb;
    BOOL started = FALSE;
    BOOL enabled;
    u32 status;

    enabled = OSDisableInterrupts();
    status = wcb->libStatus;
    OSRestoreInterrupts(enabled);

    if (status == WUD_LIB_READY && !WUDIsBusy()) {
        enabled = OSDisableInterrupts();
        sSyncTarget = target;
        wcb->syncState = SYNC_PREPARE_SEARCH;
        wcb->syncLoops = loops;
        wcb->syncType = type;
        wcb->fastSync = fast ? TRUE : FALSE;
        wcb->syncedCount = 0;
        wcb->searchDelay = 50;
        wcb->incomingDelay = 200;
        OSCreateAlarm(&wcb->alarm);
        OSSetPeriodicAlarm(&wcb->alarm, OSGetTime(), OSMillisecondsToTicks(20), __wudSyncHandler0);
        OSRestoreInterrupts(enabled);
        started = TRUE;
    }

    return started;
}

BOOL WUDStartSyncSpDevice(void) {
    WUD_DEBUGPrint("WUDStartSyncSpDevice()\n");
    return StartSync(WUD_SYNC_SIMPLE, -1, 0, FALSE);
}

BOOL WUDStartFastSyncSimple(void) {
    return StartSync(WUD_SYNC_SIMPLE, -1, 0, TRUE);
}

static BOOL StopSync(void) {
    WUDControlBlock* wcb = &_wcb;
    BOOL stopped = FALSE;
    BOOL enabled = OSDisableInterrupts();

    if (wcb->libStatus == WUD_LIB_READY) {
        if (wcb->syncLoops) {
            if (wcb->syncState == SYNC_WAIT_SEARCH_RESULT) {
                BTA_DmSearchCancel();
            }
            wcb->syncLoops = 0;
        }
        stopped = TRUE;
    }

    OSRestoreInterrupts(enabled);
    return stopped;
}

BOOL WUDCancelSyncDevice(void) {
    sSyncCanceled = TRUE;
    return StopSync();
}

BOOL WUDStopSyncSimple(void) {
    return StopSync();
}

BOOL WUDStartClearDevice(void) {
    WUDControlBlock* wcb = &_wcb;
    BOOL started;
    BOOL enabled;
    u32 status;

    started = FALSE;
    WUD_DEBUGPrint("WUDStartClearDevice()\n");

    enabled = OSDisableInterrupts();
    status = wcb->libStatus;
    OSRestoreInterrupts(enabled);

    if (status == WUD_LIB_READY && !WUDIsBusy()) {
        enabled = OSDisableInterrupts();
        wcb->deleteState = DELETE_REFUSE_CONNECTIONS;
        OSCreateAlarm(&wcb->alarm);
        OSSetPeriodicAlarm(&wcb->alarm, OSGetTime(), OSMillisecondsToTicks(20), DeleteAlarmHandler);
        OSRestoreInterrupts(enabled);
        started = TRUE;
    }

    return started;
}

// Keeps Bluetooth away from the frequencies of a wireless LAN channel, or from none when it is 0
BOOL WUDSetDisableChannel(s8 channel) {
    int first = 0;
    int last = 0;
    BOOL success = FALSE;
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled;
    u32 status;
    tBTM_STATUS result;

    WUD_DEBUGPrint("WUDSetDisableChannel()\n");

    if ((u8)channel > 13) {
        return FALSE;
    }

    enabled = OSDisableInterrupts();
    status = wcb->libStatus;
    OSRestoreInterrupts(enabled);

    if (status == WUD_LIB_READY) {
        if (!channel) {
            first = 0xFF;
            last = 0xFF;
        } else {
            first = (channel + 1) * 5 - 14;
            last = (channel + 1) * 5 + 14;
            if (first < 0) {
                first = 0;
            }
            if (last > 78) {
                last = 78;
            }
        }

        result = BTM_SetAfhChannels(first, last);
        WUD_DEBUGPrint("BTM_SetAfhChannels() : %d\n", result);
        success = TRUE;
    }

    return success;
}

WUDHidRecvCallback WUDSetHidRecvCallback(WUDHidRecvCallback callback) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled;
    WUDHidRecvCallback old;

    WUD_DEBUGPrint("WUDSetHidRecvCallback()\n");
    enabled = OSDisableInterrupts();
    old = wcb->receiveCallback;
    wcb->receiveCallback = callback;
    OSRestoreInterrupts(enabled);
    return old;
}

WUDHidConnCallback WUDSetHidConnCallback(WUDHidConnCallback callback) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled;
    WUDHidConnCallback old;

    WUD_DEBUGPrint("WUDSetHidConnCallback()\n");
    enabled = OSDisableInterrupts();
    old = wcb->connectCallback;
    wcb->connectCallback = callback;
    OSRestoreInterrupts(enabled);
    return old;
}

void WUDSetVisibility(u8 discoverable, u8 connectable) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled = OSDisableInterrupts();

    wcb->discoverable = discoverable;
    wcb->connectable = connectable;
    OSRestoreInterrupts(enabled);
    BTA_DmSetVisibility(discoverable, connectable);
}

static u8 GetConnectable(void) {
    WUDControlBlock* wcb = &_wcb;
    u8 connectable;
    BOOL enabled = OSDisableInterrupts();

    connectable = wcb->connectable;
    OSRestoreInterrupts(enabled);
    return connectable;
}

void __wudModuleRebootCallback(void* p1) {
    WUD_DEBUGPrint("Initialize the BCM2045 firmware complete.\n");
    __wudInitSub();
}

static void RebootModule(void) {
    WUD_DEBUGPrint("Reset again!\n");
    BTM_DeviceReset(__wudModuleRebootCallback);
}

void __wudInstallPatchCallback(tBTM_VSC_CMPL* p1) {
    if ((sPatchCount == sPatchesInstalled && p1) || !p1) {
        RebootModule();
    } else {
        InstallPatches();
    }
}

static void InstallPatches(void) {
    u8 count = sPatchCount - sPatchesInstalled < MAX_PATCHES ? sPatchCount - sPatchesInstalled : MAX_PATCHES;
    u8 buffer[VENDOR_MAX_LENGTH];

    buffer[offsetof(PatchCommandList, count)] = count;
    memcpy(&buffer[offsetof(PatchCommandList, commands)],
           &((PatchCommandList*)sPatchCommands)->commands[sPatchesInstalled], count * sizeof(PatchCommand));
    sPatchesInstalled += count;

    WUD_DEBUGPrint("Install the patches\n");
    BTM_VendorSpecificCommand(VENDOR_INSTALL_PATCHES, (u8)sizeof(count) + count * sizeof(PatchCommand), buffer,
                              __wudInstallPatchCallback);
}

void __wudWritePatchCallback(tBTM_VSC_CMPL* p1) {
    if (p1) {
        if (sPatchSize == (u32)sPatchOffset) {
            sPatchesInstalled = 0;
            sPatchCount = ((PatchCommandList*)sPatchCommands)->count;
            InstallPatches();
        } else {
            WritePatch();
        }
    } else {
        RebootModule();
    }
}

static void WritePatch(void) {
    u8 length = sPatchSize - sPatchOffset < VENDOR_MAX_LENGTH - sizeof(u32) ? sPatchSize - sPatchOffset
                                                                            : VENDOR_MAX_LENGTH - sizeof(u32);
    int i;
    u8 buffer[VENDOR_MAX_LENGTH];

    for (i = 0; i < (int)sizeof(u32); i++) {
        buffer[i] = (sPatchAddress + sPatchOffset) >> (i * 8);
    }
    for (i = 0; i < (s32)length; i++) {
        buffer[(int)sizeof(u32) + i] = sPatchData[sizeof(PatchHeader) + sPatchOffset + i];
    }

    sPatchOffset += length;
    WUD_DEBUGPrint("Download the patch codes [%d]\n", sPatchOffset);
    BTM_VendorSpecificCommand(VENDOR_WRITE_RAM, (int)sizeof(u32) + length, buffer, __wudWritePatchCallback);
}

void __wudRemovePatchCallback(tBTM_VSC_CMPL* p1) {
    WUD_DEBUGPrint("RemovePatch Callback\n");

    if (p1) {
        sPatchOffset = 0;
        WritePatch();
    } else {
        RebootModule();
    }
}

static void RemovePatch(void) {
    WUD_DEBUGPrint("RemovePatch\n");
    BTM_VendorSpecificCommand(VENDOR_INSTALL_PATCHES, sizeof(sRemovePatchCommand), &sRemovePatchCommand,
                              __wudRemovePatchCallback);
}

void __wudSuperPeekPokeCallback(tBTM_VSC_CMPL* p1) {
    WUD_DEBUGPrint("SuperPeekPoke Callback\n");
    RemovePatch();
}

static void SuperPeekPoke(void) {
    WUD_DEBUGPrint("SuperPeekPoke\n");
    BTM_VendorSpecificCommand(VENDOR_SUPER_PEEK_POKE, sizeof(sPeekPokeCommand), sPeekPokeCommand,
                              __wudSuperPeekPokeCallback);
}

void __wudAppendRuntimePatch(void) {
    int i;

    WUD_DEBUGPrint("__wudAppendRuntimePatch()\n");
    sPatchSize = 0;
    sPatchAddress = 0;

    for (i = 0; i < (int)sizeof(u32); i++) {
        sPatchAddress <<= 8;
        sPatchAddress += sPatchData[offsetof(PatchHeader, address) + 3 - i];
        sPatchSize <<= 8;
        sPatchSize += sPatchData[offsetof(PatchHeader, size) + 3 - i];
    }

    if (__OSInIPL) {
        SuperPeekPoke();
    } else {
        RemovePatch();
    }
}

static void CheckFirmwareVersion(void) {
    tBTM_VERSION_INFO version;

    BTM_ReadLocalVersion(&version);
    WUD_DEBUGPrint("hci_version   : %02x\n", version.hci_version);
    WUD_DEBUGPrint("hci_revision  : %04x\n", version.hci_revision);
    WUD_DEBUGPrint("lmp_version   : %02x\n", version.lmp_version);
    WUD_DEBUGPrint("lmp_subversion: %04x\n", version.lmp_subversion);
    WUD_DEBUGPrint("manufacturer  : %04x\n", version.manufacturer);
    WUD_DEBUGPrint(" ==> 2045 firmware ver.002.003.014.%d\n", version.hci_revision & 0xFFF);

    if ((version.hci_revision & 0xFFF) == PATCHED_FIRMWARE) {
        __wudAppendRuntimePatch();
    } else {
        __wudInitSub();
    }
}

void __wudInitSub(void) {
    WUDControlBlock* wcb = &_wcb;
    const char deviceName[] = "Wii";
    const DEV_CLASS deviceClass = {0x00, 0x04, 0x48};
    int i;
    BOOL enabled;

    WUD_DEBUGPrint("start __wudInitSub()\n");
    BTA_DmSetDeviceName((char*)deviceName);
    BTM_SetDeviceClass((u8*)deviceClass);
    BTM_RegisterForVSEvents(WUDVendorSpecificCallback);
    BTM_RegisterForDeviceStatusNotif(__wudDeviceStatusEventStackCallback);
    BTM_PmRegister(BTM_PM_REG_SET | BTM_PM_REG_NOTIF, &wcb->powerId, __wudPowerMangeEventStackCallback);
    BTM_WritePageTimeout(PAGE_TIMEOUT_DEFAULT);
    BTM_SetDefaultLinkPolicy(HCI_ENABLE_SNIFF_MODE | HCI_ENABLE_MASTER_SLAVE_SWITCH);
    BTM_SetDefaultLinkSuperTout(LINK_SUPERVISION_TIMEOUT);

    for (i = 0; i < WUD_MAX_STANDARD_DEVICES; i++) {
        if (wcb->standardDevices[i].status == WUD_DEV_REGISTERED) {
            WUDiRegisterDevice(wcb->standardDevices[i].address);
        }
    }
    for (i = 0; i < WUD_MAX_SIMPLE_DEVICES; i++) {
        if (wcb->simpleDevices[i].status == WUD_DEV_REGISTERED) {
            WUDiRegisterDevice(wcb->simpleDevices[i].address);
        }
    }

    enabled = OSDisableInterrupts();
    wcb->libStatus = WUD_LIB_READY;
    sSettingsLoaded = TRUE;
    OSRestoreInterrupts(enabled);

    WUDSetVisibility(FALSE, TRUE);
}

static void EnableStack(void) {
    WUDControlBlock* wcb = &_wcb;

    BTA_HhEnable(BTA_SEC_AUTHENTICATE, WUDHidHostCallback);
    wcb->stackState = STACK_READ_LINK_KEYS;
    OSCreateAlarm(&wcb->alarm);
    OSSetPeriodicAlarm(&wcb->alarm, OSGetTime(), OSMillisecondsToTicks(10), __wudEnableStackHandler0);
}

// The sync button of the console was pressed
static void HandleSyncButton(void) {
    WUDControlBlock* wcb = &_wcb;
    WUDSyncDeviceCallback callback;
    BOOL enabled;

    WUD_DEBUGPrint("__wudProcSyncEvent()\n");

    if (!WUDIsBusy()) {
        enabled = OSDisableInterrupts();
        callback = wcb->syncStandardCallback;
        OSRestoreInterrupts(enabled);

        if (callback) {
            callback(WUD_SYNC_WAITING, 0);
        } else {
            StartSync(WUD_SYNC_STANDARD, 3, 0, FALSE);
        }
    }
}

// The sync button of the console was held down
static void HandleSyncButtonHeld(void) {
    WUDControlBlock* wcb = &_wcb;
    WUDClearDeviceCallback callback;
    s32 result;
    BOOL enabled;

    WUD_DEBUGPrint("__wudProcDeleteEvent()\n");
    enabled = OSDisableInterrupts();
    callback = wcb->clearCallback;
    result = WUDIsBusy() ? WUD_CLEAR_BUSY : WUD_CLEAR_WAITING;
    OSRestoreInterrupts(enabled);

    if (callback) {
        callback(result);
    } else {
        WUDStartClearDevice();
    }
}

void WUDiRegisterDevice(BD_ADDR address) {
    WUDControlBlock* wcb = &_wcb;
    WUDDevInfo* info;
    tBTA_STATUS status;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    info = WUDiGetDevInfo(address);
    status = BTA_DmAddDevice(info->address, info->linkKey, 0, FALSE);
    WUD_DEBUGPrint("BTA_DmAddDevice(): %d\n", status);

    if (IsRemoteName(info->config.name) || (IsBoardName(info->config.name) && WUDIsLinkedWBC())) {
        tBTA_HH_DEV_DESCR descriptor;

        descriptor.dl_len = sizeof(sRemoteDescriptor);
        descriptor.dsc_list = sRemoteDescriptor;
        WUD_DEBUGPrint("BTA_HhAddDev()\n");
        BTA_HhAddDev(info->address, info->attributes, info->subclass, info->appId, descriptor);
    }

    if (info->pairing == WUD_PAIR_STANDARD || info->pairing == WUD_PAIR_STANDARD_RENEWED ||
        info->pairing == WUD_PAIR_STANDARD_KNOWN || info->pairing == WUD_PAIR_SIMPLE_TO_STANDARD) {
        wcb->standardCount++;
    } else {
        wcb->simpleCount++;
    }

    OSRestoreInterrupts(enabled);
}

void WUDiRemoveDevice(BD_ADDR address) {
    WUDControlBlock* wcb = &_wcb;
    WUDDevInfo* info;
    tBTM_STATUS status;
    BOOL enabled = OSDisableInterrupts();

    WUD_DEBUGPrint("WUDiRemoveDevice : \n");
    info = WUDiGetDevInfo(address);

    if (info != NULL) {
        WUD_DEBUGPrint(" handle : %d,  addr : " ADDRESS_FORMAT "\n", info->handle, ADDRESS_ARGS(info->address));
        WUD_DEBUGPrint("remove device info from database.\n");

        if (IsRemoteName(info->config.name) || (IsBoardName(info->config.name) && WUDIsLinkedWBC())) {
            WUD_DEBUGPrint("BTA_HhRemoveDev()\n");
            WUD_DEBUGPrint(" handle : %d\n", info->handle);
            BTA_HhRemoveDev(info->handle);
        }

        status = BTA_DmRemoveDevice(info->address);
        WUD_DEBUGPrint("BTA_DmRemoveDevice(): %d\n", status);

        if (info->pairing == WUD_PAIR_STANDARD || info->pairing == WUD_PAIR_STANDARD_KNOWN ||
            info->pairing == WUD_PAIR_STANDARD_RENEWED || info->pairing == WUD_PAIR_SIMPLE_TO_STANDARD) {
            wcb->standardCount--;
        } else {
            wcb->simpleCount--;
        }

        memset(info, 0, sizeof(*info));
    }

    OSRestoreInterrupts(enabled);
}

WUDDevInfo* WUDiGetDevInfo(BD_ADDR address) {
    WUDControlBlock* wcb = &_wcb;
    WUDDevInfo* info;
    BOOL enabled;
    int i;

    info = NULL;
    enabled = OSDisableInterrupts();

    for (i = 0; i < WUD_MAX_STANDARD_DEVICES; i++) {
        if (CompareAddress(wcb->standardDevices[i].address, address) == 0) {
            info = &wcb->standardDevices[i];
            break;
        }
    }

    if (info == NULL) {
        for (i = 0; i < WUD_MAX_SIMPLE_DEVICES; i++) {
            if (CompareAddress(wcb->simpleDevices[i].address, address) == 0) {
                info = &wcb->simpleDevices[i];
                break;
            }
        }
    }

    OSRestoreInterrupts(enabled);
    return info;
}

static WUDDevInfo* GetDeviceByIndex(int index) {
    WUDControlBlock* wcb = &_wcb;
    WUDDevInfo* info;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    if ((u32)index <= WUD_MAX_STANDARD_DEVICES - 1) {
        info = &wcb->standardDevices[index];
    } else {
        info = &wcb->simpleDevices[index - WUD_MAX_STANDARD_DEVICES];
    }
    OSRestoreInterrupts(enabled);
    return info;
}

static WUDDevInfo* GetUnusedStandardDevice(void) {
    WUDControlBlock* wcb = &_wcb;
    WUDDevInfo* info = NULL;
    int i;

    for (i = 0; i < WUD_MAX_STANDARD_DEVICES; i++) {
        if (wcb->standardDevices[i].status == WUD_DEV_UNUSED) {
            WUD_DEBUGPrint("new entry index is %d\n", i);
            info = &wcb->standardDevices[i];
            break;
        }
    }

    return info;
}

static WUDDevInfo* GetNewDevice(void) {
    WUDDevInfo* info;
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled = OSDisableInterrupts();

    if (wcb->syncType == WUD_SYNC_STANDARD) {
        info = GetUnusedStandardDevice();
    } else {
        info = _wcb.simpleTail->info;
    }

    OSRestoreInterrupts(enabled);
    return info;
}

static void ForgetDevice(BD_ADDR address) {
    WUDDevInfo* info;
    BOOL enabled;

    info = WUDiGetDevInfo(address);
    if (!info) {
        return;
    }

    enabled = OSDisableInterrupts();
    memset(info, 0, sizeof(WUDDevInfo));
    OSRestoreInterrupts(enabled);
}

static void ClearDevices(void) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    memset(wcb->standardDevices, 0, sizeof(wcb->standardDevices));
    memset(wcb->simpleDevices, 0, sizeof(wcb->simpleDevices));
    wcb->standardCount = 0;
    wcb->simpleCount = 0;
    wcb->connectedCount = 0;
    wcb->linkedCount = 0;
    wcb->syncedCount = 0;
    OSRestoreInterrupts(enabled);
}

static u8 GetStandardCount(void) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled = OSDisableInterrupts();
    u8 count = wcb->standardCount;

    OSRestoreInterrupts(enabled);
    return count;
}

static u8 GetSimpleCount(void) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled = OSDisableInterrupts();
    u8 count = wcb->simpleCount;

    OSRestoreInterrupts(enabled);
    return count;
}

static u8 GetConnectedCount(void) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled = OSDisableInterrupts();
    u8 count = wcb->connectedCount;

    OSRestoreInterrupts(enabled);
    return count;
}

// Both lists have the same operations. The entries are found by the address of their device
#define SameDevice(lhs, rhs) (CompareAddress((lhs)->info->address, (rhs)->info->address) == 0)

#define MOVE_TO_TOP(list, head, tail, count, device) \
    for (i = 0; i < (count); i++) { \
        if (CompareAddress((list)[i].info->address, (device)->address) != 0) { \
            continue; \
        } \
        if (SameDevice(head, &(list)[i])) { \
            break; \
        } \
        (list)[i].prev->next = (list)[i].next; \
        if (SameDevice(tail, &(list)[i])) { \
            (tail) = (list)[i].prev; \
        } else { \
            (list)[i].next->prev = (list)[i].prev; \
        } \
        (list)[i].next = (head); \
        (head)->prev = &(list)[i]; \
        (head) = &(list)[i]; \
        (list)[i].prev = NULL; \
        break; \
    }

#define MOVE_TO_BOTTOM(list, head, tail, count, device) \
    for (i = 0; i < (count); i++) { \
        if (CompareAddress((list)[i].info->address, (device)->address) != 0) { \
            continue; \
        } \
        if (SameDevice(tail, &(list)[i])) { \
            break; \
        } \
        (list)[i].next->prev = (list)[i].prev; \
        if (SameDevice(head, &(list)[i])) { \
            (head) = (list)[i].next; \
        } else { \
            (list)[i].prev->next = (list)[i].next; \
        } \
        (list)[i].prev = (tail); \
        (tail)->next = &(list)[i]; \
        (tail) = &(list)[i]; \
        (list)[i].next = NULL; \
        break; \
    }

void WUDiMoveTopSmpDevInfoPtr(WUDDevInfo* info) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled;
    int i;

    enabled = OSDisableInterrupts();
    MOVE_TO_TOP(wcb->simpleList, wcb->simpleHead, wcb->simpleTail, WUD_MAX_SIMPLE_DEVICES, info);
    OSRestoreInterrupts(enabled);
}

void WUDiMoveBottomSmpDevInfoPtr(WUDDevInfo* info) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled;
    int i;

    enabled = OSDisableInterrupts();
    MOVE_TO_BOTTOM(wcb->simpleList, wcb->simpleHead, wcb->simpleTail, WUD_MAX_SIMPLE_DEVICES, info);
    OSRestoreInterrupts(enabled);
}

// Moves a device to just after the ones that are still connected
void WUDiMoveTopOfDisconnectedSmpDevice(WUDDevInfo* info) {
    WUDControlBlock* wcb = &_wcb;
    int i;
    BOOL enabled = OSDisableInterrupts();
    WUDDevInfoList* other;

    for (i = 0; i < WUD_MAX_SIMPLE_DEVICES; i++) {
        if (CompareAddress(wcb->simpleList[i].info->address, info->address) != 0) {
            continue;
        }

        for (other = wcb->simpleHead; other; other = other->next) {
            if (CompareAddress(other->info->address, info->address) == 0) {
                continue;
            }
            if (other->info->status != WUD_DEV_REGISTERED && other->info->status != WUD_DEV_UNUSED) {
                continue;
            }

            if (SameDevice(wcb->simpleHead, &wcb->simpleList[i])) {
                if (other == wcb->simpleHead->next) {
                    break;
                }
                wcb->simpleHead = wcb->simpleList[i].next;
            } else {
                wcb->simpleList[i].prev->next = wcb->simpleList[i].next;
            }
            wcb->simpleList[i].next->prev = wcb->simpleList[i].prev;

            if (other != wcb->simpleHead) {
                wcb->simpleList[i].prev = other->prev;
                wcb->simpleList[i].next = other;
                other->prev->next = &wcb->simpleList[i];
                other->prev = &wcb->simpleList[i];
            } else {
                wcb->simpleList[i].prev = other;
                wcb->simpleList[i].next = other->next;
                other->next->prev = &wcb->simpleList[i];
                other->next = &wcb->simpleList[i];
            }
            break;
        }
    }

    OSRestoreInterrupts(enabled);
}

void WUDiMoveTopStdDevInfoPtr(WUDDevInfo* info) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled;
    int i;

    enabled = OSDisableInterrupts();
    MOVE_TO_TOP(wcb->standardList, wcb->standardHead, wcb->standardTail, WUD_MAX_STANDARD_DEVICES, info);
    OSRestoreInterrupts(enabled);
}

void WUDiMoveBottomStdDevInfoPtr(WUDDevInfo* info) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled;
    int i;

    enabled = OSDisableInterrupts();
    MOVE_TO_BOTTOM(wcb->standardList, wcb->standardHead, wcb->standardTail, WUD_MAX_STANDARD_DEVICES, info);
    OSRestoreInterrupts(enabled);
}

void WUDiMoveTopOfDisconnectedStdDevice(WUDDevInfo* info) {
    WUDControlBlock* wcb = &_wcb;
    int i;
    BOOL enabled = OSDisableInterrupts();
    WUDDevInfoList* other;

    for (i = 0; i < WUD_MAX_STANDARD_DEVICES; i++) {
        if (CompareAddress(wcb->standardList[i].info->address, info->address) != 0) {
            continue;
        }

        for (other = wcb->standardHead; other; other = other->next) {
            if (CompareAddress(other->info->address, info->address) == 0) {
                continue;
            }
            if (other->info->status != WUD_DEV_REGISTERED && other->info->status != WUD_DEV_UNUSED &&
                (IsRemoteName(other->info->config.name) || !WUDIsLinkedWBC())) {
                continue;
            }

            if (SameDevice(wcb->standardHead, &wcb->standardList[i])) {
                if (other == wcb->standardHead->next) {
                    break;
                }
                wcb->standardHead = wcb->standardList[i].next;
            } else {
                wcb->standardList[i].prev->next = wcb->standardList[i].next;
            }
            wcb->standardList[i].next->prev = wcb->standardList[i].prev;

            if (other != wcb->standardHead) {
                wcb->standardList[i].prev = other->prev;
                wcb->standardList[i].next = other;
                other->prev->next = &wcb->standardList[i];
                other->prev = &wcb->standardList[i];
            } else {
                wcb->standardList[i].prev = other;
                wcb->standardList[i].next = other->next;
                other->next->prev = &wcb->standardList[i];
                other->next = &wcb->standardList[i];
            }
            break;
        }
    }

    OSRestoreInterrupts(enabled);
}

// Moves a device to just before the unused entries, or to the end when there are none
void WUDiMoveTopOfUnusedStdDevice(WUDDevInfo* info) {
    WUDControlBlock* wcb = &_wcb;
    int i;
    BOOL enabled = OSDisableInterrupts();
    WUDDevInfoList* other;

    for (i = 0; i < WUD_MAX_STANDARD_DEVICES; i++) {
        if (CompareAddress(wcb->standardList[i].info->address, info->address) != 0) {
            continue;
        }

        for (other = wcb->standardHead; other; other = other->next) {
            if (CompareAddress(other->info->address, info->address) == 0) {
                continue;
            }
            if (other->info->status != WUD_DEV_UNUSED && other != wcb->standardTail) {
                continue;
            }

            if (SameDevice(wcb->standardHead, &wcb->standardList[i])) {
                if (other == wcb->standardHead->next) {
                    break;
                }
                wcb->standardHead = wcb->standardList[i].next;
            } else {
                wcb->standardList[i].prev->next = wcb->standardList[i].next;
            }
            wcb->standardList[i].next->prev = wcb->standardList[i].prev;

            if (other == wcb->standardTail && other->info->status != WUD_DEV_UNUSED) {
                wcb->standardList[i].prev = other;
                wcb->standardList[i].next = NULL;
                other->next = &wcb->standardList[i];
                wcb->standardTail = &wcb->standardList[i];
            } else if (other != wcb->standardHead) {
                wcb->standardList[i].prev = other->prev;
                wcb->standardList[i].next = other;
                other->prev->next = &wcb->standardList[i];
                other->prev = &wcb->standardList[i];
            } else {
                wcb->standardList[i].prev = other;
                wcb->standardList[i].next = other->next;
                other->next->prev = &wcb->standardList[i];
                other->next = &wcb->standardList[i];
            }
            break;
        }
    }

    OSRestoreInterrupts(enabled);
}

static WUDDevInfo* GetOldestSimpleDevice(void) {
    return _wcb.simpleTail->info;
}

static WUDDevInfo* GetOldestStandardDevice(void) {
    return _wcb.standardTail->info;
}

BOOL WUDIsBusy(void) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    if (wcb->syncState == SYNC_IDLE && wcb->deleteState == DELETE_IDLE && wcb->stackState == STACK_READY &&
        wcb->initState == INIT_READY) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }
    OSRestoreInterrupts(enabled);
    return TRUE;
}

static void CleanUpCallback(tBTA_STATUS status) {
    WUDControlBlock* wcb = &_wcb;

    if (status == BTA_SUCCESS) {
        sInitialized = FALSE;
        wcb->libStatus = WUD_LIB_OFF;
        return;
    }

    WUD_DEBUGPrint("WARNING: USB_CLOSE_FAILURE!\n");
}

void __wudSecurityEventStackCallback(tBTA_DM_SEC_EVT event, tBTA_DM_SEC* data) {
    WUDControlBlock* wcb = &_wcb;
    WUDDevInfo* info;
    u8 i;
    tBTA_DM_ENABLE* enable;
    tBTA_DM_LINK_UP* linkUp;
    tBTA_DM_LINK_DOWN* linkDown;
    tBTA_DM_PIN_REQ* pinRequest;
    tBTA_DM_AUTH_CMPL* auth;

    WUD_DEBUGPrint("__wudCleanupStackCallback: ");

    switch (event) {
        case BTA_DM_ENABLE_EVT:
            enable = &data->enable;
            CopyAddress(wcb->hostAddress, enable->bd_addr);
            WUD_DEBUGPrint("BTA_ENABLE_EVT\n");
            WUD_DEBUGPrint("host : " ADDRESS_FORMAT "\n", ADDRESS_ARGS(wcb->hostAddress));
            EnableStack();
            wcb->libStatus = WUD_LIB_ENABLED;
            break;
        case BTA_DM_DISABLE_EVT:
            WUD_DEBUGPrint("BTA_DISABLE_EVT\n");
            BTA_CleanUp(CleanUpCallback);
            break;
        case BTA_DM_PIN_REQ_EVT:
            pinRequest = &data->pin_req;
            WUD_DEBUGPrint("BTA_DM_PIN_REQ_EVT\n");
            SendPinCode(pinRequest->bd_addr);
            break;
        case BTA_DM_AUTH_CMPL_EVT:
            auth = &data->auth_cmpl;
            WUD_DEBUGPrint("BTA_DM_AUTH_CMPL_EVT\n");
            WUD_DEBUGPrint("  addr : " ADDRESS_FORMAT "\n", ADDRESS_ARGS(auth->bd_addr));
            WUD_DEBUGPrint("  key  : " KEY_FORMAT "\n", KEY_ARGS(auth->key));
            WUD_DEBUGPrint("  result = %d\n", auth->key_type);

            if (auth->key_type == HCI_LKEY_TYPE_COMBINATION) {
                break;
            }

            info = WUDiGetDevInfo(auth->bd_addr);
            if (CompareAddress(_work.address, auth->bd_addr) == 0) {
                _work.status = WUD_DEV_AUTHENTICATED;
                if (info == NULL) {
                    info = &_work;
                }
            }
            memcpy(info->linkKey, auth->key, LINK_KEY_LEN);
            break;
        case BTA_DM_AUTHORIZE_EVT:
            WUD_DEBUGPrint("BTA_DM_AUTHORIZE_EVT\n");
            break;
        case BTA_DM_LINK_UP_EVT:
            linkUp = &data->link_up;
            WUD_DEBUGPrint("BTA_DM_LINK_UP_EVT\n");
            WUD_DEBUGPrint("   addr : " ADDRESS_FORMAT "\n", ADDRESS_ARGS(linkUp->bd_addr));

            info = WUDiGetDevInfo(linkUp->bd_addr);
            if (info == NULL && CompareAddress(linkUp->bd_addr, _work.address) == 0) {
                info = &_work;
            }

            if (info == NULL || _WUDGetLinkNumber() == WUD_MAX_CHANNELS) {
                btm_remove_acl(linkUp->bd_addr);
                WUD_DEBUGPrint("%s --> " ADDRESS_FORMAT "\n", info == NULL ? "not paired" : "4 links exist",
                               ADDRESS_ARGS(linkUp->bd_addr));
                break;
            }

            info->status = info->status == WUD_DEV_OPENING ? WUD_DEV_AUTHENTICATED : WUD_DEV_LINKED;
            wcb->linkedCount++;
            break;
        case BTA_DM_LINK_DOWN_EVT:
            linkDown = &data->link_down;
            WUD_DEBUGPrint("BTA_DM_LINK_DOWN_EVT\n");
            WUD_DEBUGPrint("   addr : " ADDRESS_FORMAT "\n", ADDRESS_ARGS(linkDown->bd_addr));
            WUD_DEBUGPrint("result: %d\n", linkDown->status);

            info = WUDiGetDevInfo(linkDown->bd_addr);
            if (info != NULL) {
                info->status = WUD_DEV_REGISTERED;
                wcb->linkedCount--;

                if (CompareAddress(_work.address, linkDown->bd_addr) == 0) {
                    wcb->syncState = SYNC_ERROR;
                }

                // The player turned the remote off, so it gives its channel back
                if (linkDown->status == HCI_ERR_PEER_POWER_OFF) {
                    for (i = 0; i < WUD_MAX_CHANNELS; i++) {
                        if (CompareAddress(_scArray.devices[HISTORY_ENTRY(i)].address, linkDown->bd_addr) == 0) {
                            memset(&_scArray.devices[HISTORY_ENTRY(i)], 0, sizeof(SCBtDeviceInfo));
                            sSettingsChanged = TRUE;
                        }
                    }
                }
            } else if (CompareAddress(_work.address, linkDown->bd_addr) == 0) {
                wcb->syncState = SYNC_ERROR;
                wcb->linkedCount--;
            } else {
                WUD_DEBUGPrint("this device in not paired\n");
            }

            // The count went below 0
            if (wcb->linkedCount <= 255 && wcb->linkedCount >= 250) {
                OSReport("WARNING: link num count is reset.\n");
                wcb->linkedCount = 0;
            }
            break;
        case BTA_DM_SIG_STRENGTH_EVT:
            WUD_DEBUGPrint("BTA_DM_SIG_STRENGTH_EVT\n");
            break;
        case BTA_DM_BUSY_LEVEL_EVT:
            WUD_DEBUGPrint("BTA_DM_BUSY_LEVEL_EVT\n");
            break;
    }
}

void __wudSearchEventStackCallback(tBTA_DM_SEARCH_EVT event, tBTA_DM_SEARCH* data) {
    s32 timeout;

    switch (event) {
        case BTA_DM_INQ_RES_EVT: {
            tBTA_DM_INQ_RES* found = &data->inq_res;

            WUD_DEBUGPrint("INQUIRY RESULT: " ADDRESS_FORMAT "   %02x%02x%02x   %d\n", ADDRESS_ARGS(found->bd_addr),
                           found->dev_class[0], found->dev_class[1], found->dev_class[2], found->rssi);
            sDiscoveredRssi = found->rssi;

            if (_wcb.fastSync == TRUE || (_wcb.fastSync == FALSE && _WUDGetLinkNumber() < WUD_MAX_CHANNELS - 1)) {
                timeout = PAGE_TIMEOUT_SHORT;
            } else {
                timeout = PAGE_TIMEOUT_DEFAULT;
            }
            BTM_WritePageTimeout(timeout);
            break;
        }
        case BTA_DM_INQ_CMPL_EVT:
            WUD_DEBUGPrint("INQUIRY_COMPLETED\n");
            break;
        case BTA_DM_DISC_RES_EVT: {
            tBTA_DM_DISC_RES* found = &data->disc_res;

            CopyAddress(sDiscovered.address, found->bd_addr);
            memcpy(sDiscovered.name, found->bd_name, sizeof(sDiscovered.name));
            sDiscovered.services = found->services;
            sDiscoveredCount++;
            WUD_DEBUGPrint("DISCOVER RESULT:  " ADDRESS_FORMAT "   %s (%04x)\n", ADDRESS_ARGS(sDiscovered.address),
                           sDiscovered.name, sDiscovered.services);
            break;
        }
        case BTA_DM_DISC_CMPL_EVT:
            WUD_DEBUGPrint("DISCOVER COMPLETED\n");
            _wcb.syncState = SYNC_CHECK_SEARCH_RESULT;
            break;
        case BTA_DM_SEARCH_CANCEL_CMPL_EVT:
            WUD_DEBUGPrint("SEARCH CANCEL\n\n");
            ResetAuthFailures();
            ClearDiscovered();
            _wcb.syncState = SYNC_CHECK_SEARCH_RESULT;
            break;
        default:
            WUD_DEBUGPrint("Warning: Search Callback returns invalid event\n");
            break;
    }
}

void WUDVendorSpecificCallback(u8 length, u8* data) {
    u8 event = data[0];
    WUDControlBlock* wcb = &_wcb;

    switch (event) {
        case EVENT_START_PAIRING:
            HandleSyncButton();
            break;
        case EVENT_DELETE_ALL_KEYS:
            HandleSyncButtonHeld();
            break;
        case EVENT_SERIAL_PORT_STATUS:
            wcb->serialPortStatus = data[1];
            break;
        case EVENT_WATCHDOG_RESET:
            OSPanic("WUD.c", 5342, "MODULE FATAL ERROR\n");
            break;
    }
}

void __wudDeviceStatusEventStackCallback(tBTM_DEV_STATUS status) {
    WUD_DEBUGPrint("__wudDeviceStatusEventStackCallback\n");

    if (status == BTM_DEV_STATUS_CMD_TOUT) {
        OSReport("---- WARNING: USB FATAL ERROR! ----\n");
    }
}

void __wudLinkKeyEventStackCallback(void* p1) {
    tBTM_BD_ADDR_LINK_KEY_PAIR* pair;
    WUDControlBlock* wcb = &_wcb;
    WUDDevInfo* info;
    int i;
    tBTM_STORED_LINK_KEYS_EVT* data = p1;
    tBTM_READ_STORED_LINK_KEY_COMPLETE* read;
    tBTM_WRITE_STORED_LINK_KEY_COMPLETE* written;
    tBTM_DELETE_STORED_LINK_KEY_COMPLETE* deleted;
    tBTM_RETURN_LINK_KEYS_EVT* returned;

    switch (data->event) {
        case BTM_CB_EVT_RETURN_LINK_KEYS:
            returned = p1;
            WUD_DEBUGPrint("BTM_CB_EVT_RETURN_LINK_KEYS\n");
            pair = (tBTM_BD_ADDR_LINK_KEY_PAIR*)(returned + 1);
            i = 0;

            while (i < returned->num_keys) {
                info = WUDiGetDevInfo(pair->bd_addr);
                WUD_DEBUGPrint("BD_ADDR:  " ADDRESS_FORMAT "\n", ADDRESS_ARGS(pair->bd_addr));
                WUD_DEBUGPrint("LINKKEY: " KEY_FORMAT "\n", KEY_ARGS(pair->link_key));

                if (!info) {
                    WUD_DEBUGPrint("this device is not stored in NAND\n");
                    info = GetNewDevice();

                    if (!info) {
                        for (i = 0; i < WUD_MAX_SIMPLE_DEVICES; i++) {
                            if (wcb->simpleDevices[i].status == WUD_DEV_UNUSED) {
                                info = &wcb->simpleDevices[i];
                                break;
                            }
                        }
                    }

                    if (info) {
                        info->linkKeyStorage = WUD_KEY_IN_MODULE;
                        info->status = WUD_DEV_REGISTERED;
                        CopyAddress(info->address, pair->bd_addr);
                        memcpy(info->linkKey, pair->link_key, LINK_KEY_LEN);
                    }
                } else {
                    CopyAddress(info->address, pair->bd_addr);
                    memcpy(info->linkKey, pair->link_key, LINK_KEY_LEN);

                    if (info->linkKeyStorage == WUD_KEY_IN_SETTINGS) {
                        info->linkKeyStorage = WUD_KEY_IN_BOTH;
                    }

                    CopyAddress(wcb->lastKeyAddress, pair->bd_addr);
                    WUD_DEBUGPrint("   LAST: " ADDRESS_FORMAT "\n", ADDRESS_ARGS(wcb->lastKeyAddress));
                }

                pair++;
                i++;
            }
            break;
        case BTM_CB_EVT_READ_STORED_LINK_KEYS:
            read = p1;
            WUD_DEBUGPrint("BTM_CB_EVT_READ_STORED_LINK_KEYS\n");
            WUD_DEBUGPrint("  status: %d  max_keys: %d  num_keys: %d\n", read->status, read->max_keys,
                           read->read_keys);
            wcb->linkKeyState = LINK_KEY_IDLE;
            break;
        case BTM_CB_EVT_WRITE_STORED_LINK_KEYS:
            written = p1;
            WUD_DEBUGPrint("BTM_CB_EVT_WRITE_STORED_LINK_KEYS\n");
            WUD_DEBUGPrint("  status: %d  num_keys: %d\n", written->status, written->num_keys);
            wcb->linkKeyState = LINK_KEY_IDLE;
            break;
        case BTM_CB_EVT_DELETE_STORED_LINK_KEYS:
            deleted = p1;
            WUD_DEBUGPrint("BTM_CB_EVT_DELETE_STORED_LINK_KEYS\n");
            WUD_DEBUGPrint("  status: %d  num_keys: %d\n", deleted->status, deleted->num_keys);
            if (deleted->num_keys == 0) {
                WUD_DEBUGPrint("WARNING: no entry is deleted\n");
            }
            wcb->linkKeyState = LINK_KEY_IDLE;
            break;
        default:
            OSPanic("WUD.c", 5498, "Unknown event\n");
    }
}

void __wudPowerMangeEventStackCallback(BD_ADDR address, tBTM_PM_STATUS status, u16 value, u8 hciStatus) {
    WUDControlBlock* wcb = &_wcb;
    WUDDevInfo* info;

    WUD_DEBUGPrint("__wudPowerMangeEventStackCallback\n");
    WUD_DEBUGPrint("hci_status = %d\n", hciStatus);

    info = WUDiGetDevInfo(address);
    if (info == NULL) {
        if (!CompareAddress(_work.address, address)) {
            info = &_work;
        } else {
            WUD_DEBUGPrint("Unknown device is connected and changes the connection type!!!!\n");
            WUD_DEBUGPrint(" addr = " ADDRESS_FORMAT ",  status = %d\n", ADDRESS_ARGS(address), status);
            return;
        }
    }

    switch (status) {
        case BTM_PM_STS_ACTIVE:
            info->status = WUD_DEV_ACTIVE;
            break;
        case BTM_PM_STS_SNIFF:
            info->status = WUD_DEV_SNIFF;
            break;
        default:
            break;
    }

    WUD_DEBUGPrint(" addr = " ADDRESS_FORMAT ",  status = %d\n", ADDRESS_ARGS(info->address), info->status);
}

static void ResetAuthFailures(void) {
    BTM_VendorSpecificCommand(VENDOR_WRITE_RAM, sizeof(sResetAuthCommand), sResetAuthCommand, NULL);
}

static WUDDevInfo* GetBoardDevice(void) {
    WUDControlBlock* wcb = &_wcb;
    WUDDevInfo* info = NULL;
    WUDDevInfoList* entry;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    entry = wcb->standardHead;
    while (entry) {
        if (IsBoardName(entry->info->config.name)) {
            info = entry->info;
        }
        entry = entry->next;
    }
    OSRestoreInterrupts(enabled);
    return info;
}

BD_ADDR_PTR _WUDGetDevAddr(u8 handle) {
    BD_ADDR_PTR address;
    BOOL enabled = OSDisableInterrupts();

    if (handle < WUD_MAX_DEVICES) {
        address = _dev_handle_to_bda[handle];
    } else {
        address = NULL;
    }

    OSRestoreInterrupts(enabled);
    return address;
}

u16 _WUDGetQueuedSize(s8 handle) {
    u16 size;
    BOOL enabled = OSDisableInterrupts();

    if ((u8)handle <= WUD_MAX_DEVICES - 1) {
        size = _dev_handle_queue_size[(u8)handle];
    } else {
        size = 0;
    }

    OSRestoreInterrupts(enabled);
    return size;
}

u16 _WUDGetNotAckedSize(s8 handle) {
    u16 size;
    BOOL enabled = OSDisableInterrupts();

    if ((u8)handle <= WUD_MAX_DEVICES - 1) {
        size = _dev_handle_notack_num[(u8)handle];
    } else {
        size = 0;
    }

    OSRestoreInterrupts(enabled);
    return size;
}

u8 _WUDGetLinkNumber(void) {
    WUDControlBlock* wcb = &_wcb;
    BOOL enabled = OSDisableInterrupts();
    u8 count = wcb->linkedCount;

    OSRestoreInterrupts(enabled);
    return count;
}

WUDDevInfo* WUDiGetDiscoverDevice(void) {
    return &_work;
}

// Remembers which remote used a channel, so that it gets the same one when it connects again
void WUDSetDeviceHistory(s32 chan, BD_ADDR address) {
    if (!address) {
        memset(&_scArray.devices[HISTORY_ENTRY(chan)], 0, sizeof(_scArray.devices[HISTORY_ENTRY(chan)]));
    } else {
        CopyAddress(_scArray.devices[HISTORY_ENTRY(chan)].address, address);
    }

    sSettingsChanged = TRUE;
}

BOOL WUDIsLatestDevice(s32 chan, BD_ADDR address) {
    if (!address) {
        return FALSE;
    }

    if (CompareAddress(_scArray.devices[HISTORY_ENTRY(chan)].address, address) == 0) {
        return TRUE;
    } else {
        return FALSE;
    }
}

void WUDUpdateSCSetting(void) {
    if (!sSettingsChanged) {
        return;
    }

    if (SCSetBtDeviceInfoArray(&_scArray)) {
        SCFlushAsync(NULL);
        sSettingsChanged = FALSE;
    }
}

void WUDiSetDevAddrForHandle(u8 handle, BD_ADDR address) {
    _dev_handle_to_bda[handle] = address;
}

BD_ADDR_PTR WUDiGetDevAddrForHandle(u8 handle) {
    return _dev_handle_to_bda[handle];
}

void WUDiSetQueueSizeForHandle(u8 handle, u16 size) {
    _dev_handle_queue_size[handle] = size;
}

void WUDiSetNotAckNumForHandle(u8 handle, u16 count) {
    _dev_handle_notack_num[handle] = count;
}

// The linker drops the functions below. Only their messages are left in the original executable

void _WUDEnableTestMode(void) {
    WUD_DEBUGPrint("_WUDEnableTestMode\n");
    BTM_EnableTestMode();
}

BOOL _WUDStartSyncDevice(void) {
    WUD_DEBUGPrint("_WUDStartSyncDevice()\n");
    return StartSync(WUD_SYNC_STANDARD, 1, 0, FALSE);
}

void _WUDDeleteStoreDevice(void) {
    WUDDevInfo* info;

    WUD_DEBUGPrint("_WUDDeleteStoreDevice()\n");
    WUD_DEBUGPrint("dev number = %d\n", GetStandardCount());

    info = GetOldestStandardDevice();
    if (info == NULL) {
        WUD_DEBUGPrint("Not Found");
        return;
    }
    WUDiRemoveDevice(info->address);
}

void _WUDRemoveBoard(void) {
    WUDDevInfo* info = GetBoardDevice();

    if (info != NULL) {
        WUD_DEBUGPrint("Found the registered WBC\n");
        WUDiMoveBottomStdDevInfoPtr(info);
        WUDiRemoveDevice(info->address);
        WUD_DEBUGPrint("Removed\n");
    } else {
        WUD_DEBUGPrint("Not Found WBC\n");
    }
}
