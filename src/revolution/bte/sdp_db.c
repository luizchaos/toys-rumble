#include "revolution/bte_sdp.h"

#include <string.h>

static u8 HasUuid(u8* data, u32 size, u8* uuid, u16 uuidSize, int depth);

// The next record with all the identifiers
SdpRecord* sdp_db_service_search(SdpRecord* record, SdpUuidList* uuids) {
    u16 i;
    u16 j;
    SdpAttribute* attribute;
    SdpRecord* end = &gSdp.database.records[gSdp.database.recordCount];

    if (!record) {
        record = &gSdp.database.records[0];
    } else {
        record++;
    }

    for (; record < end; record++) {
        for (j = 0; j < uuids->count; j++) {
            attribute = &record->attributes[0];
            for (i = 0; i < record->attributeCount; i++, attribute++) {
                if (attribute->type == SDP_UUID) {
                    if (sdpu_compare_uuid_arrays(attribute->value, attribute->size, &uuids->entries[j].value[0],
                                                 uuids->entries[j].size)) {
                        break;
                    }
                } else if (attribute->type == SDP_LIST) {
                    if (HasUuid(attribute->value, attribute->size, &uuids->entries[j].value[0],
                                uuids->entries[j].size, 0)) {
                        break;
                    }
                }
            }
            if (i == record->attributeCount) {
                break;
            }
        }
        if (j == uuids->count) {
            return record;
        }
    }
    return NULL;
}

static u8 HasUuid(u8* data, u32 size, u8* uuid, u16 uuidSize, int depth) {
    u8* end = data + size;
    u8 type;
    u32 itemSize;

    if (depth > 3) {
        return FALSE;
    }

    while (data < end) {
        type = *data++;
        data = sdpu_get_len_from_type(data, type, &itemSize);
        type = type >> 3;
        if (type == SDP_UUID) {
            if (sdpu_compare_uuid_arrays(data, itemSize, uuid, uuidSize)) {
                return TRUE;
            }
        } else if (type == SDP_LIST) {
            if (HasUuid(data, itemSize, uuid, uuidSize, depth + 1)) {
                return TRUE;
            }
        }
        data = data + itemSize;
    }
    return FALSE;
}

SdpRecord* sdp_db_find_record(u32 handle) {
    SdpRecord* record;
    SdpRecord* end = &gSdp.database.records[gSdp.database.recordCount];

    for (record = &gSdp.database.records[0]; record < end; record++) {
        if (record->handle == handle) {
            return record;
        }
    }
    return NULL;
}

SdpAttribute* sdp_db_find_attr_in_rec(SdpRecord* record, u16 first, u16 last) {
    SdpAttribute* attribute;
    u16 i;

    for (i = 0, attribute = &record->attributes[0]; i < record->attributeCount; i++, attribute++) {
        if ((attribute->id >= first) && (attribute->id <= last)) {
            return attribute;
        }
    }
    return NULL;
}

u32 SDP_CreateRecord(void) {
    u32 handle;
    u8 bytes[4];
    SdpDatabase* database = &gSdp.database;

    if (database->recordCount < SDP_RECORDS) {
        memset(&database->records[database->recordCount], 0, sizeof(SdpRecord));
        if (database->recordCount) {
            handle = database->records[database->recordCount - 1].handle + 1;
        } else {
            handle = 0x10000;
        }
        database->records[database->recordCount].handle = handle;
        database->recordCount++;

        bytes[0] = (u8)(handle >> 24);
        bytes[1] = (u8)(handle >> 16);
        bytes[2] = (u8)(handle >> 8);
        bytes[3] = (u8)handle;
        SDP_AddAttribute(handle, SDP_ATTRIBUTE_HANDLE, SDP_UINT, 4, bytes);
        return database->records[database->recordCount - 1].handle;
    }
    return 0;
}

// Handle 0: all
u8 SDP_DeleteRecord(u32 handle) {
    u16 i;
    u16 j;
    u16 k;
    SdpRecord* record = &gSdp.database.records[0];

    if (handle == 0 || gSdp.database.recordCount == 0) {
        gSdp.database.recordCount = 0;
        gSdp.database.deviceInfo = 0;
        gSdp.database.hasStackVersion = 0;
        return TRUE;
    }

    for (i = 0; i < gSdp.database.recordCount; i++, record++) {
        if (record->handle == handle) {
            for (j = i; j < gSdp.database.recordCount; j++, record++) {
                *record = *(record + 1);
                for (k = 0; k < record->attributeCount; k++) {
                    record->attributes[k].value -= sizeof(SdpRecord);
                }
            }
            gSdp.database.recordCount--;
            if (gSdp.database.deviceInfo == handle) {
                gSdp.database.deviceInfo = 0;
                gSdp.database.hasStackVersion = 0;
            }
            return TRUE;
        }
    }
    return FALSE;
}

