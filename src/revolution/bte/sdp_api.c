#include "revolution/bte_sdp.h"

#include <string.h>

u8 SDP_InitDiscoveryDb(SdpSearch* search, u32 size, u16 uuidCount, SdpUuid* uuids, u16 attributeCount,
                       u16* attributes) {
    u16 i;

    if (search == NULL || size < sizeof(SdpSearch) || attributeCount > SDP_ATTRIBUTE_FILTERS ||
        uuidCount > SDP_UUID_FILTERS) {
        SDP_LOG(ERROR, LogMsg_4(SDP_TRACE | BT_TRACE_ERROR,
                                "SDP_InitDiscoveryDb Illegal param: p_db 0x%x, len %d, num_uuid %d, num_attr %d",
                                (u32)search, size, uuidCount, attributeCount));
        return FALSE;
    }

    memset(search, 0, (size_t)size);
    search->size = size - sizeof(SdpSearch);
    search->freeSize = search->size;
    search->firstRecord = NULL;
    search->freeData = (u8*)(search + 1);

    for (i = 0; i < uuidCount; i++) {
        search->uuids[i] = *uuids++;
    }
    search->uuidCount = uuidCount;

    for (i = 0; i < attributeCount; i++) {
        search->attributes[i] = *attributes++;
    }
    sdpu_sort_attr_list(attributeCount, search);
    search->attributeCount = attributeCount;
    return TRUE;
}

u8 SDP_ServiceSearchRequest(u8* address, SdpSearch* search, SdpCallback callback) {
    SdpConnection* connection;

    connection = sdp_conn_originate(address);
    if (!connection) {
        return FALSE;
    }

    connection->searchState = SDP_WAIT_CONNECTION;
    connection->search = search;
    connection->callback = callback;
    return TRUE;
}

// In one step: the records and their attributes
u8 SDP_ServiceSearchAttributeRequest(u8* address, SdpSearch* search, SdpCallback callback) {
    SdpConnection* connection;

    connection = sdp_conn_originate(address);
    if (!connection) {
        return FALSE;
    }

    connection->searchState = SDP_WAIT_CONNECTION;
    connection->search = search;
    connection->callback = callback;
    connection->isAttributeSearch = TRUE;
    return TRUE;
}

SdpFoundAttribute* SDP_FindAttributeInRec(SdpFoundRecord* record, u16 id) {
    SdpFoundAttribute* attribute;

    for (attribute = record->firstAttribute; attribute; attribute = attribute->next) {
        if (attribute->id == id) {
            return attribute;
        }
    }
    return NULL;
}

SdpFoundRecord* SDP_FindServiceInDb(SdpSearch* search, u16 service, SdpFoundRecord* after) {
    SdpFoundRecord* record;
    SdpFoundAttribute* attribute;
    SdpFoundAttribute* item;

    if (!after) {
        record = search->firstRecord;
    } else {
        record = after->next;
    }

    for (; record; record = record->next) {
        for (attribute = record->firstAttribute; attribute; attribute = attribute->next) {
            if ((attribute->id == SDP_ATTRIBUTE_CLASSES) && (SDP_FOUND_TYPE(attribute) == SDP_LIST)) {
                for (item = attribute->value.list; item; item = item->next) {
                    if ((SDP_FOUND_TYPE(item) == SDP_UUID) && (SDP_FOUND_SIZE(item) == 2) &&
                        (item->value.as16 == service)) {
                        return record;
                    }
                }
                break;
            } else if (attribute->id == SDP_ATTRIBUTE_SERVICE) {
                if ((SDP_FOUND_TYPE(attribute) == SDP_UUID) && (SDP_FOUND_SIZE(attribute) == 2) &&
                    (attribute->value.as16 == service)) {
                    return record;
                }
            }
        }
    }
    return NULL;
}

