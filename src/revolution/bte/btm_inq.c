#include "revolution/bte_manager_private.h"

#include <string.h>

// The search for devices, and how the others find this one

#define SCAN_STANDARD 0
#define SCAN_INTERLACED 1

#define SCAN_FOR_INQUIRIES 1
#define SCAN_FOR_PAGES 2

#define DEFAULT_WINDOW 18
#define DEFAULT_PERIOD 2048
#define MIN_SCAN 18
#define MAX_SCAN 4096

// Who sees this device
#define HIDDEN 0
#define VISIBLE_LIMITED 1
#define VISIBLE 2

#define NOT_CONNECTABLE 0
#define CONNECTABLE 1

// Kinds of inquiry, and the flags of the one in progress
#define INQUIRY_GENERAL 0
#define INQUIRY_LIMITED 1
#define ACTIVE_NONE 0
#define ACTIVE_LIMITED 1
#define ACTIVE_GENERAL 2
#define ACTIVE_PERIODIC 4

#define FILTER_NONE 0
#define FILTER_FOR_INQUIRY 1

#define NO_SIGNAL 0x7F
#define NAME_TIME 40
#define SEEN_SIZE 1800

// Parts of the class of a device
#define CLASS_LIMITED 0x0020
#define CLASS_SERVICE_LOW 0xE0
#define CLASS_MAJOR 0x1F
#define CLASS_MINOR 0xFC

#define GET_CLASS_SERVICE(deviceClass, service)                                                                        \
    do {                                                                                                               \
        (service) = (deviceClass)[0];                                                                                  \
        (service) <<= 8;                                                                                               \
        (service) += (deviceClass)[1] & CLASS_SERVICE_LOW;                                                             \
    } while (0)
#define SET_CLASS(deviceClass, minor, major, service)                                                                  \
    do {                                                                                                               \
        (deviceClass)[2] = (minor);                                                                                    \
        (deviceClass)[1] = (major) + ((service)&CLASS_SERVICE_LOW);                                                    \
        (deviceClass)[0] = (service) >> 8;                                                                             \
    } while (0)

enum {
    STATE_IDLE,
    STATE_CLEAR_FILTER,
    STATE_SET_FILTER,
    STATE_ACTIVE,
};

static void ForgetSeen(void);
static u8 WasSeen(BD_ADDR address);
static BtmFoundDevice* FindDevice(BD_ADDR address);
static BtmFoundDevice* NewDevice(BD_ADDR address);
static u8 SetFilter(u8 filter, BtmInquiryCondition* condition);
static void StartInquiry(BtmInquiry* inquiry);

static const ACCESS_CODE sGeneralCode = {0x9E, 0x8B, 0x33};
static const ACCESS_CODE sLimitedCode = {0x9E, 0x8B, 0x00};

