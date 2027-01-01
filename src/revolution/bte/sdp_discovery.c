#include "revolution/bte_sdp.h"

#include <string.h>

#define MAX_DEPTH 5
#define IS_IN_MORE_PROTOCOLS 0x80 // In the depth

static u8* PutUuids(u8* data, u16 count, SdpUuid* uuids);
static void SendSearch(SdpConnection* connection, u8 size, u8* continuation);
static void OnHandles(SdpConnection* connection, u8* answer, u16 answerSize);
static void OnAttributes(SdpConnection* connection, u8* answer, u16 answerSize);
static void OnSearchAttributes(SdpConnection* connection, u8* answer, u16 answerSize);
static u8* SaveRecord(SdpConnection* connection, u8* data, u8* dataEnd);
static SdpFoundRecord* AddRecord(SdpSearch* search, BD_ADDR address);
static u8* AddAttribute(u8* data, SdpSearch* search, SdpFoundRecord* record, u16 id, SdpFoundAttribute* parent,
                        u8 depth);

static u8* PutUuids(u8* data, u16 count, SdpUuid* uuids) {
    u16 i;
    u8* sizeData;

    BT_PUT8(data, SDP_DESCRIPTOR(SDP_LIST, SDP_SIZE_IN_U8));
    sizeData = data;
    data += 1;
    for (i = 0; i < count; i++, uuids++) {
        if (uuids->size == 2) {
            BT_PUT8(data, SDP_DESCRIPTOR(SDP_UUID, SDP_SIZE_2));
            BT_PUT16_BE(data, uuids->value.uuid16);
        } else if (uuids->size == 4) {
            BT_PUT8(data, SDP_DESCRIPTOR(SDP_UUID, SDP_SIZE_4));
            BT_PUT32_BE(data, uuids->value.uuid32);
        } else {
            BT_PUT8(data, SDP_DESCRIPTOR(SDP_UUID, SDP_SIZE_16));
            BT_PUT_ARRAY(data, uuids->value.bytes, uuids->size);
        }
    }

    i = (u16)(data - sizeData - 1);
    BT_PUT8(sizeData, i);
    return data;
}

static void SendSearch(SdpConnection* connection, u8 continuationSize, u8* continuation) {
    u8* data;
    u8* start;
    u8* sizeData;
    BT_HDR* message;
    u16 size;

    if ((message = (BT_HDR*)GKI_getpoolbuf(SDP_POOL)) == NULL) {
        sdp_disconnect(connection, SDP_NO_RESOURCES);
        return;
    }

    message->offset = L2C_OFFSET;
    data = start = (u8*)(message + 1) + L2C_OFFSET;
    BT_PUT8(data, SDP_MESSAGE_SEARCH);
    BT_PUT16_BE(data, connection->transaction);
    connection->transaction++;
    sizeData = data;
    data += 2;
    data = PutUuids(data, connection->search->uuidCount, connection->search->uuids);
    BT_PUT16_BE(data, gSdp.maxRecords);
    BT_PUT8(data, continuationSize);
    if (continuationSize && continuation) {
        memcpy(data, continuation, continuationSize);
        data += continuationSize;
    }

    size = (u16)(data - sizeData - 2);
    BT_PUT16_BE(sizeData, size);
    connection->searchState = SDP_WAIT_HANDLES;
    message->len = (u16)(data - start);
    L2CA_DataWrite(connection->channel, message);
    btu_start_timer(&connection->timer, BTU_TIMER_SDP, SDP_TIMEOUT);
}

void sdp_disc_connected(SdpConnection* connection) {
    if (connection->isAttributeSearch) {
        connection->searchState = SDP_WAIT_SEARCH_ATTRIBUTES;
        OnSearchAttributes(connection, NULL, 0);
    } else {
        connection->handleCount = 0;
        SendSearch(connection, 0, NULL);
    }
}

