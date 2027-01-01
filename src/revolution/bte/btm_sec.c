#include "revolution/bte_l2cap_private.h"

#include <string.h>

// The security: who each device is, and what it can use

#define MODE_NONE 1
#define MODE_SERVICE 2
#define MODE_LINK 3

#define PIN_FIXED 1
#define PIN_MAX 16
#define PIN_TIME 60
#define NAME_TIME 30
#define PACKETS_TO_BOND (BTM_PACKET_DM1 | BTM_PACKET_DH1)

#define ENCRYPTION_OFF 0
#define ENCRYPTION_ONE_LINK 1

// The class of a keyboard, which has a fixed code
#define CLASS_MAJOR(deviceClass) ((deviceClass)[1] & 0x1F)
#define CLASS_PERIPHERAL 5
#define CLASS_KEYBOARD 0x40

// What a service asks for, from the ones that call and from the ones that are called
#define IN_AUTHORIZE 1
#define IN_AUTHENTICATE 2
#define IN_ENCRYPT 4
#define OUT_AUTHORIZE 8
#define OUT_AUTHENTICATE 0x10
#define OUT_ENCRYPT 0x20
#define BOND 0x40
#define ALL_LEVELS (IN_AUTHORIZE | IN_AUTHENTICATE | IN_ENCRYPT | OUT_AUTHORIZE | OUT_AUTHENTICATE | OUT_ENCRYPT)

#define STATE_IDLE 0
#define STATE_AUTHENTICATING 1
#define STATE_ENCRYPTING 2
#define STATE_GETTING_NAME 3
#define STATE_AUTHORIZING 4
#define STATE_DISCONNECTING 5

#define MAX_SERVICE_ID 46
#define NO_SERVICE 0xFFFF
#define TRUST_ALL 0xFFFFFFFF
#define TRUSTS(words, service)                                                                                         \
    ((((words)[(u32)(service) / 32]) & (u32)((u32)1 << ((u32)(service) % 32))) ? TRUE : FALSE)

#define ERROR_LINK_TIMEOUT 8
#define ERROR_NOT_ALLOWED 0xC
#define ERROR_ANSWER_TIMEOUT 0x22
#define ERROR_COLLISION 0x23

#define KEY_TYPE_UNKNOWN 0xFF

// Tells the one who asked for the check
#define END_REQUEST(device, address, result)                                                                           \
    (device)->callback(address, (device)->data, result);                                                               \
    (device)->callback = NULL

static u8 Execute(BtmDevice* device);
static u8 StartName(BtmDevice* device);
static u8 StartAuthentication(BtmDevice* device);
static u8 StartEncryption(BtmDevice* device);
static u8 StartAuthorization(BtmDevice* device);
static u8 TrustsAll(u32* trusted);
static BtmService* FindFirst(u16 channel);
static BtmService* FindNext(BtmService* service);
static BtmService* FindInside(u8 isOut, u16 channel, u32 protocol, u32 id);
static void OnCollisionTime(BtTimer* timer);
static void RestoreMode(void);
static void ClearChannel(BtmDevice* device);

u8 BTM_SecRegister(BtmSecurityCallbacks* callbacks) {
    gBtm.callbacks = *callbacks;
    BTM_LOG(EVENT, LogMsg_0(BTM_TRACE | BT_TRACE_EVENT, "BTM_Sec: application registered"));
    return TRUE;
}

u8 BTM_SecAddRmtNameNotifyCallback(BtmNameCallback callback) {
    int i;

    for (i = 0; i < BTM_CALLBACKS; i++) {
        if (gBtm.nameCallbacks[i]) {
            continue;
        }
        gBtm.nameCallbacks[i] = callback;
        return TRUE;
    }
    return FALSE;
}

u8 BTM_SecDeleteRmtNameNotifyCallback(BtmNameCallback callback) {
    int i;

    for (i = 0; i < BTM_CALLBACKS; i++) {
        if (gBtm.nameCallbacks[i] != callback) {
            continue;
        }
        gBtm.nameCallbacks[i] = NULL;
        return TRUE;
    }
    return FALSE;
}

void BTM_SetSecurityMode(u8 mode) {
    switch (mode) {
        case MODE_NONE:
        case MODE_SERVICE:
        case MODE_LINK:
            break;
        default:
            BTM_LOG(ERROR, LogMsg_1(BTM_TRACE | BT_TRACE_ERROR, "BTM_SetSecurityMode: mode:%d", mode));
            return;
    }
    if (gBtm.securityMode == MODE_LINK && mode != MODE_LINK) {
        BTM_LOG(DEBUG, LogMsg_0(BTM_TRACE | BT_TRACE_DEBUG, "BTM_SetSecurityMode: Authen Enable -> FALSE"));
        btsnd_hcic_write_auth_enable(FALSE);
        btsnd_hcic_write_encr_mode(ENCRYPTION_OFF);
    }
    if (gBtm.securityMode != MODE_LINK && mode == MODE_LINK) {
        BTM_LOG(DEBUG, LogMsg_0(BTM_TRACE | BT_TRACE_DEBUG, "BTM_SetSecurityMode: Authen Enable -> TRUE"));
        btsnd_hcic_write_auth_enable(TRUE);
        btsnd_hcic_write_encr_mode(ENCRYPTION_ONE_LINK);
    }
    gBtm.securityMode = mode;
}

void BTM_SetPinType(u8 type, u8* pin, u8 size) {
    BTM_LOG(API, LogMsg_3(BTM_TRACE | BT_TRACE_API,
        "BTM_SetPinType: pin type %d [variable-0, fixed-1], code %s, length %d", type, (u32)pin, size));
    if (gBtm.controller.state > BTM_CONTROLLER_AFTER_RESET) {
        btsnd_hcic_write_pin_type(type);
    }
    gBtm.config.isPinFixed = type;
    gBtm.config.pinSize = size;
    memcpy(gBtm.config.pin, pin, size);
}