u8 BTM_SetDiscoverability(u16 mode, u16 window, u16 period) {
    u8 scans = 0;
    u16 service;
    u8* deviceClass;
    u8 major;
    u8 minor;
    DEV_CLASS newClass;
    ACCESS_CODE codes[2];
    void* message;
    u8 isLimited;
    u8 wasLimited;

    if (mode != HIDDEN && mode != VISIBLE_LIMITED && mode != VISIBLE) {
        return BTM_BAD_VALUE;
    }
    if (gBtm.controller.state < BTM_CONTROLLER_WAIT_VERSION) {
        return BTM_WAS_RESET;
    }
    if (!window) {
        window = DEFAULT_WINDOW;
    }
    if (!period) {
        period = DEFAULT_PERIOD;
    }
    BTM_LOG(API, LogMsg_3(BTM_TRACE | BT_TRACE_API,
        "BTM_SetDiscoverability: mode %d [NonDisc-0, Lim-1, Gen-2], window 0x%04x, interval 0x%04x", mode, window,
            period));
    if (mode != HIDDEN) {
        if (window < MIN_SCAN || window > MAX_SCAN || period < MIN_SCAN || period > MAX_SCAN || window > period) {
            return BTM_BAD_VALUE;
        }
    }
    if (mode != HIDDEN) {
        if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
            if (mode & VISIBLE_LIMITED) {
                memcpy(codes[0], sLimitedCode, sizeof(ACCESS_CODE));
                memcpy(codes[1], sGeneralCode, sizeof(ACCESS_CODE));
                btsnd_hcic_write_cur_iac_lap(message, 2, codes);
            } else {
                btsnd_hcic_write_cur_iac_lap(message, 1, (ACCESS_CODE*)&sGeneralCode);
            }
            scans |= SCAN_FOR_INQUIRIES;
        } else {
            return BTM_NO_MEMORY;
        }
    }
    if (window != gBtm.inquiry.inquiryWindow || period != gBtm.inquiry.inquiryPeriod) {
        if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
            gBtm.inquiry.inquiryWindow = window;
            gBtm.inquiry.inquiryPeriod = period;
            btsnd_hcic_write_inqscan_cfg(message, period, window);
        } else {
            return BTM_NO_MEMORY;
        }
    }
    if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
        if (gBtm.inquiry.connectable != NOT_CONNECTABLE) {
            scans |= SCAN_FOR_PAGES;
        }
        gBtm.inquiry.discoverable = mode;
        btsnd_hcic_write_scan_enable(message, scans);
    } else {
        return BTM_NO_MEMORY;
    }

    // The class of the device also says that it is limited
    deviceClass = BTM_ReadDeviceClass();
    GET_CLASS_SERVICE(deviceClass, service);
    isLimited = (mode & VISIBLE_LIMITED) ? 1 : 0;
    wasLimited = (service & CLASS_LIMITED) ? 1 : 0;
    if (isLimited ^ wasLimited) {
        minor = deviceClass[2] & CLASS_MINOR;
        major = deviceClass[1] & CLASS_MAJOR;
        if (isLimited) {
            service |= CLASS_LIMITED;
        } else {
            service &= ~CLASS_LIMITED;
        }
        SET_CLASS(newClass, minor, major, service);
        BTM_SetDeviceClass(newClass);
    }
    return BTM_OK;
}