// The attributes are in the order of their identifiers
u8 SDP_AddAttribute(u32 handle, u16 id, u8 type, u32 size, u8* value) {
    u16 i;
    u16 j;
    u16 k;
    SdpRecord* record = &gSdp.database.records[0];

    for (k = 0; k < gSdp.database.recordCount; k++, record++) {
        if (record->handle == handle) {
            SdpAttribute* attribute = &record->attributes[0];

            for (i = 0; i < record->attributeCount; i++, attribute++) {
                if (attribute->id == id) {
                    SDP_DeleteAttribute(handle, id);
                    break;
                }
                if (attribute->id > id) {
                    break;
                }
            }

            if (record->attributeCount == SDP_RECORD_ATTRIBUTES) {
                return FALSE;
            }

            if (i == record->attributeCount) {
                attribute = &record->attributes[record->attributeCount];
            } else {
                for (j = record->attributeCount; j > i; j--) {
                    record->attributes[j] = record->attributes[j - 1];
                }
            }
            record->attributeCount++;

            attribute->id = id;
            attribute->size = size;
            attribute->type = type;
            if (record->usedSize + size >= SDP_RECORD_DATA_SIZE) {
                SDP_LOG(WARNING,
                        LogMsg_2(SDP_TRACE | BT_TRACE_WARNING,
                                 "SDP_AddAttribute: attr_len:%d too long. truncate to (%d)", size,
                                     SDP_RECORD_DATA_SIZE - record->usedSize));
                size = SDP_RECORD_DATA_SIZE - record->usedSize;
                value[SDP_RECORD_DATA_SIZE - record->usedSize] = '\0';
                value[SDP_RECORD_DATA_SIZE - record->usedSize + 1] = '\0';
            }

            if ((size > 0) && (value != 0)) {
                memcpy(&record->data[record->usedSize], value, (size_t)size);
                attribute->value = &record->data[record->usedSize];
                record->usedSize += size;
            }

            if (handle == gSdp.database.deviceInfo && id == SDP_ATTRIBUTE_STACK_VERSION) {
                gSdp.database.hasStackVersion = TRUE;
            }
            return TRUE;
        }
    }
    return FALSE;
}

u8 SDP_AddUuidSequence(u32 handle, u16 id, u16 count, u16* uuids) {
    u16 i;
    u8 bytes[SDP_TEXT_SIZE * 2];
    u8* data = bytes;
    s32 maxSize = SDP_TEXT_SIZE - 3;

    for (i = 0; i < count; i++, uuids++) {
        BT_PUT8(data, SDP_DESCRIPTOR(SDP_UUID, SDP_SIZE_2));
        BT_PUT16_BE(data, *uuids);
        if ((data - bytes) > maxSize) {
            SDP_LOG(WARNING,
                    LogMsg_2(SDP_TRACE | BT_TRACE_WARNING, "SDP_AddUuidSequence - too long, add %d uuids of %d", i,
                             count));
            break;
        }
    }
    return SDP_AddAttribute(handle, id, SDP_LIST, (u32)(data - bytes), bytes);
}

u8 SDP_AddServiceClassIdList(u32 handle, u16 count, u16* classes) {
    u16 i;
    u8 bytes[SDP_TEXT_SIZE * 2];
    u8* data = bytes;

    for (i = 0; i < count; i++, classes++) {
        BT_PUT8(data, SDP_DESCRIPTOR(SDP_UUID, SDP_SIZE_2));
        BT_PUT16_BE(data, *classes);
    }
    return SDP_AddAttribute(handle, SDP_ATTRIBUTE_CLASSES, SDP_LIST, (u32)(data - bytes), bytes);
}

u8 SDP_DeleteAttribute(u32 handle, u16 id) {
    u16 i;
    u16 j;
    SdpRecord* record = &gSdp.database.records[0];
    u8* value;
    u32 size;

    for (i = 0; i < gSdp.database.recordCount; i++, record++) {
        if (record->handle == handle) {
            SdpAttribute* attribute = &record->attributes[0];

            SDP_LOG(API, LogMsg_2(SDP_TRACE | BT_TRACE_API, "Deleting attr_id 0x%04x for handle 0x%x", id, handle));
            for (i = 0; i < record->attributeCount; i++, attribute++) {
                if (attribute->id == id) {
                    value = attribute->value;
                    size = attribute->size;
                    if (size) {
                        for (j = 0; j < record->attributeCount; j++) {
                            if (record->attributes[j].value > value) {
                                record->attributes[j].value -= size;
                            }
                        }
                    }

                    record->attributeCount--;
                    for (j = i; j < record->attributeCount; j++, attribute++) {
                        *attribute = *(attribute + 1);
                    }

                    if (size) {
                        i = (u16)(record->usedSize - ((value + size) - &record->data[0]));
                        for (j = 0; j < i; j++, value++) {
                            *value = *(value + size);
                        }
                        record->usedSize -= size;
                    }
                    return TRUE;
                }
            }
        }
    }
    return FALSE;
}