SdpFoundRecord* SDP_FindServiceUUIDInDb(SdpSearch* search, SdpUuid* uuid, SdpFoundRecord* after) {
    SdpFoundRecord* record;
    SdpFoundAttribute* attribute;
    SdpFoundAttribute* item;

    if (!after) {
        record = search->firstRecord;
    } else {
        record = after->next;
    }

    for (; record; record = record->next) {
        for (attribute = record->firstAttribute; attribute; attribute = attribute->next) {
            if ((attribute->id == SDP_ATTRIBUTE_CLASSES) && (SDP_FOUND_TYPE(attribute) == SDP_LIST)) {
                for (item = attribute->value.list; item; item = item->next) {
                    if (SDP_FOUND_TYPE(item) == SDP_UUID) {
                        if (sdpu_compare_uuid_with_attr(uuid, item)) {
                            return record;
                        }
                    }
                }
                break;
            } else if (attribute->id == SDP_ATTRIBUTE_SERVICE) {
                if (SDP_FOUND_TYPE(attribute) == SDP_UUID) {
                    if (sdpu_compare_uuid_with_attr(uuid, attribute)) {
                        return record;
                    }
                }
            }
        }
    }
    return NULL;
}

u16 SDP_SetLocalDiRecord(SdpDeviceInfo* info, u32* handle) {
    u16 result = SDP_OK;
    u32 record;
    u16 class = SDP_CLASS_DEVICE_INFO;
    u16 specification = 9;
    u8 bytes[2];
    u8* data;

    *handle = 0;
    if (info == NULL) {
        return SDP_BAD_ARGUMENT;
    }

    if (info->isPrimary == TRUE && gSdp.database.deviceInfo) {
        record = gSdp.database.deviceInfo;
    } else {
        if ((record = SDP_CreateRecord()) == 0) {
            return SDP_NO_RESOURCES;
        }
    }
    *handle = record;

    if (!SDP_AddServiceClassIdList(record, 1, &class)) {
        result = SDP_DEVICE_INFO_FAILED;
    }

    if (result == SDP_OK) {
        data = bytes;
        BT_PUT16_BE(data, specification);
        if (!SDP_AddAttribute(record, SDP_ATTRIBUTE_SPECIFICATION, SDP_UINT, sizeof(specification), bytes)) {
            result = SDP_DEVICE_INFO_FAILED;
        }
    }

    if (result == SDP_OK) {
        if (info->client[0] != '\0') {
            if (strlen(info->client) + 1 > SDP_TEXT_SIZE ||
                !SDP_AddAttribute(record, SDP_ATTRIBUTE_CLIENT, SDP_URL,
                                  (u32)(strlen(info->client) + 1), (u8*)info->client)) {
                result = SDP_DEVICE_INFO_FAILED;
            }
        }
    }

    if (result == SDP_OK) {
        if (info->description[0] != '\0') {
            if (strlen(info->description) + 1 > SDP_TEXT_SIZE ||
                !SDP_AddAttribute(record, SDP_ATTRIBUTE_DESCRIPTION, SDP_TEXT,
                                  (u32)(strlen(info->description) + 1), (u8*)info->description)) {
                result = SDP_DEVICE_INFO_FAILED;
            }
        }
    }

    if (result == SDP_OK) {
        if (info->documentation[0] != '\0') {
            if (strlen(info->documentation) + 1 > SDP_TEXT_SIZE ||
                !SDP_AddAttribute(record, SDP_ATTRIBUTE_DOCUMENTATION, SDP_URL,
                                  (u32)(strlen(info->documentation) + 1), (u8*)info->documentation)) {
                result = SDP_DEVICE_INFO_FAILED;
            }
        }
    }

    if (result == SDP_OK) {
        data = bytes;
        BT_PUT16_BE(data, info->vendor);
        if (!SDP_AddAttribute(record, SDP_ATTRIBUTE_VENDOR, SDP_UINT, sizeof(info->vendor), bytes)) {
            result = SDP_DEVICE_INFO_FAILED;
        }
    }

    if (result == SDP_OK) {
        data = bytes;
        BT_PUT16_BE(data, info->product);
        if (!SDP_AddAttribute(record, SDP_ATTRIBUTE_PRODUCT, SDP_UINT, sizeof(info->product), bytes)) {
            result = SDP_DEVICE_INFO_FAILED;
        }
    }

    if (result == SDP_OK) {
        data = bytes;
        BT_PUT16_BE(data, info->version);
        if (!SDP_AddAttribute(record, SDP_ATTRIBUTE_VERSION, SDP_UINT, sizeof(info->version), bytes)) {
            result = SDP_DEVICE_INFO_FAILED;
        }
    }

    if (result == SDP_OK) {
        if (!SDP_AddAttribute(record, SDP_ATTRIBUTE_IS_PRIMARY, SDP_BOOL, 1, &info->isPrimary)) {
            result = SDP_DEVICE_INFO_FAILED;
        }
    }

    if (result == SDP_OK) {
        data = bytes;
        BT_PUT16_BE(data, info->vendorSource);
        if (!SDP_AddAttribute(record, SDP_ATTRIBUTE_VENDOR_SOURCE, SDP_UINT, sizeof(info->vendorSource), bytes)) {
            result = SDP_DEVICE_INFO_FAILED;
        }
    }

    if (result != SDP_OK) {
        SDP_DeleteRecord(record);
    } else if (info->isPrimary == TRUE) {
        gSdp.database.deviceInfo = record;
    }
    return result;
}