u8 BTM_SetSecurityLevel(u8 isOut, char* name, u8 id, u8 level, u16 channel, u32 protocol, u32 inner) {
    BtmService* service;
    u16 i;
    u16 freeIndex = NO_SERVICE;
    u8 isFound = FALSE;

    service = gBtm.services;
    for (i = 0; i < BTM_SERVICES; i++, service++) {
        if (service->flags & BTM_DEVICE_IN_USE) {
            if (service->service != channel) {
                continue;
            }
            if (service->protocol != protocol) {
                continue;
            }
            if (id != service->id) {
                continue;
            }
            if (strncmp(name, (char*)service->outName, BTM_SERVICE_NAME_SIZE - 1) != 0 &&
                strncmp(name, (char*)service->inName, BTM_SERVICE_NAME_SIZE - 1) != 0) {
                continue;
            }
            isFound = TRUE;
            break;
        }
        if (!isFound) {
            isFound = TRUE;
            freeIndex = i;
        }
    }
    if (isFound) {
        if (i >= BTM_SERVICES) {
            i = freeIndex;
            service = &gBtm.services[i];
        }
        service->service = channel;
        service->id = id;
        service->protocol = protocol;
        if (isOut) {
            service->outChannel = inner;
            service->flags &= ~(OUT_AUTHORIZE | OUT_AUTHENTICATE | OUT_ENCRYPT);
            strncpy((char*)service->outName, name, BTM_SERVICE_NAME_SIZE - 1);
        } else {
            service->inChannel = inner;
            service->flags &= ~(IN_AUTHORIZE | IN_AUTHENTICATE | IN_ENCRYPT);
            strncpy((char*)service->inName, name, BTM_SERVICE_NAME_SIZE - 1);
        }
        service->flags |= (u8)(level | BTM_DEVICE_IN_USE);
        BTM_LOG(API, LogMsg_6(BTM_TRACE | BT_TRACE_API,
            "BTM_SEC_REG[%d]: id %d, is_orig %d, psm 0x%04x, proto_id %d, chan_id %d", i, id, isOut, channel,
                protocol, inner));
        BTM_LOG(API, LogMsg_3(BTM_TRACE | BT_TRACE_API,
            "               : sec: 0x%x, service name [%s] (up to %d chars saved)", service->flags, (u32)name,
                BTM_SERVICE_NAME_SIZE - 1));
    } else {
        BTM_LOG(WARNING, LogMsg_1(BTM_TRACE | BT_TRACE_WARNING, "BTM_SEC_REG: Out of Service Records (%d)",
            BTM_SERVICES));
    }
    return isFound;
}

// The answer of the user to the request of a code
void BTM_PINCodeReply(BD_ADDR address, u8 result, u8 size, u8* pin, u32* trusted) {
    BtmDevice* device;

    if (!gBtm.pinTimer.param) {
        return;
    }
    btu_stop_timer(&gBtm.pinTimer);
    gBtm.pinTimer.param = 0;
    memset(gBtm.pinAddress, 0xFF, BD_ADDR_LEN);
    if (result) {
        gBtm.reason = HCI_ERROR_REJECTED_SECURITY;
        btsnd_hcic_pin_code_neg_reply(address);
    } else {
        gBtm.reason = HCI_OK;
        btsnd_hcic_pin_code_req_reply(address, size, pin);
        if ((device = btm_find_dev(address)) != NULL) {
            BTM_COPY_TRUST(device->trusted, trusted);
        }
    }
}

void BTM_DeviceAuthorized(BD_ADDR address, u8 result, u32* trusted) {
    BtmDevice* device;

    if ((device = btm_find_dev(address)) == NULL) {
        BTM_LOG(WARNING, LogMsg_6(BTM_TRACE | BT_TRACE_WARNING,
            "Security Manager: Attempting Authorization of Unknown Device Address [%02x%02x%02x%02x%02x%02x]",
                address[0], address[1], address[2], address[3], address[4], address[5]));
        return;
    }
    BTM_LOG(EVENT, LogMsg_2(BTM_TRACE | BT_TRACE_EVENT, "Security Manager: authorized status:%d State:%d",
        result, device ? device->state : 0));
    if (result == BTM_OK) {
        device->flags |= BTM_DEVICE_AUTHORIZED;
        BTM_COPY_TRUST(device->trusted, trusted);
    }
    if (device->state != STATE_AUTHORIZING) {
        return;
    }
    device->state = STATE_IDLE;
    if (result != BTM_OK) {
        if (device->callback) {
            ClearChannel(device);
            END_REQUEST(device, address, result);
        }
        return;
    }
    if ((result = Execute(device)) != BTM_STARTED) {
        if (device->callback) {
            ClearChannel(device);
            END_REQUEST(device, address, result);
        }
    }
}

u8 BTM_SecBond(BD_ADDR address, u8 size, u8* pin, u32* trusted) {
    BtmDevice* device;
    BtmInquiryInfo* info;
    u8* features;
    u8 canSwitch;
    u8 isSent;

    BTM_LOG(API, LogMsg_6(BTM_TRACE | BT_TRACE_API, "BTM_SecBond BDA: %02x:%02x:%02x:%02x:%02x:%02x",
        address[0], address[1], address[2], address[3], address[4], address[5]));
    if (size > PIN_MAX) {
        BTM_LOG(ERROR, LogMsg_1(BTM_TRACE | BT_TRACE_ERROR, "BTM_SecBond: Illegal Pin len:%d", size));
        return BTM_BAD_VALUE;
    }
    device = btm_find_dev(address);
    if (!device) {
        device = btm_sec_alloc_dev(address);
        if (!device) {
            BTM_LOG(ERROR, LogMsg_0(BTM_TRACE | BT_TRACE_ERROR, "BTM_SecBond: no device block"));
            return BTM_NO_MEMORY;
        }
    }
    if (device->handle != HCI_NO_HANDLE && device->flags & BTM_DEVICE_AUTHENTICATED) {
        BTM_LOG(WARNING, LogMsg_0(BTM_TRACE | BT_TRACE_WARNING, "BTM_SecBond -> Already Paired"));
        return BTM_OK;
    }
    if (BTM_DeleteStoredLinkKey(address, NULL) != BTM_OK) {
        return BTM_NO_MEMORY;
    }
    device->security = BOND | OUT_AUTHENTICATE;
    device->isOut = TRUE;
    BTM_COPY_TRUST(device->trusted, trusted);
    gBtm.pinSize = size;
    if (size) {
        memcpy(gBtm.pin, pin, size);
    }
    device->flags &= ~(BTM_DEVICE_HAS_KEY | BTM_DEVICE_AUTHENTICATED | BTM_DEVICE_ENCRYPTED);
    if (CLASS_MAJOR(device->deviceClass) == CLASS_PERIPHERAL && device->deviceClass[2] & CLASS_KEYBOARD &&
        gBtm.config.isPinFixed != PIN_FIXED) {
        gBtm.hasPinTypeChanged = TRUE;
        btsnd_hcic_write_pin_type(PIN_FIXED);
    }
    gBtm.bondReason = 0;
    if (device->handle != HCI_NO_HANDLE) {
        device->flags &= ~BTM_DEVICE_HAS_KEY;
        if (!StartAuthentication(device)) {
            return BTM_NO_MEMORY;
        } else {
            gBtm.hasBondConnected = FALSE;
            return BTM_STARTED;
        }
    }

    // Without a link, the controller asks for the code when it makes one
    if (gBtm.securityMode != MODE_LINK) {
        BTM_LOG(DEBUG, LogMsg_0(BTM_TRACE | BT_TRACE_DEBUG, "BTM_SecBond: Authen Enable -> TRUE"));
        if (!btsnd_hcic_write_auth_enable(TRUE)) {
            BTM_LOG(ERROR, LogMsg_0(BTM_TRACE | BT_TRACE_ERROR, "BTM_SecBond: no buffer"));
            return BTM_NO_MEMORY;
        }
        gBtm.hasModeChanged = TRUE;
    }
    gBtm.hasBondConnected = TRUE;
    features = BTM_ReadLocalFeatures();
    if (BTM_HAS_SWITCH(features)) {
        canSwitch = TRUE;
    } else {
        canSwitch = FALSE;
    }
    device->isConnected = FALSE;
    if ((info = BTM_InqDbRead(address)) != NULL) {
        isSent = btsnd_hcic_create_conn(address, PACKETS_TO_BOND, info->result.repetitionMode, info->result.scanMode,
                                        info->result.clockOffset | BTM_CLOCK_IS_VALID, canSwitch);
    } else {
        isSent = btsnd_hcic_create_conn(address, PACKETS_TO_BOND, 1, 0, device->clockOffset, canSwitch);
    }
    if (isSent) {
        return BTM_STARTED;
    }
    BTM_LOG(ERROR, LogMsg_0(BTM_TRACE | BT_TRACE_ERROR, "BTM_SecBond: no buffer"));
    RestoreMode();
    return BTM_NO_MEMORY;
}