u8 BTM_SetInquiryScanType(u16 type) {
    BT_HDR* message;

    if (type != SCAN_STANDARD && type != SCAN_INTERLACED) {
        return BTM_BAD_VALUE;
    }
    if (!BTM_HAS_INTERLACED_INQUIRY_SCAN(gBtm.controller.features)) {
        return BTM_NOT_SUPPORTED;
    }
    if (type != gBtm.inquiry.inquiryScanType) {
        if (BTM_IsDeviceUp()) {
            if ((message = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
                btsnd_hcic_write_inqscan_type(message, type);
                gBtm.inquiry.inquiryScanType = type;
            } else {
                return BTM_NO_MEMORY;
            }
        } else {
            return BTM_BAD_MODE;
        }
    }
    return BTM_OK;
}

u8 BTM_SetPageScanType(u16 type) {
    BT_HDR* message;

    if (type != SCAN_STANDARD && type != SCAN_INTERLACED) {
        return BTM_BAD_VALUE;
    }
    if (!BTM_HAS_INTERLACED_PAGE_SCAN(gBtm.controller.features)) {
        return BTM_NOT_SUPPORTED;
    }
    if (type != gBtm.inquiry.pageScanType) {
        if (BTM_IsDeviceUp()) {
            if ((message = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
                btsnd_hcic_write_pagescan_type(message, type);
                gBtm.inquiry.pageScanType = type;
            } else {
                return BTM_NO_MEMORY;
            }
        } else {
            return BTM_BAD_MODE;
        }
    }
    return BTM_OK;
}

u8 BTM_SetInquiryMode(u8 mode) {
    BT_HDR* message;

    if (mode != 0 && mode != 1) {
        return BTM_BAD_VALUE;
    }
    if (!BTM_HAS_INQUIRY_SIGNAL(gBtm.controller.features)) {
        return BTM_NOT_SUPPORTED;
    }
    if (!BTM_IsDeviceUp()) {
        return BTM_BAD_MODE;
    }
    if ((message = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
        btsnd_hcic_write_inquiry_mode(message, mode);
    } else {
        return BTM_NO_MEMORY;
    }
    return BTM_OK;
}

u8 BTM_SetConnectability(u16 mode, u16 window, u16 period) {
    void* message;
    u8 scans = 0;
    BtmInquiry* inquiry = &gBtm.inquiry;

    if (mode != NOT_CONNECTABLE && mode != CONNECTABLE) {
        return BTM_BAD_VALUE;
    }
    if (gBtm.controller.state < BTM_CONTROLLER_WAIT_VERSION) {
        return BTM_WAS_RESET;
    }
    if (window == 0) {
        window = DEFAULT_WINDOW;
    }
    if (period == 0) {
        period = DEFAULT_PERIOD;
    }
    BTM_LOG(API, LogMsg_3(BTM_TRACE | BT_TRACE_API,
        "BTM_SetConnectability: mode %d [NonConn-0, Conn-1], window 0x%04x, interval 0x%04x", mode, window, period));
    if (mode == CONNECTABLE) {
        if (window < MIN_SCAN || window > MAX_SCAN || period < MIN_SCAN || period > MAX_SCAN || window > period) {
            return BTM_BAD_VALUE;
        }
        scans |= SCAN_FOR_PAGES;
    }
    if (window != inquiry->pageWindow || period != inquiry->pagePeriod) {
        if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
            inquiry->pageWindow = window;
            inquiry->pagePeriod = period;
            btsnd_hcic_write_pagescan_cfg(message, period, window);
        } else {
            return BTM_NO_MEMORY;
        }
    }
    if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
        if (inquiry->discoverable != HIDDEN) {
            scans |= SCAN_FOR_INQUIRIES;
        }
        inquiry->connectable = mode;
        btsnd_hcic_write_scan_enable(message, scans);
    } else {
        return BTM_NO_MEMORY;
    }
    return BTM_OK;
}

u16 BTM_IsInquiryActive(void) {
    return gBtm.inquiry.active;
}

u8 BTM_CancelInquiry(void) {
    u8 status = BTM_OK;
    BtmInquiry* inquiry = &gBtm.inquiry;

    BTM_LOG(API, LogMsg_0(BTM_TRACE | BT_TRACE_API, "BTM_CancelInquiry called"));
    if (!BTM_IsDeviceUp()) {
        return BTM_BAD_MODE;
    }
    if (inquiry->active && !(inquiry->active & ACTIVE_PERIODIC)) {
        inquiry->active = ACTIVE_NONE;
        inquiry->state = STATE_IDLE;
        inquiry->resultCallback = NULL;
        inquiry->callback = NULL;
        if (inquiry->isFilterActive) {
            inquiry->isFilterActive = FALSE;
            inquiry->waitingFilterEvents++;
        } else {
            if (!btsnd_hcic_inq_cancel()) {
                status = BTM_NO_MEMORY;
            }
        }
        inquiry->counter++;
        ForgetSeen();
    }
    return status;
}

u8 BTM_StartInquiry(BtmInquiryParams* params, BtmCallback onResult, BtmCallback onEnd) {
    u8 status;
    BtmInquiry* inquiry = &gBtm.inquiry;

    BTM_LOG(API, LogMsg_4(BTM_TRACE | BT_TRACE_API, "BTM_StartInquiry: mode: %d, dur: %d, rsps: %d, flt: %d",
        params->mode, params->duration, params->maxCount, params->filter));
    if (inquiry->active != ACTIVE_NONE || inquiry->isFilterActive) {
        return BTM_IS_BUSY;
    }
    if (params->mode != INQUIRY_GENERAL && params->mode != INQUIRY_LIMITED) {
        return BTM_BAD_VALUE;
    }
    if (!BTM_IsDeviceUp()) {
        return BTM_BAD_MODE;
    }
    inquiry->params = *params;
    inquiry->state = STATE_ACTIVE;
    inquiry->callback = onEnd;
    inquiry->resultCallback = onResult;
    inquiry->end.count = 0;
    inquiry->active = params->mode == INQUIRY_LIMITED ? ACTIVE_LIMITED : ACTIVE_GENERAL;
    switch (params->filter) {
        case FILTER_NONE:
            inquiry->state = STATE_SET_FILTER;
            break;
        case HCI_FILTER_CLASS:
        case HCI_FILTER_ADDRESS:
            // The old one goes away first
            inquiry->state = STATE_CLEAR_FILTER;
            params->filter = FILTER_NONE;
            break;
        default:
            return BTM_BAD_VALUE;
    }
    if ((status = SetFilter(params->filter, &params->condition)) != BTM_STARTED) {
        inquiry->state = STATE_IDLE;
    }
    return status;
}

u8 BTM_ReadRemoteDeviceName(BD_ADDR address, BtmCallback callback) {
    BtmInquiryInfo* info = NULL;
    BtmFoundDevice* device;

    BTM_LOG(API, LogMsg_6(BTM_TRACE | BT_TRACE_API, "BTM_ReadRemoteDeviceName: bd addr [%02x%02x%02x%02x%02x%02x]",
        address[0], address[1], address[2], address[3], address[4], address[5]));
    if ((device = FindDevice(address)) != NULL) {
        info = &device->info;
    }
    return btm_initiate_rem_name(address, info, BTM_NAME_FOR_USER, NAME_TIME, callback);
}

u8 BTM_CancelRemoteDeviceName(void) {
    BtmInquiry* inquiry = &gBtm.inquiry;

    BTM_LOG(API, LogMsg_0(BTM_TRACE | BT_TRACE_API, "BTM_CancelRemoteDeviceName()"));
    if (inquiry->nameFlags & BTM_NAME_FOR_USER) {
        if (btsnd_hcic_rmt_name_req_cancel(inquiry->nameAddress)) {
            return BTM_STARTED;
        } else {
            return BTM_NO_MEMORY;
        }
    } else {
        return BTM_BAD_MODE;
    }
}

BtmInquiryInfo* BTM_InqDbRead(BD_ADDR address) {
    u16 i;
    BtmFoundDevice* device = gBtm.inquiry.devices;

    BTM_LOG(API, LogMsg_6(BTM_TRACE | BT_TRACE_API, "BTM_InqDbRead: bd addr [%02x%02x%02x%02x%02x%02x]",
        address[0], address[1], address[2], address[3], address[4], address[5]));
    for (i = 0; i < BTM_FOUND_DEVICES; i++, device++) {
        if (device->isUsed && memcmp(device->info.result.address, address, BD_ADDR_LEN) == 0) {
            return &device->info;
        }
    }
    return NULL;
}

BtmInquiryInfo* BTM_InqDbFirst(void) {
    u16 i;
    BtmFoundDevice* device = gBtm.inquiry.devices;

    for (i = 0; i < BTM_FOUND_DEVICES; i++, device++) {
        if (device->isUsed) {
            return &device->info;
        }
    }
    return NULL;
}

BtmInquiryInfo* BTM_InqDbNext(BtmInquiryInfo* info) {
    BtmFoundDevice* device;
    u16 i;

    if (info) {
        device = (BtmFoundDevice*)((u8*)info - offsetof(BtmFoundDevice, info));
        i = device - gBtm.inquiry.devices + 1;
        for (device = &gBtm.inquiry.devices[i]; i < BTM_FOUND_DEVICES; i++, device++) {
            if (device->isUsed) {
                return &device->info;
            }
        }
        return NULL;
    } else {
        return BTM_InqDbFirst();
    }
}

u8 BTM_ClearInqDb(BD_ADDR address) {
    BtmInquiry* inquiry = &gBtm.inquiry;

    if (inquiry->active != ACTIVE_NONE || inquiry->nameFlags || inquiry->isFilterActive) {
        return BTM_IS_BUSY;
    }
    btm_clr_inq_db(address);
    return BTM_OK;
}

void btm_inq_db_reset(void) {
    BtmRemoteName name;
    BtmInquiry* inquiry = &gBtm.inquiry;
    u8 count;
    u8 active;
    u8 status;

    btu_stop_timer(&inquiry->timer);
    if (inquiry->active != ACTIVE_NONE) {
        active = inquiry->active;
        inquiry->active = ACTIVE_NONE;
        if (active == ACTIVE_LIMITED || active == ACTIVE_GENERAL) {
            if (inquiry->callback) {
                count = 0;
                inquiry->callback(&count);
            }
        }
    }
    if (inquiry->nameFlags & BTM_NAME_FOR_USER) {
        btu_stop_timer(&inquiry->nameTimer);
        inquiry->nameFlags = 0;
        memset(inquiry->nameAddress, 0, BD_ADDR_LEN);
        if (inquiry->nameCallback) {
            name.status = BTM_WAS_RESET;
            inquiry->nameCallback(&name);
            inquiry->nameCallback = NULL;
        }
    }
    if (inquiry->isFilterActive) {
        inquiry->isFilterActive = FALSE;
        if (inquiry->filterCallback) {
            status = BTM_WAS_RESET;
            inquiry->filterCallback(&status);
        }
    }
    inquiry->state = STATE_IDLE;
    inquiry->waitingFilterEvents = 0;
    inquiry->resultCallback = NULL;
    btm_clr_inq_db(NULL);
    ForgetSeen();
    inquiry->discoverable = HIDDEN;
    inquiry->connectable = NOT_CONNECTABLE;
    inquiry->pageScanType = SCAN_STANDARD;
    inquiry->inquiryScanType = SCAN_STANDARD;
}

void btm_inq_db_init(void) {}

// Without an address, forgets all
void btm_clr_inq_db(BD_ADDR address) {
    BtmInquiry* inquiry = &gBtm.inquiry;
    BtmFoundDevice* device = inquiry->devices;
    u16 i;

    for (i = 0; i < BTM_FOUND_DEVICES; i++, device++) {
        if (device->isUsed) {
            if (!address || memcmp(device->info.result.address, address, BD_ADDR_LEN) == 0) {
                device->isUsed = FALSE;
                if (gBtm.inquiry.changeCallback) {
                    gBtm.inquiry.changeCallback(&device->info, FALSE);
                }
            }
        }
    }
}

static void ForgetSeen(void) {
    BtmInquiry* inquiry = &gBtm.inquiry;

    if (inquiry->seen) {
        GKI_freebuf(inquiry->seen);
        inquiry->seen = NULL;
    }
    inquiry->seenCount = 0;
    inquiry->maxSeen = 0;
}

// And remembers the ones that are new
static u8 WasSeen(BD_ADDR address) {
    BtmInquiry* inquiry = &gBtm.inquiry;
    BtmSeenDevice* seen = inquiry->seen;
    u16 i;

    if (inquiry->active & ACTIVE_PERIODIC || !seen) {
        return FALSE;
    }
    for (i = 0; i < inquiry->seenCount; i++, seen++) {
        if (memcmp(seen->address, address, BD_ADDR_LEN) == 0 && seen->inquiry == inquiry->counter) {
            return TRUE;
        }
    }
    if (i < inquiry->maxSeen) {
        seen->inquiry = inquiry->counter;
        memcpy(seen->address, address, BD_ADDR_LEN);
        inquiry->seenCount++;
    }
    return FALSE;
}

static BtmFoundDevice* FindDevice(BD_ADDR address) {
    u16 i;
    BtmFoundDevice* device = gBtm.inquiry.devices;

    for (i = 0; i < BTM_FOUND_DEVICES; i++, device++) {
        if (device->isUsed && memcmp(device->info.result.address, address, BD_ADDR_LEN) == 0) {
            return device;
        }
    }
    return NULL;
}

// Takes the place of the oldest when the list is full
static BtmFoundDevice* NewDevice(BD_ADDR address) {
    u16 i;
    BtmFoundDevice* device = gBtm.inquiry.devices;
    BtmFoundDevice* oldest = gBtm.inquiry.devices;
    u32 time = 0xFFFFFFFF;

    for (i = 0; i < BTM_FOUND_DEVICES; i++, device++) {
        if (!device->isUsed) {
            memset(device, 0, sizeof(*device));
            memcpy(device->info.result.address, address, BD_ADDR_LEN);
            device->isUsed = TRUE;
            return device;
        }
        if (device->time < time) {
            oldest = device;
            time = device->time;
        }
    }
    if (gBtm.inquiry.changeCallback) {
        gBtm.inquiry.changeCallback(&oldest->info, FALSE);
    }
    memset(oldest, 0, sizeof(*oldest));
    memcpy(oldest->info.result.address, address, BD_ADDR_LEN);
    oldest->isUsed = TRUE;
    return oldest;
}

static u8 SetFilter(u8 filter, BtmInquiryCondition* condition) {
    void* message;
    u8 size = DEV_CLASS_LEN * 2;
    u8 buffer[DEV_CLASS_LEN * 2];
    u8* values = buffer;

    message = GKI_getpoolbuf(GKI_POOL_COMMAND);
    if (message) {
        switch (filter) {
            case HCI_FILTER_CLASS:
                memcpy(buffer, condition->classes.deviceClass, DEV_CLASS_LEN);
                memcpy(&buffer[DEV_CLASS_LEN], condition->classes.mask, DEV_CLASS_LEN);
                break;
            case HCI_FILTER_ADDRESS:
                values = condition->address;
                break;
            case FILTER_NONE:
                size = 0;
                break;
            default:
                return BTM_BAD_VALUE;
        }
        gBtm.inquiry.isFilterActive = TRUE;
        btsnd_hcic_set_event_filter(message, FILTER_FOR_INQUIRY, filter, values, size);
        return BTM_STARTED;
    } else {
        return BTM_NO_MEMORY;
    }
}

void btm_event_filter_complete(u8* data) {
    u8 hciStatus;
    u8 status;
    BtmInquiry* inquiry = &gBtm.inquiry;
    BtmCallback callback = inquiry->filterCallback;

    if (inquiry->waitingFilterEvents != 0) {
        inquiry->waitingFilterEvents--;
        return;
    }
    if (inquiry->isFilterActive == TRUE) {
        BT_GET8(data, hciStatus);
        if (hciStatus != HCI_OK) {
            BTM_LOG(WARNING, LogMsg_1(BTM_TRACE | BT_TRACE_WARNING,
                "BTM Warning: Set Event Filter Failed (HCI returned 0x%x)", hciStatus));
            status = BTM_FAILED;
        } else {
            status = BTM_OK;
        }
        if (inquiry->state == STATE_IDLE) {
            inquiry->isFilterActive = FALSE;
            if (callback) {
                callback(&status);
            }
        } else {
            if (status != BTM_OK) {
                btm_process_inq_complete(BTM_FAILED);
                inquiry->isFilterActive = FALSE;
                inquiry->active = ACTIVE_NONE;
                inquiry->state = STATE_IDLE;
                return;
            }
            if (inquiry->state == STATE_CLEAR_FILTER) {
                if ((status = SetFilter(inquiry->params.filter, &inquiry->params.condition)) == BTM_STARTED) {
                    inquiry->state = STATE_SET_FILTER;
                } else {
                    inquiry->isFilterActive = FALSE;
                    btm_process_inq_complete(BTM_FAILED);
                }
            } else {
                inquiry->state = STATE_ACTIVE;
                inquiry->isFilterActive = FALSE;
                StartInquiry(inquiry);
            }
        }
    }
}

static void StartInquiry(BtmInquiry* inquiry) {
    const ACCESS_CODE* code;
    BtmInquiryParams* params = &inquiry->params;

    params->maxCount = params->maxCount <= BTM_FOUND_DEVICES ? params->maxCount : BTM_FOUND_DEVICES;
    code = inquiry->active & ACTIVE_LIMITED ? &sLimitedCode : &sGeneralCode;
    if (inquiry->active & ACTIVE_PERIODIC) {
        if (!btsnd_hcic_per_inq_mode(inquiry->maxDelay, inquiry->minDelay, *code, params->duration,
                                     params->maxCount)) {
            btm_process_inq_complete(BTM_NO_MEMORY);
        }
    } else {
        ForgetSeen();
        if ((inquiry->seen = (BtmSeenDevice*)GKI_getbuf(SEEN_SIZE)) != NULL) {
            inquiry->maxSeen = SEEN_SIZE / sizeof(*inquiry->seen);
            memset(inquiry->seen, 0, SEEN_SIZE);
        }
        if (!btsnd_hcic_inquiry(*code, params->duration, 0)) {
            btm_process_inq_complete(BTM_NO_MEMORY);
        }
    }
}

void btm_process_inq_results(u8* data, u8 hasSignal) {
    u8 count;
    u8 i;
    BD_ADDR address;
    BtmFoundDevice* device;
    BtmInquiryResult* result;
    u8 isNew = TRUE;
    BtmInquiry* inquiry = &gBtm.inquiry;
    BtmCallback callback = inquiry->resultCallback;
    u8 repetitionMode = 0;
    u8 periodMode = 0;
    u8 scanMode = 0;
    u8 rssi = 0;
    DEV_CLASS deviceClass;
    u16 clockOffset;

    if (!inquiry->active) {
        return;
    }
    BT_GET8(data, count);
    for (i = 0; i < count; i++) {
        BT_GET_ADDRESS(data, address);
        BT_GET8(data, repetitionMode);
        BT_GET8(data, periodMode);
        if (!hasSignal) {
            BT_GET8(data, scanMode);
        }
        BT_GET_CLASS(data, deviceClass);
        BT_GET16(data, clockOffset);
        if (hasSignal) {
            BT_GET8(data, rssi);
        }
        if (WasSeen(address)) {
            continue;
        }
        if (gBtm.inquiryFilter) {
            if (!gBtm.inquiryFilter(address, deviceClass)) {
                continue;
            }
        }
        device = FindDevice(address);
        if (!device) {
            device = NewDevice(address);
            isNew = TRUE;
        } else if (device->inquiry == inquiry->counter) {
            isNew = FALSE;
        }
        if (isNew == TRUE) {
            result = &device->info.result;
            result->repetitionMode = repetitionMode;
            result->periodMode = periodMode;
            result->scanMode = scanMode;
            result->deviceClass[0] = deviceClass[0];
            result->deviceClass[1] = deviceClass[1];
            result->deviceClass[2] = deviceClass[2];
            result->clockOffset = clockOffset | BTM_CLOCK_IS_VALID;
            if (hasSignal) {
                result->rssi = (s8)rssi;
            } else {
                result->rssi = NO_SIGNAL;
            }
            device->time = GKI_get_tick_count();
            device->inquiry = inquiry->counter;
            inquiry->end.count++;
            if (!(inquiry->active & ACTIVE_PERIODIC) && inquiry->params.maxCount &&
                inquiry->end.count == inquiry->params.maxCount) {
                btsnd_hcic_inq_cancel();
            }
            device->info.isNameKnown = FALSE;
            if (callback) {
                callback(result);
            }
            if (inquiry->changeCallback) {
                inquiry->changeCallback(&device->info, TRUE);
            }
        }
    }
}

void btm_process_inq_complete(u8 status) {
    BtmCallback callback = gBtm.inquiry.callback;
    BtmInquiry* inquiry = &gBtm.inquiry;

    if (inquiry->active) {
        inquiry->counter++;
        inquiry->end.status = status == HCI_OK ? BTM_OK : BTM_FAILED;
        if (!(inquiry->active & ACTIVE_PERIODIC)) {
            inquiry->resultCallback = NULL;
            inquiry->active = ACTIVE_NONE;
            inquiry->state = STATE_IDLE;
            inquiry->callback = NULL;
            ForgetSeen();
            BTM_LOG(DEBUG, LogMsg_2(BTM_TRACE | BT_TRACE_DEBUG, "BTM Inq Compl Callback: status 0x%02x, num results %d",
                inquiry->end.status, inquiry->end.count));
            if (callback) {
                callback(&inquiry->end);
            }
        }
    }
}

// The user can join the request that the security made for the same device
u8 btm_initiate_rem_name(BD_ADDR address, BtmInquiryInfo* info, u8 user, u32 timeout, BtmCallback callback) {
    BtmInquiry* inquiry = &gBtm.inquiry;
    u8 mustSend = TRUE;
    u8 isSent = TRUE;
    u8 status = BTM_STARTED;

    if (!BTM_IsDeviceUp()) {
        return BTM_BAD_MODE;
    }
    if (!(inquiry->nameFlags & user)) {
        if (user == BTM_NAME_FOR_USER) {
            if (inquiry->nameFlags) {
                if (memcmp(address, inquiry->nameAddress, BD_ADDR_LEN) == 0) {
                    mustSend = FALSE;
                } else {
                    return BTM_IS_BUSY;
                }
            }
            inquiry->nameCallback = callback;
        } else if (inquiry->nameFlags != 0) {
            return BTM_IS_BUSY;
        }
        if (mustSend) {
            memcpy(inquiry->nameAddress, address, BD_ADDR_LEN);
            btu_start_timer(&inquiry->nameTimer, BTU_TIMER_REMOTE_NAME, timeout);
            if (info) {
                isSent = btsnd_hcic_rmt_name_req(address, info->result.repetitionMode, info->result.scanMode,
                                                 info->result.clockOffset | BTM_CLOCK_IS_VALID);
            } else {
                isSent = btsnd_hcic_rmt_name_req(address, 1, 0, 0);
            }
        }
        if (isSent) {
            inquiry->nameFlags |= user;
        } else {
            status = BTM_NO_MEMORY;
        }
    } else {
        status = BTM_IS_BUSY;
    }
    return status;
}

void btm_process_remote_name(BD_ADDR address, u8* name, u16 size, u8 hciStatus) {
    BtmRemoteName result;
    BtmInquiry* inquiry = &gBtm.inquiry;
    BtmCallback callback = inquiry->nameCallback;
    u8* copy;
    u8 flags = inquiry->nameFlags;
    u16 left;

    btu_stop_timer(&inquiry->nameTimer);
    inquiry->nameFlags = 0;
    if (hciStatus == HCI_OK) {
        copy = result.name;
        result.size = size < BD_NAME_LEN ? size : BD_NAME_LEN;
        result.status = BTM_OK;
        left = result.size;
        while (left > 0) {
            *copy++ = *name++;
            left--;
        }
    } else {
        result.status = BTM_BAD_RETURN;
        result.size = 0;
        result.name[0] = 0;
    }
    memset(inquiry->nameAddress, 0, BD_ADDR_LEN);
    if (flags & BTM_NAME_FOR_USER) {
        inquiry->nameCallback = NULL;
        if (callback) {
            callback(&result);
        }
    }
}

void btm_inq_rmt_name_failed(void) {
    btm_process_remote_name(NULL, NULL, 0, HCI_ERROR_UNKNOWN);
    btm_sec_rmt_name_request_complete(NULL, NULL, HCI_ERROR_UNKNOWN);
}