u16 SDP_GetLocalDiRecord(SdpLocalDeviceInfo* info, u32* handle) {
    u16 result = SDP_NO_DEVICE_INFO;
    SdpRecord* record;
    SdpAttribute* attribute;
    u8* data;
    s32 size;

    if (*handle == 0) {
        *handle = gSdp.database.deviceInfo;
    }

    if ((record = sdp_db_find_record(*handle)) != NULL) {
        memset(info, 0, sizeof(SdpDeviceInfo));
        result = SDP_OK;

        if ((attribute = sdp_db_find_attr_in_rec(record, SDP_ATTRIBUTE_SPECIFICATION,
                                                 SDP_ATTRIBUTE_SPECIFICATION)) != NULL) {
            data = attribute->value;
            BT_GET16_BE(data, info->specification);
        }

        if ((attribute = sdp_db_find_attr_in_rec(record, SDP_ATTRIBUTE_VENDOR, SDP_ATTRIBUTE_VENDOR)) != NULL) {
            data = attribute->value;
            BT_GET16_BE(data, info->info.vendor);
        }

        if ((attribute = sdp_db_find_attr_in_rec(record, SDP_ATTRIBUTE_PRODUCT, SDP_ATTRIBUTE_PRODUCT)) != NULL) {
            data = attribute->value;
            BT_GET16_BE(data, info->info.product);
        }

        if ((attribute = sdp_db_find_attr_in_rec(record, SDP_ATTRIBUTE_VERSION, SDP_ATTRIBUTE_VERSION)) != NULL) {
            data = attribute->value;
            BT_GET16_BE(data, info->info.version);
        }

        if ((attribute = sdp_db_find_attr_in_rec(record, SDP_ATTRIBUTE_VENDOR_SOURCE,
                                                 SDP_ATTRIBUTE_VENDOR_SOURCE)) != NULL) {
            data = attribute->value;
            BT_GET16_BE(data, info->info.vendorSource);
        }

        if ((attribute = sdp_db_find_attr_in_rec(record, SDP_ATTRIBUTE_IS_PRIMARY, SDP_ATTRIBUTE_IS_PRIMARY)) != NULL) {
            info->info.isPrimary = *attribute->value;
        }

        if ((attribute = sdp_db_find_attr_in_rec(record, SDP_ATTRIBUTE_CLIENT, SDP_ATTRIBUTE_CLIENT)) != NULL) {
            size = (s32)((attribute->size < SDP_TEXT_SIZE) ? attribute->size : SDP_TEXT_SIZE);
            data = attribute->value;
            BT_GET_ARRAY(data, info->info.client, size);
        }

        if ((attribute = sdp_db_find_attr_in_rec(record, SDP_ATTRIBUTE_DESCRIPTION,
                                                 SDP_ATTRIBUTE_DESCRIPTION)) != NULL) {
            size = (s32)((attribute->size < SDP_TEXT_SIZE) ? attribute->size : SDP_TEXT_SIZE);
            data = attribute->value;
            BT_GET_ARRAY(data, info->info.description, size);
        }

        if ((attribute = sdp_db_find_attr_in_rec(record, SDP_ATTRIBUTE_DOCUMENTATION,
                                                 SDP_ATTRIBUTE_DOCUMENTATION)) != NULL) {
            size = (s32)((attribute->size < SDP_TEXT_SIZE) ? attribute->size : SDP_TEXT_SIZE);
            data = attribute->value;
            BT_GET_ARRAY(data, info->info.documentation, size);
        }
    } else {
        *handle = 0;
    }
    return result;
}

u8 SDP_SetTraceLevel(u8 level) {
    if (level != 0xFF) {
        gSdp.traceLevel = level;
    }
    return gSdp.traceLevel;
}
