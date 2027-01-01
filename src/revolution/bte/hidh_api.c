#include "revolution/bte_hid.h"

#include <string.h>

enum {
    ATTRIBUTE_RELEASE = 0x200,
    ATTRIBUTE_PARSER_VERSION,
    ATTRIBUTE_SUBCLASS,
    ATTRIBUTE_COUNTRY,
    ATTRIBUTE_VIRTUAL_CABLE,
    ATTRIBUTE_RECONNECTS,
    ATTRIBUTE_DESCRIPTORS,
    ATTRIBUTE_DISABLES_SDP = 0x208,
    ATTRIBUTE_BATTERY,
    ATTRIBUTE_WAKES,
    ATTRIBUTE_TIMEOUT = 0x20C,
    ATTRIBUTE_IS_CONNECTABLE,
};

static void OnSearchEnd(u16 result);

HidHost gHidHost;

u8 HID_HostGetSDPRecord(BD_ADDR address, SdpSearch* search, u32 size, HidSearchCallback callback) {
    SdpUuid uuid;

    if (gHidHost.isSearching) {
        return HID_SEARCH_BUSY;
    }

    uuid.size = 2;
    uuid.value.uuid16 = SDP_CLASS_HID;
    gHidHost.search = search;
    SDP_InitDiscoveryDb(search, size, 1, &uuid, 0, NULL);
    if (SDP_ServiceSearchRequest(address, search, &OnSearchEnd)) {
        gHidHost.searchCallback = callback;
        gHidHost.isSearching = TRUE;
        return HID_OK;
    }
    return HID_NO_RESOURCES;
}

// A text that does not fit ends one character too late
void hidh_get_str_attr(SdpFoundRecord* record, u16 id, u16 maxSize, char* text) {
    SdpFoundAttribute* attribute;
    u16 size;

    if ((attribute = SDP_FindAttributeInRec(record, id)) != NULL) {
        if ((size = SDP_FOUND_SIZE(attribute)) < maxSize) {
            memcpy(text, attribute->value.bytes, size);
            text[size] = '\0';
        } else {
            memcpy(text, attribute->value.bytes, maxSize - 1);
            text[maxSize] = '\0';
        }
    } else {
        text[0] = '\0';
    }
}

static void OnSearchEnd(u16 result) {
    SdpSearch* search = gHidHost.search;
    SdpFoundRecord* record;
    SdpFoundAttribute* attribute;
    SdpFoundAttribute* descriptor;
    SdpFoundAttribute* type;
    SdpFoundAttribute* report;
    SdpUuid uuid;
    HidInfo* info = &gHidHost.info;
    u16 attributes = 0;

    uuid.size = 2;
    uuid.value.uuid16 = SDP_CLASS_HID;
    gHidHost.isSearching = FALSE;
    if (result != SDP_OK) {
        (*gHidHost.searchCallback)(result, 0, NULL);
        return;
    }

    if ((record = SDP_FindServiceUUIDInDb(search, &uuid, NULL)) == NULL) {
        (*gHidHost.searchCallback)(HID_SEARCH_NO_SERVICE, 0, NULL);
        return;
    }

    memset(&gHidHost.info, 0, sizeof(gHidHost.info));
    if ((attribute = SDP_FindAttributeInRec(record, ATTRIBUTE_DESCRIPTORS)) == NULL ||
        SDP_FOUND_TYPE(attribute) != SDP_LIST || (descriptor = attribute->value.list) == NULL ||
        SDP_FOUND_TYPE(descriptor) != SDP_LIST || (type = descriptor->value.list) == NULL ||
        (report = type->next) == NULL || SDP_FOUND_TYPE(report) != SDP_TEXT) {
        (*gHidHost.searchCallback)(HID_SEARCH_NO_DESCRIPTOR, 0, NULL);
        return;
    }
    if ((info->descriptor.size = SDP_FOUND_SIZE(report)) != 0) {
        info->descriptor.data = (u8*)&report->value;
    }

    if ((attribute = SDP_FindAttributeInRec(record, ATTRIBUTE_VIRTUAL_CABLE)) != NULL && attribute->value.as8) {
        attributes |= HID_HAS_VIRTUAL_CABLE;
    }
    if ((attribute = SDP_FindAttributeInRec(record, ATTRIBUTE_RECONNECTS)) != NULL && attribute->value.as8) {
        attributes |= HID_RECONNECTS;
    }
    if ((attribute = SDP_FindAttributeInRec(record, ATTRIBUTE_IS_CONNECTABLE)) != NULL && attribute->value.as8) {
        attributes |= HID_IS_CONNECTABLE;
    }
    if ((attribute = SDP_FindAttributeInRec(record, ATTRIBUTE_DISABLES_SDP)) != NULL && attribute->value.as8) {
        attributes |= HID_DISABLES_SDP;
    }
    if ((attribute = SDP_FindAttributeInRec(record, ATTRIBUTE_BATTERY)) != NULL && attribute->value.as8) {
        attributes |= HID_HAS_BATTERY;
    }
    if ((attribute = SDP_FindAttributeInRec(record, ATTRIBUTE_WAKES)) != NULL && attribute->value.as8) {
        attributes |= HID_WAKES;
    }

    hidh_get_str_attr(record, SDP_ATTRIBUTE_NAME, HID_NAME_SIZE, info->name);
    hidh_get_str_attr(record, SDP_ATTRIBUTE_DESCRIPTION, HID_NAME_SIZE, info->description);
    hidh_get_str_attr(record, SDP_ATTRIBUTE_PROVIDER, HID_NAME_SIZE, info->provider);
    if ((attribute = SDP_FindAttributeInRec(record, ATTRIBUTE_RELEASE)) != NULL) {
        info->release = attribute->value.as16;
    }
    if ((attribute = SDP_FindAttributeInRec(record, ATTRIBUTE_COUNTRY)) != NULL) {
        info->country = attribute->value.as8;
    }
    if ((attribute = SDP_FindAttributeInRec(record, ATTRIBUTE_SUBCLASS)) != NULL) {
        info->subclass = attribute->value.as8;
    }
    if ((attribute = SDP_FindAttributeInRec(record, ATTRIBUTE_PARSER_VERSION)) != NULL) {
        info->parserVersion = attribute->value.as16;
    }
    if ((attribute = SDP_FindAttributeInRec(record, ATTRIBUTE_TIMEOUT)) != NULL) {
        attributes |= HID_HAS_TIMEOUT;
        info->timeout = attribute->value.as16;
    }

    gHidHost.info.record = record;
    (*gHidHost.searchCallback)(SDP_OK, attributes, &gHidHost.info);
}

