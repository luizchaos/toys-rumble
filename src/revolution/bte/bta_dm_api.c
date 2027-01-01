#include "revolution/bte_app.h"

#include <string.h>

// The functions of the applications: each one sends a message to the Bluetooth task

static const BtaApp sApp = {&bta_dm_sm_execute, NULL};
static const BtaApp sSearchApp = {&bta_dm_search_sm_execute, NULL};

tBTA_STATUS BTA_EnableBluetooth(tBTA_DM_SEC_CBACK* callback) {
    DmEnable* message;

    memset(&gDm, 0, sizeof(gDm));
    GKI_sched_lock();
    bta_sys_register(BTA_ID_DEVICE, &sApp);
    bta_sys_register(BTA_ID_SEARCH, &sSearchApp);
    GKI_sched_unlock();
    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        message->header.event = DM_EVENT_ENABLE;
        message->callback = callback;
        bta_sys_sendmsg(message);
        return BTA_SUCCESS;
    }
    return BTA_FAILURE;
}

void BTA_DisableBluetooth(void) {
    BT_HDR* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        message->event = DM_EVENT_DISABLE;
        bta_sys_sendmsg(message);
    }
}

u8 BTA_DmIsDeviceUp(void) {
    u8 isUp;

    GKI_sched_lock();
    isUp = BTM_IsDeviceUp();
    GKI_sched_unlock();
    return isUp;
}

void BTA_DmSetDeviceName(char* name) {
    DmSetName* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        message->header.event = DM_EVENT_SET_NAME;
        strncpy(message->name, name, DM_NAME_SIZE);
        bta_sys_sendmsg(message);
    }
}

void BTA_DmSetVisibility(u8 discoverable, u8 connectable) {
    DmSetVisibility* message;

    if ((message = GKI_getbuf(sizeof(DmMessage))) != NULL) {
        message->header.event = DM_EVENT_SET_VISIBILITY;
        message->discoverable = discoverable;
        message->connectable = connectable;
        bta_sys_sendmsg(message);
    }
}

void BTA_DmSearch(tBTA_DM_INQ* inquiry, tBTA_SERVICE_MASK services, tBTA_DM_SEARCH_CBACK* callback) {
    DmStartSearch* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        message->header.event = DM_EVENT_SEARCH;
        memcpy(&message->inquiry, inquiry, sizeof(message->inquiry));
        message->services = services;
        message->callback = callback;
        bta_sys_sendmsg(message);
    }
}

void BTA_DmSearchCancel(void) {
    BT_HDR* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        message->event = DM_EVENT_SEARCH_CANCEL;
        bta_sys_sendmsg(message);
    }
}

void BTA_DmPinReply(BD_ADDR address, u8 isAccepted, u8 size, u8* pin) {
    DmPinReply* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        message->header.event = DM_EVENT_PIN_REPLY;
        bdcpy(message->address, address);
        message->isAccepted = isAccepted;
        if (isAccepted) {
            message->size = size;
            memcpy(message->pin, pin, size);
        }
        bta_sys_sendmsg(message);
    }
}

tBTA_STATUS BTA_DmAddDevice(BD_ADDR address, LINK_KEY key, tBTA_SERVICE_MASK services, u8 isTrusted) {
    u8 isAdded;
    u32 trusted[BTM_TRUST_WORDS];
    u8 i = 0;
    u8 word = 0;

    memset(trusted, 0, sizeof(trusted));
    if (isTrusted) {
        // The layer below has other numbers for the services
        for (; services != 0 && i < DM_MAX_SERVICE; i++) {
            if (services & (1 << i)) {
                word = bta_service_id_to_btm_srv_id_lkup_tbl[i] / 32;
                trusted[word] |= 1 << (bta_service_id_to_btm_srv_id_lkup_tbl[i] - word * 32);
                services &= ~(1 << i);
            }
        }
    }
    GKI_sched_lock();
    isAdded = BTM_SecAddDevice(address, NULL, NULL, NULL, trusted, key);
    GKI_sched_unlock();
    if (isAdded) {
        return BTA_SUCCESS;
    } else {
        return BTA_FAILURE;
    }
}

tBTA_STATUS BTA_DmRemoveDevice(BD_ADDR address) {
    u8 isRemoved;

    GKI_sched_lock();
    isRemoved = BTM_SecDeleteDevice(address);
    GKI_sched_unlock();
    if (isRemoved) {
        return BTA_SUCCESS;
    } else {
        return BTA_FAILURE;
    }
}

void BTA_DmSendHciReset(void) {
    BT_HDR* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        message->event = DM_EVENT_RESET;
        bta_sys_sendmsg(message);
    }
}