void sdp_disc_server_rsp(SdpConnection* connection, BT_HDR* message) {
    u8* data;
    u8 type;
    u8 isUnexpected = TRUE;

    btu_stop_timer(&connection->timer);
    data = BT_DATA(message);
    BT_GET8(data, type);
    message->len--;

    switch (type) {
    case SDP_MESSAGE_SEARCH_ANSWER:
        if (connection->searchState == SDP_WAIT_HANDLES) {
            OnHandles(connection, data, message->len);
            isUnexpected = FALSE;
        }
        break;
    case SDP_MESSAGE_ATTRIBUTES_ANSWER:
        if (connection->searchState == SDP_WAIT_ATTRIBUTES) {
            OnAttributes(connection, data, message->len);
            isUnexpected = FALSE;
        }
        break;
    case SDP_MESSAGE_SEARCH_ATTRIBUTES_ANSWER:
        if (connection->searchState == SDP_WAIT_SEARCH_ATTRIBUTES) {
            OnSearchAttributes(connection, data, message->len);
            isUnexpected = FALSE;
        }
        break;
    }

    if (isUnexpected) {
        SDP_LOG(WARNING,
                LogMsg_2(SDP_TRACE | BT_TRACE_WARNING, "SDP - Unexp. PDU: %d in state: %d", type,
                         connection->searchState));
        sdp_disconnect(connection, SDP_ERROR);
    }
}

static void OnHandles(SdpConnection* connection, u8* answer, u16 answerSize) {
    u16 i;
    u16 total;
    u16 count;
    u16 first;
    u8 continuationSize;

    answer += 4;
    BT_GET16_BE(answer, total);
    BT_GET16_BE(answer, count);
    first = connection->handleCount;
    connection->handleCount += count;
    if (connection->handleCount == 0) {
        SDP_LOG(WARNING, LogMsg_0(SDP_TRACE | BT_TRACE_WARNING, "SDP - Rcvd ServiceSearchRsp, no matches"));
        sdp_disconnect(connection, SDP_NO_MATCH);
        return;
    }

    if (total > gSdp.maxRecords) {
        total = gSdp.maxRecords;
    }
    if (connection->handleCount > gSdp.maxRecords) {
        connection->handleCount = gSdp.maxRecords;
    }

    for (i = first; i < connection->handleCount; i++) {
        BT_GET32_BE(answer, connection->handles[i]);
    }

    BT_GET8(answer, continuationSize);
    if (continuationSize != 0) {
        if (continuationSize > SDP_MAX_CONTINUATION_SIZE) {
            sdp_disconnect(connection, SDP_BAD_CONTINUATION);
            return;
        }
        SendSearch(connection, continuationSize, answer);
    } else {
        connection->searchState = SDP_WAIT_ATTRIBUTES;
        OnAttributes(connection, NULL, 0);
    }
}

// Also asks for the first ones, without an answer
static void OnAttributes(SdpConnection* connection, u8* answer, u16 answerSize) {
    u8* start;
    u8* sizeData;
    u16 size;
    u16 listSize;
    u8 isContinued = FALSE;

    if (answer) {
        answer += 4;
        BT_GET16_BE(answer, listSize);
        if ((connection->answerSize + listSize) > SDP_ANSWER_SIZE) {
            sdp_disconnect(connection, SDP_BAD_SIZE);
            return;
        }

        memcpy(&connection->answer[connection->answerSize], answer, listSize);
        connection->answerSize += listSize;
        answer += listSize;
        if (*answer) {
            if (*answer > SDP_MAX_CONTINUATION_SIZE) {
                sdp_disconnect(connection, SDP_BAD_CONTINUATION);
                return;
            }
            isContinued = TRUE;
        } else {
            if (!SaveRecord(connection, &connection->answer[0], &connection->answer[connection->answerSize])) {
                sdp_disconnect(connection, SDP_DATABASE_FULL);
                return;
            }
            connection->answerSize = 0;
            connection->currentHandle++;
        }
    }

    if (connection->currentHandle < connection->handleCount) {
        BT_HDR* message = (BT_HDR*)GKI_getpoolbuf(SDP_POOL);
        u8* data;

        if (!message) {
            sdp_disconnect(connection, SDP_NO_RESOURCES);
            return;
        }

        message->offset = L2C_OFFSET;
        data = start = (u8*)(message + 1) + L2C_OFFSET;
        BT_PUT8(data, SDP_MESSAGE_ATTRIBUTES);
        BT_PUT16_BE(data, connection->transaction);
        connection->transaction++;
        sizeData = data;
        data += 2;
        BT_PUT32_BE(data, connection->handles[connection->currentHandle]);
        BT_PUT16_BE(data, gSdp.maxAnswerSize);
        if (connection->search->attributeCount) {
            data = sdpu_build_attrib_seq(data, connection->search->attributes, connection->search->attributeCount);
        } else {
            data = sdpu_build_attrib_seq(data, NULL, 0);
        }

        if (isContinued) {
            memcpy(data, answer, *answer + 1);
            data += *answer + 1;
        } else {
            BT_PUT8(data, 0);
        }

        size = (u16)(data - sizeData - 2);
        BT_PUT16_BE(sizeData, size);
        message->len = (u16)(data - start);
        L2CA_DataWrite(connection->channel, message);
        btu_start_timer(&connection->timer, BTU_TIMER_SDP, SDP_TIMEOUT);
    } else {
        sdp_disconnect(connection, SDP_OK);
        return;
    }
}