void HID_HostInit(void) {
    memset(&gHidHost, 0, sizeof(gHidHost));
    gHidHost.traceLevel = BT_LEVEL_NONE;
}

u8 HID_HostRegister(HidCallback callback) {
    u8 result;

    if (gHidHost.isRegistered) {
        return HID_ALREADY_REGISTERED;
    }
    if (callback == NULL) {
        return HID_BAD_ARGUMENT;
    }
    if ((result = hidh_conn_reg()) != HID_OK) {
        return result;
    }

    gHidHost.callback = callback;
    gHidHost.isRegistered = TRUE;
    return HID_OK;
}

u8 HID_HostDeregister(void) {
    u8 i;

    if (!gHidHost.isRegistered) {
        return HID_NOT_REGISTERED;
    }

    for (i = 0; i < HID_DEVICES; i++) {
        HID_HostRemoveDev(i);
    }
    hidh_conn_dereg();
    gHidHost.isRegistered = FALSE;
    return HID_OK;
}

u8 HID_HostAddDev(BD_ADDR address, u16 attributes, u8* device) {
    int i;

    if (!gHidHost.isRegistered) {
        return HID_NOT_REGISTERED;
    }

    for (i = 0; i < HID_DEVICES; i++) {
        if (memcmp(address, gHidHost.devices[i].address, BD_ADDR_LEN) == 0) {
            break;
        }
    }
    if (i == HID_DEVICES) {
        for (i = 0; i < HID_DEVICES; i++) {
            if (!gHidHost.devices[i].isUsed) {
                break;
            }
        }
    }
    if (i == HID_DEVICES) {
        return HID_NO_RESOURCES;
    }

    if (!gHidHost.devices[i].isUsed) {
        gHidHost.devices[i].isUsed = TRUE;
        memcpy(gHidHost.devices[i].address, address, BD_ADDR_LEN);
        gHidHost.devices[i].isConnected = FALSE;
        gHidHost.devices[i].tries = 0;
    }
    gHidHost.devices[i].attributes = attributes;
    *device = i;
    return HID_OK;
}

u8 HID_HostRemoveDev(u8 device) {
    if (!gHidHost.isRegistered) {
        return HID_NOT_REGISTERED;
    }
    if (device > HID_DEVICES || !gHidHost.devices[device].isUsed) {
        return HID_BAD_ARGUMENT;
    }

    HID_HostCloseDev(device);
    gHidHost.devices[device].isUsed = FALSE;
    gHidHost.devices[device].connection.state = HID_STATE_IDLE;
    gHidHost.devices[device].connection.control = gHidHost.devices[device].connection.interrupt = 0;
    return HID_OK;
}