u8 BTM_SetEncryption(BD_ADDR address, BtmSecurityCallback callback, void* data) {
    BtmDevice* device;
    u8 result;

    device = btm_find_dev(address);
    if (!device || (device->handle == HCI_NO_HANDLE)) {
        BTM_LOG(WARNING, LogMsg_0(BTM_TRACE | BT_TRACE_WARNING, "Security Manager: BTM_SetEncryption not connected"));
        if (callback) {
            callback(address, data, BTM_BAD_MODE);
        }
        return BTM_BAD_MODE;
    }
    if ((device->flags & (BTM_DEVICE_AUTHENTICATED | BTM_DEVICE_ENCRYPTED)) ==
        (BTM_DEVICE_AUTHENTICATED | BTM_DEVICE_ENCRYPTED)) {
        BTM_LOG(EVENT, LogMsg_0(BTM_TRACE | BT_TRACE_EVENT, "Security Manager: BTM_SetEncryption already encrypted"));
        if (callback) {
            callback(address, data, BTM_OK);
        }
        return BTM_OK;
    }
    if (device->callback) {
        BTM_LOG(WARNING, LogMsg_0(BTM_TRACE | BT_TRACE_WARNING, "Security Manager: BTM_SetEncryption busy"));
        if (callback) {
            callback(address, data, BTM_IS_BUSY);
        }
        return BTM_IS_BUSY;
    }
    device->callback = callback;
    device->data = data;
    device->security |= IN_AUTHENTICATE | IN_ENCRYPT;
    device->isOut = FALSE;
    BTM_LOG(API, LogMsg_4(BTM_TRACE | BT_TRACE_API,
        "Security Manager: BTM_SetEncryption Handle:%d State:%d Flags:0x%x Required:0x%x", device->handle,
            device->state, device->flags, device->security));
    if ((result = Execute(device)) != BTM_STARTED && callback) {
        callback(address, device->data, result);
        device->callback = NULL;
    }
    return result;
}

// Before a channel opens
u8 btm_sec_l2cap_access_req(BD_ADDR address, u16 channel, u16 handle, u8 isOut, BtmSecurityCallback callback) {
    BtmDevice* device;
    BtmService* service;
    u8 security;
    u8 result;

    device = btm_find_dev(address);
    if (!device) {
        device = btm_sec_alloc_dev(address);
        if (!device) {
            BTM_LOG(WARNING, LogMsg_1(BTM_TRACE | BT_TRACE_WARNING,
                "Security Manager: l2cap_access_req PSM:%d no resources", channel));
            if (callback) {
                callback(address, NULL, BTM_NO_MEMORY);
            }
            return BTM_NO_MEMORY;
        }
    }
    device->handle = handle;
    service = FindFirst(channel);
    if (!service) {
        BTM_LOG(WARNING, LogMsg_1(BTM_TRACE | BT_TRACE_WARNING,
            "Security Manager: l2cap_access_req PSM:%d no application registerd", channel));
        if (callback) {
            callback(address, NULL, BTM_NOT_SUPPORTED);
        }
        return BTM_NOT_SUPPORTED;
    }
    if (!isOut || (isOut && !device->service)) {
        device->service = service;
    }
    security = service->flags;

    // With more than one service inside, each one checks later
    service = FindNext(service);
    if (service) {
        BTM_LOG(EVENT, LogMsg_1(BTM_TRACE | BT_TRACE_EVENT,
            "Security Manager: l2cap_access_req PSM:%d postponed for multiplexer", channel));
        if (callback) {
            callback(address, NULL, BTM_OK);
        }
        return BTM_OK;
    }
    device->callback = callback;
    device->data = NULL;
    device->security = security;
    device->isOut = isOut;
    BTM_LOG(EVENT, LogMsg_5(BTM_TRACE | BT_TRACE_EVENT,
        "Security Manager: l2cap_access_req PSM:%d Handle:%d State:%d Flags:0x%x Required:0x%x", channel, handle,
            device->state, device->flags, security));
    if (!isOut && security & IN_AUTHORIZE) {
        device->flags &= ~BTM_DEVICE_AUTHORIZED;
        BTM_LOG(EVENT, LogMsg_3(BTM_TRACE | BT_TRACE_EVENT, "Security Manager: trusted:0x%04x%04x Flags:0x%x",
            device->trusted[1], device->trusted[0], device->flags));
    }
    if (((result = Execute(device)) != BTM_STARTED) && callback) {
        callback(address, device->data, result);
        device->callback = NULL;
    }
    return result;
}

