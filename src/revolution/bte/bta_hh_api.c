#include "revolution/bte_app.h"

#include <string.h>

// The functions of the applications: each one sends a message to the Bluetooth task

static void SendWrite(u8 handle, u8 type, u8 param, u16 value, u8 report, BT_HDR* data);

static const BtaApp sApp = {&bta_hh_hdl_event, &BTA_HhDisable};

void BTA_HhEnable(tBTA_SEC security, tBTA_HH_CBACK* callback) {
    HhEnable* message;

    GKI_sched_lock();
    bta_sys_register(BTA_ID_HID_HOST, &sApp);
    GKI_sched_unlock();
    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        memset(message, 0, sizeof(*message));
        message->header.event = HH_EVENT_ENABLE;
        message->callback = callback;
        message->security = security;
        bta_sys_sendmsg(message);
    }
}

void BTA_HhDisable(void) {
    BT_HDR* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        message->event = HH_EVENT_DISABLE;
        bta_sys_sendmsg(message);
    }
}

void BTA_HhClose(u8 handle) {
    BT_HDR* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        memset(message, 0, sizeof(*message));
        message->event = HH_EVENT_CLOSE;
        message->layer_specific = handle;
        bta_sys_sendmsg(message);
    }
}

void BTA_HhOpen(BD_ADDR address, tBTA_HH_PROTO_MODE mode, tBTA_SEC security) {
    HhOpen* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        memset(message, 0, sizeof(*message));
        message->header.event = HH_EVENT_OPEN;
        message->header.layer_specific = HH_NO_HANDLE;
        message->security = security;
        message->mode = mode;
        bdcpy(message->address, address);
        bta_sys_sendmsg(message);
    } else {
        BTA_LOG(ERROR, LogMsg_0(BTA_TRACE | BT_TRACE_ERROR, "No resource to send HID host Connect request."));
    }
}

static void SendWrite(u8 handle, u8 type, u8 param, u16 value, u8 report, BT_HDR* data) {
    HhWrite* message;
    u16 size = sizeof(*message);

    if ((message = GKI_getbuf(size)) != NULL) {
        memset(message, 0, sizeof(*message));
        message->header.event = HH_EVENT_WRITE;
        message->header.layer_specific = handle;
        message->type = type;
        message->value = value;
        message->param = param;
        message->data = data;
        message->report = report;
        bta_sys_sendmsg(message);
    }
}

void BTA_HhSendData(u8 handle, BT_HDR* data) {
    SendWrite(handle, HID_MESSAGE_DATA, 2, 0, 0, data);
}

void BTA_HhAddDev(BD_ADDR address, tBTA_HH_ATTR_MASK attributes, u8 subclass, u8 app, tBTA_HH_DEV_DESCR descriptor) {
    HhEdit* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        memset(message, 0, sizeof(*message));
        message->header.event = HH_EVENT_EDIT;
        message->action = BTA_HH_ADD_DEV_EVT;
        message->header.layer_specific = HH_NO_HANDLE;
        message->attributes = (u16)attributes;
        message->subclass = subclass;
        message->app = app;
        memcpy(&message->descriptor, &descriptor, sizeof(message->descriptor));
        bdcpy(message->address, address);
        bta_sys_sendmsg(message);
    }
}

void BTA_HhRemoveDev(u8 handle) {
    HhEdit* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        memset(message, 0, sizeof(*message));
        message->header.event = HH_EVENT_EDIT;
        message->action = BTA_HH_RMV_DEV_EVT;
        message->header.layer_specific = handle;
        bta_sys_sendmsg(message);
    }
}

void BTA_HhGetAclQueueInfo(void) {
    BT_HDR* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        memset(message, 0, sizeof(*message));
        message->event = HH_EVENT_QUEUE;
        bta_sys_sendmsg(message);
    }
}