u8 HID_HostOpenDev(u8 device) {
    if (!gHidHost.isRegistered) {
        return HID_NOT_REGISTERED;
    }
    if (device > HID_DEVICES || !gHidHost.devices[device].isUsed) {
        return HID_BAD_ARGUMENT;
    }
    if (gHidHost.devices[device].isConnected != FALSE) {
        return HID_ALREADY_CONNECTED;
    }

    gHidHost.devices[device].tries = 1;
    return hidh_conn_initiate(device);
}

u8 HID_HostWriteDev(u8 device, u8 type, u8 param, u16 value, u8 report, BT_HDR* message) {
    u8 result = HID_OK;

    if (!gHidHost.isRegistered) {
        HID_LOG(ERROR, LogMsg_0(HID_TRACE | BT_TRACE_ERROR, "HID_ERR_NOT_REGISTERED"));
        result = HID_NOT_REGISTERED;
    }
    if (device > HID_DEVICES || !gHidHost.devices[device].isUsed) {
        HID_LOG(ERROR, LogMsg_0(HID_TRACE | BT_TRACE_ERROR, "HID_ERR_INVALID_PARAM"));
        result = HID_BAD_ARGUMENT;
    }
    if (gHidHost.devices[device].isConnected != TRUE) {
        HID_LOG(ERROR, LogMsg_1(HID_TRACE | BT_TRACE_ERROR, "HID_ERR_NO_CONNECTION dev_handle %d", device));
        result = HID_NO_CONNECTION;
    }

    if (result != HID_OK) {
        if (message) {
            GKI_freebuf(message);
        }
    } else {
        result = hidh_conn_snd_data(device, type, param, value, report, message);
    }
    return result;
}

u8 HID_HostCloseDev(u8 device) {
    if (!gHidHost.isRegistered) {
        return HID_NOT_REGISTERED;
    }
    if (device > HID_DEVICES || !gHidHost.devices[device].isUsed) {
        return HID_BAD_ARGUMENT;
    }

    gHidHost.devices[device].tries = 1;
    btu_stop_timer(&gHidHost.devices[device].connection.timer);
    if (gHidHost.devices[device].isConnected != TRUE) {
        return HID_NO_CONNECTION;
    }

    gHidHost.devices[device].tries = 1;
    return hidh_conn_disconnect(device);
}

u8 HID_HostSetSecurityLevel(char* name, u8 level) {
    if (!BTM_SetSecurityLevel(FALSE, name, BTM_SERVICE_HID_SECURE, level, HID_SERVICE_CONTROL, BTM_PROTOCOL_HID, 1)) {
        HID_LOG(ERROR, LogMsg_0(HID_TRACE | BT_TRACE_ERROR, "Security Registration 1 failed"));
        return HID_NO_RESOURCES;
    }
    if (!BTM_SetSecurityLevel(TRUE, name, BTM_SERVICE_HID_SECURE, level, HID_SERVICE_CONTROL, BTM_PROTOCOL_HID, 1)) {
        HID_LOG(ERROR, LogMsg_0(HID_TRACE | BT_TRACE_ERROR, "Security Registration 2 failed"));
        return HID_NO_RESOURCES;
    }
    if (!BTM_SetSecurityLevel(FALSE, name, BTM_SERVICE_HID_OPEN, 0, HID_SERVICE_CONTROL, BTM_PROTOCOL_HID, 2)) {
        HID_LOG(ERROR, LogMsg_0(HID_TRACE | BT_TRACE_ERROR, "Security Registration 3 failed"));
        return HID_NO_RESOURCES;
    }
    if (!BTM_SetSecurityLevel(TRUE, name, BTM_SERVICE_HID_OPEN, 0, HID_SERVICE_CONTROL, BTM_PROTOCOL_HID, 2)) {
        HID_LOG(ERROR, LogMsg_0(HID_TRACE | BT_TRACE_ERROR, "Security Registration 4 failed"));
        return HID_NO_RESOURCES;
    }
    if (!BTM_SetSecurityLevel(TRUE, name, BTM_SERVICE_HID_INTERRUPT, 0, HID_SERVICE_INTERRUPT, BTM_PROTOCOL_HID, 0)) {
        HID_LOG(ERROR, LogMsg_0(HID_TRACE | BT_TRACE_ERROR, "Security Registration 5 failed"));
        return HID_NO_RESOURCES;
    }
    if (!BTM_SetSecurityLevel(FALSE, name, BTM_SERVICE_HID_INTERRUPT, 0, HID_SERVICE_INTERRUPT, BTM_PROTOCOL_HID, 0)) {
        HID_LOG(ERROR, LogMsg_0(HID_TRACE | BT_TRACE_ERROR, "Security Registration 6 failed"));
        return HID_NO_RESOURCES;
    }
    return HID_OK;
}