// Before a service that shares a channel opens
void btm_sec_mx_access_request(BD_ADDR address, u16 channel, u8 isOut, u32 protocol, u32 inner,
                               BtmSecurityCallback callback, void* data) {
    BtmDevice* device;
    BtmService* service;
    u8 result;

    device = btm_find_dev(address);
    if (!device) {
        device = btm_sec_alloc_dev(address);
        if (!device) {
            if (callback) {
                callback(address, data, BTM_NO_MEMORY);
            }
            return;
        }
    }
    service = FindInside(isOut, channel, protocol, inner);
    if (!service) {
        if (callback) {
            callback(address, data, BTM_NOT_SUPPORTED);
        }
        BTM_LOG(ERROR, LogMsg_3(BTM_TRACE | BT_TRACE_ERROR,
            "Security Manager: MX service not found PSM:%d Proto:%d SCN:%d", channel, protocol, inner));
        return;
    }
    device->service = service;
    device->security = service->flags;
    device->isOut = isOut;
    device->callback = callback;
    device->data = data;
    device->flags &= ~BTM_DEVICE_AUTHORIZED;
    if ((result = Execute(device)) != BTM_STARTED) {
        if (callback) {
            ClearChannel(device);
            callback(address, data, (u8)result);
            device->callback = NULL;
        }
    }
}

void btm_sec_conn_req(BD_ADDR address, DEV_CLASS deviceClass) {
    void* message;
    BtmDevice* device;

    if (gBtm.acceptsOnlyPaired) {
        device = btm_find_dev(address);
        if (!device || !(device->flags & BTM_DEVICE_HAS_KEY)) {
            BTM_LOG(EVENT, LogMsg_0(BTM_TRACE | BT_TRACE_EVENT,
                "Security Manager: connect request from not paired device"));
            if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
                btsnd_hcic_reject_conn(message, address, HCI_ERROR_REJECTED_DEVICE);
            }
            return;
        }
    }
    if (gBtm.connectFilter) {
        if (!gBtm.connectFilter(address, deviceClass)) {
            if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
                btsnd_hcic_reject_conn(message, address, HCI_ERROR_REJECTED_DEVICE);
            }
            return;
        }
    }
    memcpy(gBtm.connectAddress, address, BD_ADDR_LEN);
    memcpy(gBtm.connectClass, deviceClass, DEV_CLASS_LEN);
    l2c_link_hci_conn_req(address);
}

void btm_sec_init(u8 mode) {
    gBtm.securityMode = mode;
    memset(gBtm.pinAddress, 0xFF, BD_ADDR_LEN);
}

void btm_sec_dev_reset(void) {
    if (gBtm.securityMode != MODE_LINK) {
        return;
    }
    btsnd_hcic_write_auth_enable(TRUE);
    btsnd_hcic_write_encr_mode(ENCRYPTION_ONE_LINK);
}

void btm_sec_abort_access_req(BD_ADDR address) {
    BtmDevice* device = btm_find_dev(address);

    if (!device) {
        return;
    }
    if (gBtm.callbacks.onAbort) {
        gBtm.callbacks.onAbort(address, device->deviceClass, device->name);
    }
    if (device->state != STATE_AUTHORIZING && device->state != STATE_AUTHENTICATING) {
        return;
    }
    device->state = STATE_IDLE;
    ClearChannel(device);
    device->callback = NULL;
}

// A failure comes without the address: it is of the one that waits
void btm_sec_rmt_name_request_complete(u8* address, u8* name, u8 status) {
    BtmDevice* device;
    int i;

    if (address) {
        device = btm_find_dev(address);
    } else {
        device = gBtm.devices;
        for (i = 0; i < BTM_DEVICES; i++, device++) {
            if (!(device->flags & BTM_DEVICE_IN_USE)) {
                continue;
            }
            if (device->state == STATE_GETTING_NAME) {
                break;
            }
        }
        if (i == BTM_DEVICES) {
            device = NULL;
        }
    }
    BTM_LOG(EVENT, LogMsg_2(BTM_TRACE | BT_TRACE_EVENT, "Security Manager: rmt_name_complete status:%d State:%d",
        status, device ? device->state : 0));
    if (!device) {
        return;
    }
    if (status == HCI_OK) {
        memcpy(device->name, name, BTM_NAME_SIZE - 1);
        device->flags |= BTM_DEVICE_HAS_NAME;
        for (i = 0; i < BTM_CALLBACKS; i++) {
            if (gBtm.nameCallbacks[i]) {
                gBtm.nameCallbacks[i](address, device->deviceClass, device->name);
            }
        }
    }

    // The key waited for the name
    if (device->isKeyNotSent) {
        if (device->security & BOND && !device->isConnected) {
            return;
        }
        device->isKeyNotSent = FALSE;
        if (gBtm.callbacks.onKey) {
            gBtm.callbacks.onKey(device->address, device->deviceClass, device->name, device->key, device->keyType);
        }
        for (i = 0; i < BTM_CALLBACKS; i++) {
            if (gBtm.keyCallbacks[i]) {
                gBtm.keyCallbacks[i](device->address, device->deviceClass, device->name, device->key, device->keyType);
            }
        }
    }
    if (device->security & BOND && device->flags & BTM_DEVICE_AUTHENTICATED) {
        device->security &= ~(BOND | OUT_AUTHENTICATE);
        btsnd_hcic_disconnect(device->handle, HCI_ERROR_USER_ENDED);
        return;
    }
    if (device->state != STATE_GETTING_NAME) {
        return;
    }
    device->state = STATE_IDLE;
    if (status != HCI_OK) {
        if (device->callback) {
            END_REQUEST(device, device->address, BTM_FAILED);
        }
        return;
    }
    status = Execute(device);
    if (status != BTM_STARTED) {
        if (device->callback) {
            END_REQUEST(device, device->address, status);
        }
    }
}

