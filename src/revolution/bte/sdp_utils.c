#include "revolution/bte_sdp.h"

#include <string.h>

// The short identifiers go in its first 4 bytes
static const u8 sBaseUuid[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00,
                               0x80, 0x00, 0x00, 0x80, 0x5F, 0x9B, 0x34, 0xFB};

SdpConnection* sdpu_find_ccb_by_cid(u16 channel) {
    u16 i;
    SdpConnection* connection;

    for (i = 0, connection = gSdp.connections; i < SDP_CONNECTIONS; i++, connection++) {
        if ((connection->state != SDP_STATE_IDLE) && (connection->channel == channel)) {
            return connection;
        }
    }
    return NULL;
}

SdpConnection* sdpu_allocate_ccb(void) {
    u16 i;
    SdpConnection* connection;

    for (i = 0, connection = gSdp.connections; i < SDP_CONNECTIONS; i++, connection++) {
        if (connection->state == SDP_STATE_IDLE) {
            memset(connection, 0, sizeof(SdpConnection));
            connection->timer.param = (u32)connection;
            return connection;
        }
    }
    return NULL;
}

void sdpu_release_ccb(SdpConnection* connection) {
    btu_stop_timer(&connection->timer);
    connection->state = SDP_STATE_IDLE;
}

// No identifiers: all of them
u8* sdpu_build_attrib_seq(u8* data, u16* ids, u16 count) {
    u16 i;

    if (ids) {
        i = count * 3;
    } else {
        i = 5;
    }

    if (i > 255) {
        BT_PUT8(data, SDP_DESCRIPTOR(SDP_LIST, SDP_SIZE_IN_U16));
        BT_PUT16_BE(data, i);
    } else {
        BT_PUT8(data, SDP_DESCRIPTOR(SDP_LIST, SDP_SIZE_IN_U8));
        BT_PUT8(data, i);
    }

    if (ids == NULL) {
        BT_PUT8(data, SDP_DESCRIPTOR(SDP_UINT, SDP_SIZE_4));
        BT_PUT16_BE(data, 0);
        BT_PUT16_BE(data, 0xFFFF);
    } else {
        for (i = 0; i < count; i++, ids++) {
            BT_PUT8(data, SDP_DESCRIPTOR(SDP_UINT, SDP_SIZE_2));
            BT_PUT16_BE(data, *ids);
        }
    }
    return data;
}

u8* sdpu_build_attrib_entry(u8* data, SdpAttribute* attribute) {
    BT_PUT8(data, SDP_DESCRIPTOR(SDP_UINT, SDP_SIZE_2));
    BT_PUT16_BE(data, attribute->id);

    switch (attribute->type) {
    case SDP_TEXT:
    case SDP_LIST:
    case SDP_CHOICE:
    case SDP_URL:
        BT_PUT8(data, SDP_DESCRIPTOR(attribute->type, SDP_SIZE_IN_U8));
        BT_PUT8(data, attribute->size);
        BT_PUT_ARRAY(data, attribute->value, (int)attribute->size);
        return data;
    }

    switch (attribute->size) {
    case 1:
        BT_PUT8(data, SDP_DESCRIPTOR(attribute->type, SDP_SIZE_1));
        break;
    case 2:
        BT_PUT8(data, SDP_DESCRIPTOR(attribute->type, SDP_SIZE_2));
        break;
    case 4:
        BT_PUT8(data, SDP_DESCRIPTOR(attribute->type, SDP_SIZE_4));
        break;
    case 8:
        BT_PUT8(data, SDP_DESCRIPTOR(attribute->type, SDP_SIZE_8));
        break;
    case 16:
        BT_PUT8(data, SDP_DESCRIPTOR(attribute->type, SDP_SIZE_16));
        break;
    default:
        BT_PUT8(data, SDP_DESCRIPTOR(attribute->type, SDP_SIZE_IN_U8));
        BT_PUT8(data, attribute->size);
        break;
    }
    BT_PUT_ARRAY(data, attribute->value, (int)attribute->size);
    return data;
}