static void OnSearchAttributes(SdpConnection* connection, u8* answer, u16 answerSize) {
    u8* data;
    u8* start;
    u8* end;
    u8* sizeData;
    u8 type;
    u32 allSize;
    u16 size;
    u16 listSize = 0;
    u8 isContinued = FALSE;

    if (answer) {
        answer += 4;
        BT_GET16_BE(answer, listSize);
        if ((connection->answerSize + listSize) > SDP_ANSWER_SIZE) {
            sdp_disconnect(connection, SDP_BAD_SIZE);
            return;
        }

        memcpy(&connection->answer[connection->answerSize], answer, listSize);
        connection->answerSize += listSize;
        answer += listSize;
        if (*answer) {
            if (*answer > SDP_MAX_CONTINUATION_SIZE) {
                sdp_disconnect(connection, SDP_BAD_CONTINUATION);
                return;
            }
            isContinued = TRUE;
        }
    }

    if ((isContinued) || (!answer)) {
        BT_HDR* message = (BT_HDR*)GKI_getpoolbuf(SDP_POOL);
        u8* data;

        if (!message) {
            sdp_disconnect(connection, SDP_NO_RESOURCES);
            return;
        }

        message->offset = L2C_OFFSET;
        data = start = (u8*)(message + 1) + L2C_OFFSET;
        BT_PUT8(data, SDP_MESSAGE_SEARCH_ATTRIBUTES);
        BT_PUT16_BE(data, connection->transaction);
        connection->transaction++;
        sizeData = data;
        data += 2;
        data = PutUuids(data, connection->search->uuidCount, connection->search->uuids);
        BT_PUT16_BE(data, gSdp.maxAnswerSize);
        if (connection->search->attributeCount) {
            data = sdpu_build_attrib_seq(data, connection->search->attributes, connection->search->attributeCount);
        } else {
            data = sdpu_build_attrib_seq(data, NULL, 0);
        }

        if (answer) {
            memcpy(data, answer, *answer + 1);
            data += *answer + 1;
        } else {
            BT_PUT8(data, 0);
        }

        size = (u16)(data - sizeData - 2);
        BT_PUT16_BE(sizeData, size);
        message->len = (u16)(data - start);
        L2CA_DataWrite(connection->channel, message);
        btu_start_timer(&connection->timer, BTU_TIMER_SDP, SDP_TIMEOUT);
        return;
    }

    data = &connection->answer[0];
    type = *data++;
    if ((type >> 3) != SDP_LIST) {
        SDP_LOG(WARNING, LogMsg_1(SDP_TRACE | BT_TRACE_WARNING, "SDP - Wrong type: 0x%02x in attr_rsp", type));
        return;
    }

    data = sdpu_get_len_from_type(data, type, &allSize);
    end = &connection->answer[connection->answerSize];
    if ((data + allSize) != end) {
        sdp_disconnect(connection, SDP_BAD_CONTINUATION);
        return;
    }

    while (data < end) {
        data = SaveRecord(connection, data, &connection->answer[connection->answerSize]);
        if (!data) {
            sdp_disconnect(connection, SDP_DATABASE_FULL);
            return;
        }
    }
    sdp_disconnect(connection, SDP_OK);
}