void btm_sec_auth_complete(u16 handle, u8 status) {
    BtmDevice* device = btm_find_dev_by_handle(handle);

    BTM_LOG(EVENT, LogMsg_2(BTM_TRACE | BT_TRACE_EVENT, "Security Manager: auth_complete status:%d State:%d",
        status, device ? device->state : 0));
    RestoreMode();
    if (gBtm.hasPinTypeChanged) {
        gBtm.hasPinTypeChanged = FALSE;
        btsnd_hcic_write_pin_type(gBtm.config.isPinFixed);
    }
    if (device && device->security & BOND && !gBtm.hasBondConnected) {
        device->security &= ~(BOND | OUT_AUTHENTICATE);
        if (gBtm.bondReason != 0) {
            btm_sec_disconnect(handle, gBtm.bondReason);
        }
    }
    if (!device) {
        return;
    }
    if (device->state != STATE_AUTHENTICATING) {
        if (gBtm.callbacks.onEnd && status != HCI_OK) {
            gBtm.callbacks.onEnd(device->address, device->deviceClass, device->name, status);
        }
        return;
    }
    if (status == ERROR_NOT_ALLOWED && (device->flags & (BTM_DEVICE_AUTHENTICATED | BTM_DEVICE_ENCRYPTED)) ==
                                           (BTM_DEVICE_AUTHENTICATED | BTM_DEVICE_ENCRYPTED)) {
        status = HCI_OK;
    }
    if (gBtm.callbacks.onEnd) {
        gBtm.callbacks.onEnd(device->address, device->deviceClass, device->name, status);
    }
    device->state = STATE_IDLE;
    if (device->security & BOND) {
        device->security &= ~(BOND | OUT_AUTHENTICATE);
        btsnd_hcic_disconnect(device->handle, HCI_ERROR_USER_ENDED);
        return;
    }
    if (status != HCI_OK) {
        if (device->callback) {
            ClearChannel(device);
            END_REQUEST(device, device->address, BTM_FAILED);
        }
        btsnd_hcic_disconnect(device->handle, HCI_ERROR_AUTHENTICATION);
        return;
    }
    device->flags |= BTM_DEVICE_AUTHENTICATED;
    status = Execute(device);
    if (status != BTM_STARTED && device->callback) {
        ClearChannel(device);
        END_REQUEST(device, device->address, status);
    }
}

void btm_sec_mkey_comp_event(u16 handle, u8 status, u8 flag) {
    BtmDevice* device = btm_find_dev_by_handle(handle);
    BD_ADDR unknown = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

    BTM_LOG(EVENT, LogMsg_2(BTM_TRACE | BT_TRACE_EVENT, "Security Manager: mkey comp status:%d State:%d",
        status, device ? device->state : 0));
    if (gBtm.masterKeyCallback) {
        if (!device) {
            gBtm.masterKeyCallback(unknown, status, flag);
        } else {
            gBtm.masterKeyCallback(device->address, status, flag);
        }
    }
}

void btm_sec_encrypt_change(u16 handle, u8 status, u8 isOn) {
    BtmDevice* device = btm_find_dev_by_handle(handle);

    BTM_LOG(EVENT, LogMsg_2(BTM_TRACE | BT_TRACE_EVENT, "Security Manager: encrypt_change status:%d State:%d",
        status, device ? device->state : 0));
    if (!device) {
        return;
    }
    if (status == ERROR_COLLISION) {
        // The other side asked at the same time
        gBtm.collided = device;
        gBtm.collisionTimer.param = (u32)&OnCollisionTime;
        btu_start_timer(&gBtm.collisionTimer, BTU_TIMER_USER, 1);
        return;
    }
    if (status != HCI_OK) {
        if (device->callback) {
            END_REQUEST(device, device->address, BTM_FAILED);
        }
        return;
    }
    device->flags |= BTM_DEVICE_AUTHENTICATED | BTM_DEVICE_ENCRYPTED;
    if (device->state != STATE_ENCRYPTING) {
        return;
    }
    device->state = STATE_IDLE;
    status = Execute(device);
    if (status != BTM_STARTED && device->callback) {
        END_REQUEST(device, device->address, status);
    }
}

u8 btm_sec_is_bonding(u16 handle) {
    BtmDevice* device = btm_find_dev_by_handle(handle);

    if (device && device->security & BOND) {
        return TRUE;
    }
    return FALSE;
}

void btm_sec_connected(BD_ADDR address, u16 handle, u8 status, u8 isEncrypted) {
    BtmDevice* device = btm_find_dev(address);
    u8 result;
    int i;

    BTM_LOG(EVENT, LogMsg_3(BTM_TRACE | BT_TRACE_EVENT,
        "Security Manager: btm_sec_connected handle:%d status:%d enc_mode:%d", handle, status, isEncrypted));
    if (!device) {
        if (status == HCI_OK) {
            device = btm_sec_alloc_dev(address);
            if (!device) {
                return;
            }
        } else {
            return;
        }
    } else {
        device->time = gBtm.deviceCount++;
        device->isConnected = TRUE;
    }
    if (device->security & BOND) {
        RestoreMode();
        if (gBtm.hasPinTypeChanged) {
            gBtm.hasPinTypeChanged = FALSE;
            btsnd_hcic_write_pin_type(gBtm.config.isPinFixed);
        }
    }
    if (status != HCI_OK) {
        if (status == HCI_ERROR_AUTHENTICATION || status == HCI_ERROR_NO_KEY || status == HCI_ERROR_REJECTED_SECURITY ||
            status == HCI_ERROR_NO_PAIRING || status == HCI_ERROR_UNIT_KEY_USED || status == HCI_ERROR_NO_UNIT_KEY ||
            status == HCI_ERROR_ENCRYPTION_MODE || status == HCI_ERROR_REPEATED_ATTEMPTS ||
            status == ERROR_ANSWER_TIMEOUT || device->security & BOND) {
            device->security &= ~(BOND | OUT_AUTHENTICATE);
            device->flags &= ~BTM_DEVICE_HAS_KEY;
            if (gBtm.pinTimer.param) {
                btu_stop_timer(&gBtm.pinTimer);
                gBtm.pinTimer.param = 0;
                status = HCI_ERROR_REJECTED_SECURITY;
            }
            if (gBtm.reason == HCI_ERROR_REJECTED_SECURITY) {
                status = HCI_ERROR_REJECTED_SECURITY;
            }
            if (gBtm.callbacks.onEnd) {
                gBtm.callbacks.onEnd(device->address, device->deviceClass, device->name, status);
            }
        } else {
            if (device->callback) {
                ClearChannel(device);
                if (status == ERROR_LINK_TIMEOUT || status == HCI_ERROR_UNKNOWN || status == HCI_ERROR_PAGE_TIMEOUT) {
                    device->callback(device->address, device->data, BTM_TIMEOUT);
                } else {
                    device->callback(device->address, device->data, BTM_FAILED);
                }
            }
        }
        return;
    }

    // The link was only to make the key
    if (device->security & BOND && device->isKeyNotSent) {
        device->isKeyNotSent = FALSE;
        if (gBtm.callbacks.onKey) {
            gBtm.callbacks.onKey(device->address, device->deviceClass, device->name, device->key, device->keyType);
        }
        for (i = 0; i < BTM_CALLBACKS; i++) {
            if (gBtm.keyCallbacks[i]) {
                gBtm.keyCallbacks[i](device->address, device->deviceClass, device->name, device->key, device->keyType);
            }
        }
        if (gBtm.callbacks.onEnd) {
            gBtm.callbacks.onEnd(device->address, device->deviceClass, device->name, HCI_OK);
        }
        device->security &= ~(BOND | OUT_AUTHENTICATE);
        btsnd_hcic_disconnect(handle, HCI_ERROR_USER_ENDED);
        return;
    }
    device->handle = handle;
    device->flags &= ~(BTM_DEVICE_AUTHORIZED | BTM_DEVICE_AUTHENTICATED | BTM_DEVICE_ENCRYPTED);
    if (isEncrypted) {
        device->flags |= BTM_DEVICE_AUTHENTICATED | BTM_DEVICE_ENCRYPTED;
    }
    if (gBtm.securityMode == MODE_LINK) {
        device->flags |= BTM_DEVICE_AUTHENTICATED;
    }
    device->hasKeyChanged = FALSE;
    if (device->flags & BTM_DEVICE_HAS_NAME && !device->isOut) {
        return;
    }
    if ((result = Execute(device)) != BTM_STARTED) {
        if (device->callback) {
            ClearChannel(device);
            END_REQUEST(device, device->address, result);
        }
    }
}