void sdpu_build_n_send_error(SdpConnection* connection, u16 transaction, u16 error, char* text) {
    u8* data;
    u8* start;
    u8* sizeData;
    u16 size;
    BT_HDR* message;

    SDP_LOG(WARNING,
            LogMsg_2(SDP_TRACE | BT_TRACE_WARNING, "SDP - sdpu_build_n_send_error  code: 0x%x  CID: 0x%x", error,
                     connection->channel));
    if ((message = (BT_HDR*)GKI_getpoolbuf(SDP_POOL)) == NULL) {
        SDP_LOG(ERROR, LogMsg_0(SDP_TRACE | BT_TRACE_ERROR, "SDP - no buf for err msg"));
        return;
    }

    message->offset = L2C_OFFSET;
    data = start = (u8*)(message + 1) + L2C_OFFSET;
    BT_PUT8(data, SDP_MESSAGE_ERROR);
    BT_PUT16_BE(data, transaction);
    sizeData = data;
    data += 2;
    BT_PUT16_BE(data, error);
    if (text) {
        BT_PUT_ARRAY(data, text, (int)strlen(text));
    }

    size = data - sizeData - 2;
    BT_PUT16_BE(sizeData, size);
    message->len = data - start;
    L2CA_DataWrite(connection->channel, message);
}

u8* sdpu_extract_uid_seq(u8* data, u16 size, SdpUuidList* list) {
    u8* end;
    u8 descriptor;
    u8 type;
    u8 sizeType;
    u32 listSize;
    u32 uuidSize;

    list->count = 0;
    BT_GET8(data, descriptor);
    type = descriptor >> 3;
    sizeType = descriptor & 7;
    if (type != SDP_LIST) {
        return NULL;
    }

    switch (sizeType) {
    case SDP_SIZE_2:
        listSize = 2;
        break;
    case SDP_SIZE_4:
        listSize = 4;
        break;
    case SDP_SIZE_16:
        listSize = 16;
        break;
    case SDP_SIZE_IN_U8:
        BT_GET8(data, listSize);
        break;
    case SDP_SIZE_IN_U16:
        BT_GET16_BE(data, listSize);
        break;
    case SDP_SIZE_IN_U32:
        BT_GET32_BE(data, listSize);
        break;
    default:
        return NULL;
    }

    if (listSize >= size) {
        return NULL;
    }

    end = data + listSize;
    while (data < end) {
        BT_GET8(data, descriptor);
        type = descriptor >> 3;
        sizeType = descriptor & 7;
        if (type != SDP_UUID) {
            return NULL;
        }

        switch (sizeType) {
        case SDP_SIZE_2:
            uuidSize = 2;
            break;
        case SDP_SIZE_4:
            uuidSize = 4;
            break;
        case SDP_SIZE_16:
            uuidSize = 16;
            break;
        case SDP_SIZE_IN_U8:
            BT_GET8(data, uuidSize);
            break;
        case SDP_SIZE_IN_U16:
            BT_GET16_BE(data, uuidSize);
            break;
        case SDP_SIZE_IN_U32:
            BT_GET32_BE(data, uuidSize);
            break;
        default:
            return NULL;
        }

        if ((uuidSize == 2) || (uuidSize == 4) || (uuidSize == 16)) {
            list->entries[list->count].size = (u16)uuidSize;
            BT_GET_ARRAY(data, list->entries[list->count].value, (int)uuidSize);
            list->count++;
        } else {
            return NULL;
        }

        if (list->count >= SDP_LIST_COUNT) {
            return NULL;
        }
    }

    if (data != end) {
        return NULL;
    }
    return data;
}

u8* sdpu_extract_attr_seq(u8* data, u16 size, SdpRangeList* list) {
    u8* end;
    u8 descriptor;
    u8 type;
    u8 sizeType;
    u32 listSize;
    u32 idSize;

    list->count = 0;
    BT_GET8(data, descriptor);
    type = descriptor >> 3;
    sizeType = descriptor & 7;
    if (type != SDP_LIST) {
        return data;
    }

    switch (sizeType) {
    case SDP_SIZE_IN_U8:
        BT_GET8(data, listSize);
        break;
    case SDP_SIZE_IN_U16:
        BT_GET16_BE(data, listSize);
        break;
    case SDP_SIZE_IN_U32:
        BT_GET32_BE(data, listSize);
        break;
    default:
        return data;
    }

    if (listSize > size) {
        return data;
    }

    end = data + listSize;
    while (data < end) {
        BT_GET8(data, descriptor);
        type = descriptor >> 3;
        sizeType = descriptor & 7;
        if (type != SDP_UINT) {
            return data;
        }

        switch (sizeType) {
        case SDP_SIZE_2:
            idSize = 2;
            break;
        case SDP_SIZE_4:
            idSize = 4;
            break;
        case SDP_SIZE_IN_U8:
            BT_GET8(data, idSize);
            break;
        case SDP_SIZE_IN_U16:
            BT_GET16_BE(data, idSize);
            break;
        case SDP_SIZE_IN_U32:
            BT_GET32_BE(data, idSize);
            break;
        default:
            return NULL;
        }

        if (idSize == 2) {
            BT_GET16_BE(data, list->entries[list->count].first);
            list->entries[list->count].last = list->entries[list->count].first;
        } else if (idSize == 4) {
            BT_GET16_BE(data, list->entries[list->count].first);
            BT_GET16_BE(data, list->entries[list->count].last);
        } else {
            return NULL;
        }

        if (++list->count >= SDP_LIST_COUNT) {
            return NULL;
        }
    }
    return data;
}