static u8* SaveRecord(SdpConnection* connection, u8* data, u8* dataEnd) {
    u32 listSize;
    u32 size;
    u16 id;
    u8 type;
    u8* end;
    SdpFoundRecord* record;

    type = *data++;
    if ((type >> 3) != SDP_LIST) {
        SDP_LOG(WARNING, LogMsg_1(SDP_TRACE | BT_TRACE_WARNING, "SDP - Wrong type: 0x%02x in attr_rsp", type));
        return NULL;
    }

    data = sdpu_get_len_from_type(data, type, &listSize);
    if ((data + listSize) > dataEnd) {
        SDP_LOG(WARNING, LogMsg_1(SDP_TRACE | BT_TRACE_WARNING, "SDP - Bad len in attr_rsp %d", listSize));
        return NULL;
    }

    record = AddRecord(connection->search, connection->address);
    if (!record) {
        SDP_LOG(WARNING, LogMsg_0(SDP_TRACE | BT_TRACE_WARNING, "SDP - DB full"));
        return NULL;
    }

    end = data + listSize;
    while (data < end) {
        type = *data++;
        data = sdpu_get_len_from_type(data, type, &size);
        if (((type >> 3) != SDP_UINT) || (size != 2)) {
            SDP_LOG(WARNING,
                    LogMsg_2(SDP_TRACE | BT_TRACE_WARNING, "SDP - Bad type: 0x%02x or len: %d in attr_rsp", type,
                             size));
            return NULL;
        }

        BT_GET16_BE(data, id);
        data = AddAttribute(data, connection->search, record, id, NULL, 0);
        if (!data) {
            SDP_LOG(WARNING, LogMsg_0(SDP_TRACE | BT_TRACE_WARNING, "SDP - DB full"));
            return NULL;
        }
    }
    return data;
}

static SdpFoundRecord* AddRecord(SdpSearch* search, BD_ADDR address) {
    SdpFoundRecord* record;

    if (search->freeSize < sizeof(SdpFoundRecord)) {
        return NULL;
    }

    record = (SdpFoundRecord*)search->freeData;
    search->freeData += sizeof(SdpFoundRecord);
    search->freeSize -= sizeof(SdpFoundRecord);
    record->firstAttribute = NULL;
    record->next = NULL;
    memcpy(record->address, address, BD_ADDR_LEN);

    if (!search->firstRecord) {
        search->firstRecord = record;
    } else {
        SdpFoundRecord* last = search->firstRecord;

        while (last->next) {
            last = last->next;
        }
        last->next = record;
    }
    return record;
}