u8 btm_sec_disconnect(u16 handle, u8 reason) {
    BtmDevice* device = btm_find_dev_by_handle(handle);
    u8 state;

    if (!device) {
        return BTM_BAD_VALUE;
    }
    if (device->security & BOND) {
        gBtm.bondReason = reason;
        return BTM_OK;
    }
    if (device->state == STATE_DISCONNECTING) {
        return BTM_STARTED;
    }
    state = device->state;
    device->state = STATE_DISCONNECTING;
    if (btsnd_hcic_disconnect(handle, reason)) {
        return BTM_STARTED;
    }
    device->state = state;
    return BTM_NO_MEMORY;
}

void btm_sec_disconnected(u16 handle, u8 reason) {
    BtmDevice* device = btm_find_dev_by_handle(handle);

    if (!device) {
        return;
    }
    if (device->security & BOND && gBtm.callbacks.onEnd) {
        if (reason == HCI_ERROR_REPEATED_ATTEMPTS) {
            gBtm.callbacks.onEnd(device->address, device->deviceClass, device->name, HCI_ERROR_REPEATED_ATTEMPTS);
        } else {
            gBtm.callbacks.onEnd(device->address, device->deviceClass, device->name, HCI_ERROR_AUTHENTICATION);
        }
    }
    if (gBtm.pinTimer.param && memcmp(gBtm.pinAddress, device->address, BD_ADDR_LEN) == 0) {
        btu_stop_timer(&gBtm.pinTimer);
        gBtm.pinTimer.param = 0;
        memset(gBtm.pinAddress, 0xFF, BD_ADDR_LEN);
        if (gBtm.callbacks.onEnd) {
            gBtm.callbacks.onEnd(device->address, device->deviceClass, device->name, HCI_ERROR_REJECTED_SECURITY);
        }
    }
    device->handle = HCI_NO_HANDLE;
    device->state = STATE_IDLE;
    device->flags &= ~(BTM_DEVICE_AUTHORIZED | BTM_DEVICE_AUTHENTICATED | BTM_DEVICE_ENCRYPTED);
    device->security &= ~(ALL_LEVELS | BOND);
    device->callback = NULL;
}

void btm_sec_link_key_notification(u8* address, u8* key, u8 type) {
    BtmDevice* device = btm_find_dev(address);
    int i;

    if (!device) {
        device = btm_sec_alloc_dev(address);
        if (!device) {
            return;
        }
    }
    BTM_LOG(EVENT, LogMsg_6(BTM_TRACE | BT_TRACE_EVENT,
        "btm_sec_link_key_notification()  BDA: %02x:%02x:%02x:%02x:%02x:%02x", address[0], address[1], address[2],
            address[3], address[4], address[5]));
    BTM_LOG(EVENT, LogMsg_1(BTM_TRACE | BT_TRACE_EVENT, "                                TYPE: %d", type));
    if (gBtm.controller.version.hci_version < 1) {
        device->keyType = KEY_TYPE_UNKNOWN;
    } else {
        device->keyType = type;
    }
    device->flags |= BTM_DEVICE_HAS_KEY;
    memcpy(device->key, key, sizeof(LINK_KEY));
    if (!(device->flags & BTM_DEVICE_HAS_NAME) || (device->security & BOND && !device->isConnected)) {
        device->isKeyNotSent = TRUE;
        return;
    }
    if (gBtm.callbacks.onKey) {
        gBtm.callbacks.onKey(address, device->deviceClass, device->name, key, device->keyType);
    }
    for (i = 0; i < BTM_CALLBACKS; i++) {
        if (gBtm.keyCallbacks[i]) {
            gBtm.keyCallbacks[i](address, device->deviceClass, device->name, key, device->keyType);
        }
    }
}

void btm_sec_link_key_request(u8* address) {
    BtmDevice* device = btm_find_dev(address);
    LINK_KEY key;

    BTM_LOG(EVENT, LogMsg_6(BTM_TRACE | BT_TRACE_EVENT,
        "btm_sec_link_key_request()  BDA: %02x:%02x:%02x:%02x:%02x:%02x", address[0], address[1], address[2],
            address[3], address[4], address[5]));
    if (device && device->flags & BTM_DEVICE_HAS_KEY) {
        btsnd_hcic_link_key_req_reply(address, device->key);
        return;
    }
    if (!device) {
        device = btm_sec_alloc_dev(address);
    }
    if (!(device->security & BOND) && gBtm.callbacks.onKeyRequest) {
        if (device) {
            if (!gBtm.callbacks.onKeyRequest(address, device->key)) {
                btsnd_hcic_link_key_req_reply(address, device->key);
                return;
            }
        } else if (!gBtm.callbacks.onKeyRequest(address, key)) {
            btsnd_hcic_link_key_req_reply(address, key);
            return;
        }
    }
    btsnd_hcic_link_key_neg_reply(address);
}