u8* sdpu_get_len_from_type(u8* data, u8 descriptor, u32* size) {
    u8 size8;
    u16 size16;
    u32 size32;

    switch (descriptor & 7) {
    case SDP_SIZE_1:
        *size = 1;
        break;
    case SDP_SIZE_2:
        *size = 2;
        break;
    case SDP_SIZE_4:
        *size = 4;
        break;
    case SDP_SIZE_8:
        *size = 8;
        break;
    case SDP_SIZE_16:
        *size = 16;
        break;
    case SDP_SIZE_IN_U8:
        BT_GET8(data, size8);
        *size = size8;
        break;
    case SDP_SIZE_IN_U16:
        BT_GET16_BE(data, size16);
        *size = size16;
        break;
    case SDP_SIZE_IN_U32:
        BT_GET32_BE(data, size32);
        *size = (u16)size32;
        break;
    }
    return data;
}

u8 sdpu_is_base_uuid(u8* uuid) {
    u16 i;

    for (i = 4; i < SDP_UUID_SIZE; i++) {
        if (uuid[i] != sBaseUuid[i]) {
            return FALSE;
        }
    }
    return TRUE;
}

u8 sdpu_compare_uuid_arrays(u8* a, u32 sizeA, u8* b, u16 sizeB) {
    u8 fullA[SDP_UUID_SIZE];
    u8 fullB[SDP_UUID_SIZE];

    if (sizeA == sizeB) {
        if (sizeA == 2) {
            return (a[0] == b[0]) && (a[1] == b[1]);
        }
        if (sizeA == 4) {
            return (a[0] == b[0]) && (a[1] == b[1]) && (a[2] == b[2]) && (a[3] == b[3]);
        }
        return memcmp(a, b, (size_t)sizeA) == 0;
    } else if (sizeA > sizeB) {
        if (sizeA == 4) {
            return (a[0] == 0) && (a[1] == 0) && (a[2] == b[0]) && (a[3] == b[1]);
        }

        memcpy(fullA, a, SDP_UUID_SIZE);
        memcpy(fullB, sBaseUuid, SDP_UUID_SIZE);
        if (sizeB == 4) {
            memcpy(fullB, b, sizeB);
        } else {
            memcpy(fullB + 2, b, sizeB);
        }
        return memcmp(fullA, fullB, SDP_UUID_SIZE) == 0;
    } else {
        if (sizeB == 4) {
            return (b[0] == 0) && (b[1] == 0) && (b[2] == a[0]) && (b[3] == a[1]);
        }

        memcpy(fullB, b, SDP_UUID_SIZE);
        memcpy(fullA, sBaseUuid, SDP_UUID_SIZE);
        if (sizeA == 4) {
            memcpy(fullA, a, (size_t)sizeA);
        } else {
            memcpy(fullA + 2, a, (size_t)sizeA);
        }
        return memcmp(fullA, fullB, SDP_UUID_SIZE) == 0;
    }
}

u8 sdpu_compare_uuid_with_attr(SdpUuid* uuid, SdpFoundAttribute* attribute) {
    u16 size = SDP_FOUND_SIZE(attribute);

    if (uuid->size != size) {
        return FALSE;
    }

    if (uuid->size == 2) {
        return uuid->value.uuid16 == attribute->value.as16;
    } else if (uuid->size == 4) {
        return uuid->value.uuid32 == attribute->value.as32;
    } else {
        return memcmp(uuid->value.bytes, attribute->value.bytes, SDP_UUID_SIZE) == 0;
    }
}

void sdpu_sort_attr_list(u16 count, SdpSearch* search) {
    u16 i;
    u16 temp;

    if (count > 1) {
        for (i = 0; i < count - 1; i++) {
            if (search->attributes[i] > search->attributes[i + 1]) {
                temp = search->attributes[i];
                search->attributes[i] = search->attributes[i + 1];
                search->attributes[i + 1] = temp;
                i = (u16)-1;
            }
        }
    }
}