static u8* AddAttribute(u8* data, SdpSearch* search, SdpFoundRecord* record, u16 id, SdpFoundAttribute* parent,
                        u8 depth) {
    SdpFoundAttribute* attribute;
    u32 size;
    u32 totalSize;
    u16 type;
    u16 value;
    u8 descriptor;
    u8* end;
    u8 isInMoreProtocols = depth & IS_IN_MORE_PROTOCOLS;

    depth &= ~IS_IN_MORE_PROTOCOLS;
    descriptor = *data++;
    data = sdpu_get_len_from_type(data, descriptor, &size);
    size &= 0xFFF;
    type = (descriptor >> 3) & 0xF;
    if (size > 4) {
        totalSize = size - 4 + sizeof(SdpFoundAttribute);
    } else {
        totalSize = sizeof(SdpFoundAttribute);
    }
    totalSize = (totalSize + 3) & ~3;
    if (search->freeSize < totalSize) {
        return NULL;
    }

    attribute = (SdpFoundAttribute*)search->freeData;
    attribute->id = id;
    attribute->typeAndSize = (u16)size | (type << 12);
    attribute->next = NULL;

    switch (type) {
    case SDP_UINT:
        if ((isInMoreProtocols != 0) && (size == 2)) {
            BT_GET16_BE(data, value);
            if (value != SDP_ATTRIBUTE_PROTOCOLS) {
                data -= 2;
            } else {
                search->freeData += sizeof(SdpFoundAttribute);
                search->freeSize -= sizeof(SdpFoundAttribute);
                end = data + size;
                totalSize = 0;
                if (depth >= MAX_DEPTH) {
                    SDP_LOG(ERROR, LogMsg_0(SDP_TRACE | BT_TRACE_ERROR, "SDP - attr nesting too deep"));
                    return end;
                }
                data = AddAttribute(data, search, record, SDP_ATTRIBUTE_PROTOCOLS, attribute, (u8)(depth + 1));
                break;
            }
        }
        // Fallthrough
    case SDP_INT:
        switch (size) {
        case 1:
            attribute->value.as8 = *data++;
            break;
        case 2:
            BT_GET16_BE(data, attribute->value.as16);
            break;
        case 4:
            BT_GET32_BE(data, attribute->value.as32);
            break;
        default:
            BT_GET_ARRAY(data, attribute->value.bytes, (s32)size);
            break;
        }
        break;
    case SDP_UUID:
        switch (size) {
        case 2:
            BT_GET16_BE(data, attribute->value.as16);
            break;
        case 4:
            BT_GET32_BE(data, attribute->value.as32);
            if (attribute->value.as32 < 0x10000) {
                size = 2;
                attribute->typeAndSize = (u16)size | (type << 12);
                attribute->value.as16 = (u16)attribute->value.as32;
            }
            break;
        case 16:
            // Shortened when it can be
            if (sdpu_is_base_uuid(data)) {
                if ((data[0] == 0) && (data[1] == 0)) {
                    attribute->typeAndSize = (attribute->typeAndSize & ~0xFFF) | 2;
                    data += 2;
                    BT_GET16_BE(data, attribute->value.as16);
                    data += SDP_UUID_SIZE - 4;
                } else {
                    attribute->typeAndSize = (attribute->typeAndSize & ~0xFFF) | 4;
                    BT_GET32_BE(data, attribute->value.as32);
                    data += SDP_UUID_SIZE - 4;
                }
            } else {
                BT_GET_ARRAY(data, attribute->value.bytes, (s32)size);
            }
            break;
        default:
            SDP_LOG(WARNING, LogMsg_1(SDP_TRACE | BT_TRACE_WARNING, "SDP - bad len in UUID attr: %d", size));
            return data + size;
        }
        break;
    case SDP_LIST:
    case SDP_CHOICE:
        search->freeData += sizeof(SdpFoundAttribute);
        search->freeSize -= sizeof(SdpFoundAttribute);
        end = data + size;
        totalSize = 0;
        if (depth >= MAX_DEPTH) {
            SDP_LOG(ERROR, LogMsg_0(SDP_TRACE | BT_TRACE_ERROR, "SDP - attr nesting too deep"));
            return end;
        }

        if (isInMoreProtocols != 0 || id == SDP_ATTRIBUTE_MORE_PROTOCOLS) {
            depth |= IS_IN_MORE_PROTOCOLS;
        }
        while (data < end) {
            data = AddAttribute(data, search, record, 0, attribute, (u8)(depth + 1));
            if (!data) {
                return NULL;
            }
        }
        break;
    case SDP_TEXT:
    case SDP_URL:
        BT_GET_ARRAY(data, attribute->value.bytes, (s32)size);
        break;
    case SDP_BOOL:
        switch (size) {
        case 1:
            attribute->value.as8 = *data++;
            break;
        default:
            SDP_LOG(WARNING, LogMsg_1(SDP_TRACE | BT_TRACE_WARNING, "SDP - bad len in boolean attr: %d", size));
            return data + size;
        }
        break;
    default:
        break;
    }

    search->freeData += totalSize;
    search->freeSize -= totalSize;
    if (!parent) {
        if (!record->firstAttribute) {
            record->firstAttribute = attribute;
        } else {
            SdpFoundAttribute* last = record->firstAttribute;

            while (last->next) {
                last = last->next;
            }
            last->next = attribute;
        }
    } else {
        if (!parent->value.list) {
            parent->value.list = attribute;
        } else {
            SdpFoundAttribute* last = parent->value.list;

            while (last->next) {
                last = last->next;
            }
            last->next = attribute;
        }
    }
    return data;
}