void btm_sec_pin_code_request_timeout(void) {
    Btm* btm = &gBtm;

    BTM_LOG(EVENT, LogMsg_0(BTM_TRACE | BT_TRACE_EVENT, "btm_sec_pin_code_request_timeout()"));
    btm->pinTimer.param = 0;
    memset(gBtm.pinAddress, 0xFF, BD_ADDR_LEN);
    btsnd_hcic_pin_code_neg_reply(btm->connectAddress);
}

void btm_sec_pin_code_request(u8* address) {
    BtmDevice* device;
    Btm* btm = &gBtm;
    u8 mustRefuse = FALSE;
    int i = 0;

    BTM_LOG(EVENT, LogMsg_6(BTM_TRACE | BT_TRACE_EVENT,
        "btm_sec_pin_code_request()  BDA: %02x:%02x:%02x:%02x:%02x:%02x", address[0], address[1], address[2],
            address[3], address[4], address[5]));
    if (!btm->isPairingOff && btm->config.isPinFixed == PIN_FIXED) {
        device = btm_find_dev(address);
        if (!device) {
            for (device = gBtm.devices; i < BTM_DEVICES; i++, device++) {
                if (!(device->flags & BTM_DEVICE_IN_USE)) {
                    break;
                }
            }
        }
        if (i >= BTM_DEVICES) {
            btsnd_hcic_pin_code_neg_reply(address);
        } else {
            btsnd_hcic_pin_code_req_reply(address, btm->config.pinSize, btm->config.pin);
        }
        return;
    }
    device = btm_find_dev(address);
    if (!device) {
        device = btm_sec_alloc_dev(address);
    }
    memcpy(gBtm.pinAddress, address, BD_ADDR_LEN);
    if (device) {
        if (memcmp(address, btm->connectAddress, BD_ADDR_LEN) == 0) {
            memcpy(device->deviceClass, btm->connectClass, DEV_CLASS_LEN);
        }
        if (device->security & BOND) {
            BTM_LOG(EVENT, LogMsg_0(BTM_TRACE | BT_TRACE_EVENT, "btm_sec_pin_code_request bonding sending reply"));
            btsnd_hcic_pin_code_req_reply(address, btm->pinSize, btm->pin);
            if (gBtm.hasModeChanged) {
                gBtm.hasModeChanged = FALSE;
                BTM_LOG(DEBUG, LogMsg_1(BTM_TRACE | BT_TRACE_DEBUG, "btm_sec_pin_code_request: Authen Enable -> %d",
                    gBtm.securityMode == MODE_LINK));
                btsnd_hcic_write_auth_enable(gBtm.securityMode == MODE_LINK);
            }
        } else {
            if (btm->isPairingOff || !btm->callbacks.onPin ||
                (!device->isOut && CLASS_MAJOR(device->deviceClass) == CLASS_PERIPHERAL &&
                 device->deviceClass[2] & CLASS_KEYBOARD)) {
                mustRefuse = TRUE;
            } else {
                memcpy(btm->connectAddress, address, BD_ADDR_LEN);
                memcpy(btm->connectClass, device->deviceClass, DEV_CLASS_LEN);
                btm->pinTimer.param = (u32)&btm_sec_pin_code_request_timeout;
                btu_start_timer(&btm->pinTimer, BTU_TIMER_USER, PIN_TIME);
                btm->callbacks.onPin(address, device->deviceClass, device->name);
            }
        }
    } else {
        mustRefuse = TRUE;
    }
    if (mustRefuse) {
        BTM_LOG(WARNING, LogMsg_3(BTM_TRACE | BT_TRACE_WARNING,
            "btm_sec_pin_code_request(): Pairing disabled:%d; PIN callback:%x, Dev Rec:%x!", btm->isPairingOff,
                (u32)btm->callbacks.onPin, (u32)device));
        btsnd_hcic_pin_code_neg_reply(address);
    }
}

void btm_sec_update_clock_offset(u16 handle, u16 clockOffset) {
    BtmDevice* device;
    BtmInquiryInfo* info;

    if ((device = btm_find_dev_by_handle(handle)) == NULL) {
        return;
    }
    device->clockOffset = clockOffset | BTM_CLOCK_IS_VALID;
    if ((info = BTM_InqDbRead(device->address)) == NULL) {
        return;
    }
    info->result.clockOffset = clockOffset | BTM_CLOCK_IS_VALID;
}

// Starts the first step that misses, and comes back here when it ends
static u8 Execute(BtmDevice* device) {
    L2cLink* link;

    BTM_LOG(EVENT, LogMsg_3(BTM_TRACE | BT_TRACE_EVENT, "btm_sec_execute_procedure: Required:0x%x Flags:0x%x State:%d",
        device->security, device->flags, device->state));
    if (device->state) {
        return BTM_STARTED;
    }
    if (device->handle == HCI_NO_HANDLE) {
        if ((link = l2cu_allocate_lcb(device->address)) == NULL) {
            L2C_LOG(WARNING, LogMsg_0(L2C_TRACE | BT_TRACE_WARNING, "L2CAP - no LCB for L2CA_conn_req"));
            return BTM_NO_MEMORY;
        }
        if (!l2cu_create_conn(link)) {
            return BTM_NO_MEMORY;
        }
        device->isOut = TRUE;
        return BTM_STARTED;
    }
    if (!(device->flags & BTM_DEVICE_HAS_NAME) && device->handle != HCI_NO_HANDLE) {
        BTM_LOG(EVENT, LogMsg_0(BTM_TRACE | BT_TRACE_EVENT, "Security Manager: Start get name"));
        if (StartName(device)) {
            return BTM_STARTED;
        }
        device->flags |= BTM_DEVICE_HAS_NAME;
    }
    if (!(device->flags & BTM_DEVICE_AUTHENTICATED) &&
        ((device->isOut && device->security & OUT_AUTHENTICATE) ||
         (!device->isOut && device->security & IN_AUTHENTICATE)) &&
        device->handle != HCI_NO_HANDLE) {
        BTM_LOG(EVENT, LogMsg_0(BTM_TRACE | BT_TRACE_EVENT, "Security Manager: Start authentication"));
        if (!StartAuthentication(device)) {
            return BTM_NO_MEMORY;
        }
        return BTM_STARTED;
    }
    if (!(device->flags & BTM_DEVICE_ENCRYPTED) &&
        ((device->isOut && device->security & OUT_ENCRYPT) || (!device->isOut && device->security & IN_ENCRYPT)) &&
        device->handle != HCI_NO_HANDLE) {
        BTM_LOG(EVENT, LogMsg_0(BTM_TRACE | BT_TRACE_EVENT, "Security Manager: Start encryption"));
        if (!StartEncryption(device)) {
            return BTM_NO_MEMORY;
        }
        return BTM_STARTED;
    }
    if (!(device->flags & BTM_DEVICE_AUTHORIZED) &&
        ((device->isOut && device->security & OUT_AUTHORIZE) || (!device->isOut && device->security & IN_AUTHORIZE))) {
        if (!TrustsAll(device->trusted) && device->service->id < MAX_SERVICE_ID &&
            !TRUSTS(device->trusted, device->service->id)) {
            BTM_LOG(EVENT, LogMsg_0(BTM_TRACE | BT_TRACE_EVENT, "Security Manager: Start authorization"));
            return StartAuthorization(device);
        }
    }
    device->security &= ~ALL_LEVELS;
    BTM_LOG(EVENT, LogMsg_2(BTM_TRACE | BT_TRACE_EVENT, "Security Manager: trusted:0x%04x%04x",
        device->trusted[1], device->trusted[0]));
    BTM_LOG(EVENT, LogMsg_0(BTM_TRACE | BT_TRACE_EVENT, "Security Manager: access granted"));
    return BTM_OK;
}

static u8 StartName(BtmDevice* device) {
    u8 state = device->state;

    device->state = STATE_GETTING_NAME;
    if (btm_initiate_rem_name(device->address, NULL, BTM_NAME_FOR_SECURITY, NAME_TIME, NULL) != BTM_STARTED) {
        device->state = state;
        return FALSE;
    }
    return TRUE;
}

static u8 StartAuthentication(BtmDevice* device) {
    device->state = STATE_AUTHENTICATING;
    return btsnd_hcic_auth_request(device->handle);
}

static u8 StartEncryption(BtmDevice* device) {
    if (!btsnd_hcic_set_conn_encrypt(device->handle, TRUE)) {
        return FALSE;
    }
    device->state = STATE_ENCRYPTING;
    return TRUE;
}

static u8 StartAuthorization(BtmDevice* device) {
    u8 result;
    u8* name = NULL;
    u8 id;

    if (device->flags & BTM_DEVICE_HAS_NAME || device->handle == HCI_NO_HANDLE) {
        if (!gBtm.callbacks.onAuthorize) {
            return BTM_NOT_SUPPORTED;
        }
        if (device->service) {
            if (device->isOut) {
                name = device->service->outName;
            } else {
                name = device->service->inName;
            }
            id = device->service->id;
        } else {
            id = 0;
        }
        device->state = STATE_AUTHORIZING;
        result = gBtm.callbacks.onAuthorize(device->address, device->deviceClass, device->name, name, id,
                                            device->isOut);
        if (result == BTM_OK) {
            device->flags |= BTM_DEVICE_AUTHORIZED;
            device->state = STATE_IDLE;
        }
        return result;
    }
    StartName(device);
    return BTM_STARTED;
}

static u8 TrustsAll(u32* trusted) {
    int i;

    for (i = 0; i < BTM_TRUST_WORDS; i++) {
        if (trusted[i] != TRUST_ALL) {
            return FALSE;
        }
    }
    return TRUE;
}

static BtmService* FindFirst(u16 channel) {
    BtmService* service = gBtm.services;
    int i;

    for (i = 0; i < BTM_SERVICES; i++, service++) {
        if (service->flags & BTM_DEVICE_IN_USE && service->service == channel) {
            return service;
        }
    }
    return NULL;
}

static BtmService* FindNext(BtmService* last) {
    BtmService* service = gBtm.services;
    u8 isAfter = FALSE;
    int i;

    for (i = 0; i < BTM_SERVICES; i++, service++) {
        if (service->flags & BTM_DEVICE_IN_USE && service->service == last->service) {
            if (!isAfter) {
                if (last == service) {
                    isAfter = TRUE;
                }
            } else {
                return service;
            }
        }
    }
    return NULL;
}

static BtmService* FindInside(u8 isOut, u16 channel, u32 protocol, u32 inner) {
    BtmService* service = gBtm.services;
    int i;

    for (i = 0; i < BTM_SERVICES; i++, service++) {
        if (service->flags & BTM_DEVICE_IN_USE && service->service == channel && service->protocol == protocol &&
            ((isOut && service->outChannel == inner) || (!isOut && service->inChannel == inner))) {
            return service;
        }
    }
    return NULL;
}

static void OnCollisionTime(BtTimer* timer) {
    u8 result;

    BTM_LOG(EVENT, LogMsg_0(BTM_TRACE | BT_TRACE_EVENT, "btm_sec_collision_timeout()"));
    gBtm.collisionTimer.param = 0;
    result = Execute(gBtm.collided);
    if (result == BTM_STARTED) {
        return;
    }
    if (gBtm.collided->callback) {
        ClearChannel(gBtm.collided);
        END_REQUEST(gBtm.collided, gBtm.collided->address, result);
    }
}

u32* btm_read_trusted_mask(BD_ADDR address) {
    BtmDevice* device = btm_find_dev(address);

    if (device) {
        return device->trusted;
    } else {
        return NULL;
    }
}

// The bond changes the mode of all links for a moment
static void RestoreMode(void) {
    if (!gBtm.hasModeChanged) {
        return;
    }
    gBtm.hasModeChanged = FALSE;
    BTM_LOG(DEBUG, LogMsg_1(BTM_TRACE | BT_TRACE_DEBUG, "btm_restore_mode: Authen Enable -> %d",
        gBtm.securityMode == MODE_LINK));
    btsnd_hcic_write_auth_enable(gBtm.securityMode == MODE_LINK);
}

static void ClearChannel(BtmDevice* device) {
    if (!device->isOut) {
        return;
    }
    if (!device->service) {
        return;
    }
    if (device->service->protocol != BTM_PROTOCOL_SERIAL) {
        return;
    }
    device->service->outChannel = 0;
}
