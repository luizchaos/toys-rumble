#include "revolution/bte_sdp.h"

#include <string.h>

static void AnswerSearch(SdpConnection* connection, u16 transaction, u16 size, u8* data, u8* end);
static void AnswerAttributes(SdpConnection* connection, u16 transaction, u16 size, u8* data, u8* end);
static void AnswerSearchAttributes(SdpConnection* connection, u16 transaction, u16 size, u8* data, u8* end);

void sdp_server_handle_client_req(SdpConnection* connection, BT_HDR* message) {
    u8* data = BT_DATA(message);
    u8* end = data + message->len;
    u8 type;
    u16 transaction;
    u16 size;

    btu_start_timer(&connection->timer, BTU_TIMER_SDP, SDP_TIMEOUT);

    type = *data++;
    BT_GET16_BE(data, transaction);
    BT_GET16_BE(data, size);
    if ((data + size) > end) {
        sdpu_build_n_send_error(connection, transaction, SDP_BAD_SIZE, NULL);
        return;
    }

    switch (type) {
    case SDP_MESSAGE_SEARCH:
        AnswerSearch(connection, transaction, size, data, end);
        break;
    case SDP_MESSAGE_ATTRIBUTES:
        AnswerAttributes(connection, transaction, size, data, end);
        break;
    case SDP_MESSAGE_SEARCH_ATTRIBUTES:
        AnswerSearchAttributes(connection, transaction, size, data, end);
        break;
    default:
        sdpu_build_n_send_error(connection, transaction, SDP_BAD_SYNTAX, NULL);
        SDP_LOG(WARNING, LogMsg_1(SDP_TRACE | BT_TRACE_WARNING, "SDP - server got unknown PDU: 0x%x", type));
        break;
    }
}

static void AnswerSearch(SdpConnection* connection, u16 transaction, u16 size, u8* data, u8* end) {
    u16 maxCount;
    u16 sentCount;
    u16 leftCount;
    u16 offset;
    SdpUuidList uuids;
    u8* answer;
    u8* start;
    u8* sizeData;
    u16 answerSize;
    u16 count;
    u16 i;
    u32 handles[SDP_RECORDS];
    SdpRecord* record = NULL;
    BT_HDR* message;
    u8 isContinued = FALSE;

    data = sdpu_extract_uid_seq(data, size, &uuids);
    if ((!data) || (!uuids.count)) {
        sdpu_build_n_send_error(connection, transaction, SDP_BAD_SYNTAX, NULL);
        return;
    }

    BT_GET16_BE(data, maxCount);
    if (maxCount > SDP_RECORDS) {
        maxCount = SDP_RECORDS;
    }

    for (count = 0; count < maxCount;) {
        record = sdp_db_service_search(record, &uuids);
        if (record) {
            handles[count++] = record->handle;
        } else {
            break;
        }
    }

    if (*data) {
        if (*data++ != SDP_CONTINUATION_SIZE) {
            sdpu_build_n_send_error(connection, transaction, SDP_BAD_CONTINUATION, NULL);
            return;
        }
        BT_GET16_BE(data, offset);
        if (offset != connection->offset) {
            sdpu_build_n_send_error(connection, transaction, SDP_BAD_CONTINUATION, NULL);
            return;
        }
        leftCount = count - offset;
    } else {
        leftCount = count;
        offset = 0;
    }

    sentCount = (u16)((connection->peerMtu - 12) / 4);
    if (leftCount <= sentCount) {
        sentCount = leftCount;
    } else {
        connection->offset += sentCount;
        isContinued = TRUE;
    }

    if ((message = (BT_HDR*)GKI_getpoolbuf(SDP_POOL)) == NULL) {
        SDP_LOG(ERROR, LogMsg_0(SDP_TRACE | BT_TRACE_ERROR, "SDP - no buf for search rsp"));
        return;
    }

    message->offset = L2C_OFFSET;
    answer = start = (u8*)(message + 1) + L2C_OFFSET;
    BT_PUT8(answer, SDP_MESSAGE_SEARCH_ANSWER);
    BT_PUT16_BE(answer, transaction);
    sizeData = answer;
    answer += 2;

    BT_PUT16_BE(answer, count);
    BT_PUT16_BE(answer, sentCount);
    for (i = offset; i < offset + sentCount; i++) {
        BT_PUT32_BE(answer, handles[i]);
    }

    if (isContinued) {
        BT_PUT8(answer, SDP_CONTINUATION_SIZE);
        BT_PUT16_BE(answer, connection->offset);
    } else {
        BT_PUT8(answer, 0);
    }

    answerSize = answer - sizeData - 2;
    BT_PUT16_BE(sizeData, answerSize);
    message->len = answer - start;
    L2CA_DataWrite(connection->channel, message);
}

static void AnswerAttributes(SdpConnection* connection, u16 transaction, u16 size, u8* data, u8* end) {
    u16 maxSize;
    u16 freeSize;
    u16 sentSize;
    u16 offset;
    SdpRangeList ranges;
    u8* answer;
    u8* start;
    u8* sizeData;
    u16 answerSize;
    u16 i;
    u32 handle;
    SdpRecord* record;
    SdpAttribute* attribute;
    BT_HDR* message;
    u8 isContinued = FALSE;

    BT_GET32_BE(data, handle);
    if (data > end) {
        sdpu_build_n_send_error(connection, transaction, SDP_BAD_RECORD, NULL);
        return;
    }

    BT_GET16_BE(data, maxSize);
    if (maxSize > (connection->peerMtu - 10)) {
        maxSize = connection->peerMtu - 10;
    }

    data = sdpu_extract_attr_seq(data, size, &ranges);
    if ((!data) || (!ranges.count) || (data > end)) {
        sdpu_build_n_send_error(connection, transaction, SDP_BAD_SYNTAX, NULL);
        return;
    }

    record = sdp_db_find_record(handle);
    if (!record) {
        sdpu_build_n_send_error(connection, transaction, SDP_BAD_RECORD, NULL);
        return;
    }

    if (*data) {
        if (*data++ != SDP_CONTINUATION_SIZE) {
            sdpu_build_n_send_error(connection, transaction, SDP_BAD_CONTINUATION, NULL);
            return;
        }
        BT_GET16_BE(data, offset);
        if (offset != connection->offset) {
            sdpu_build_n_send_error(connection, transaction, SDP_BAD_CONTINUATION, NULL);
            return;
        }
        isContinued = TRUE;
    } else {
        connection->offset = 0;
        answer = &connection->answer[3];
        for (i = 0; i < ranges.count; i++) {
            attribute = sdp_db_find_attr_in_rec(record, ranges.entries[i].first, ranges.entries[i].last);
            if (attribute) {
                freeSize = sizeof(connection->answer) - (u16)(answer - &connection->answer[0]);
                if (attribute->size > (u32)(freeSize - 6)) {
                    break;
                }

                answer = sdpu_build_attrib_entry(answer, attribute);
                if (ranges.entries[i].first != ranges.entries[i].last) {
                    ranges.entries[i].first = attribute->id + 1;
                    i--;
                }
            }
        }

        connection->answerSize = (u16)(answer - &connection->answer[0]);
        if (connection->answerSize > 255) {
            connection->answer[0] = (u8)SDP_DESCRIPTOR(SDP_LIST, SDP_SIZE_IN_U16);
            connection->answer[1] = (u8)((connection->answerSize - 3) >> 8);
            connection->answer[2] = (u8)(connection->answerSize - 3);
        } else {
            connection->offset = 1;
            connection->answer[1] = (u8)SDP_DESCRIPTOR(SDP_LIST, SDP_SIZE_IN_U8);
            connection->answer[2] = (u8)(connection->answerSize - 3);
            connection->answerSize--;
        }
    }

    if ((message = (BT_HDR*)GKI_getpoolbuf(SDP_POOL)) == NULL) {
        SDP_LOG(ERROR, LogMsg_0(SDP_TRACE | BT_TRACE_ERROR, "SDP - no buf for search rsp"));
        return;
    }

    message->offset = L2C_OFFSET;
    answer = start = (u8*)(message + 1) + L2C_OFFSET;
    BT_PUT8(answer, SDP_MESSAGE_ATTRIBUTES_ANSWER);
    BT_PUT16_BE(answer, transaction);
    sizeData = answer;
    answer += 2;

    if (connection->answerSize <= maxSize) {
        sentSize = connection->answerSize;
    } else {
        sentSize = maxSize;
    }
    BT_PUT16_BE(answer, sentSize);
    memcpy(answer, &connection->answer[connection->offset], sentSize);
    answer += sentSize;
    connection->offset += sentSize;
    connection->answerSize -= sentSize;

    if (connection->answerSize) {
        isContinued = TRUE;
        BT_PUT8(answer, SDP_CONTINUATION_SIZE);
        BT_PUT16_BE(answer, connection->offset);
    } else {
        BT_PUT8(answer, 0);
    }

    answerSize = answer - sizeData - 2;
    BT_PUT16_BE(sizeData, answerSize);
    message->len = answer - start;
    L2CA_DataWrite(connection->channel, message);
}

static void AnswerSearchAttributes(SdpConnection* connection, u16 transaction, u16 size, u8* data, u8* end) {
    u16 maxSize;
    u16 freeSize;
    u16 sentSize;
    u16 offset;
    SdpUuidList uuids;
    u8* answer;
    u8* start;
    u8* sizeData;
    u16 answerSize;
    u16 i;
    SdpRecord* record;
    SdpRangeList ranges;
    SdpRangeList allRanges;
    SdpAttribute* attribute;
    BT_HDR* message;
    u8 isFull = FALSE;
    u8 isContinued = FALSE;
    u8* listStart;
    u16 listSize;

    data = sdpu_extract_uid_seq(data, size, &uuids);
    if ((!data) || (!uuids.count)) {
        sdpu_build_n_send_error(connection, transaction, SDP_BAD_SYNTAX, NULL);
        return;
    }

    BT_GET16_BE(data, maxSize);
    if (maxSize > (connection->peerMtu - 10)) {
        maxSize = connection->peerMtu - 10;
    }

    data = sdpu_extract_attr_seq(data, size, &ranges);
    if ((!data) || (!ranges.count)) {
        sdpu_build_n_send_error(connection, transaction, SDP_BAD_SYNTAX, NULL);
        return;
    }
    allRanges = ranges;

    if (*data) {
        if (*data++ != SDP_CONTINUATION_SIZE) {
            sdpu_build_n_send_error(connection, transaction, SDP_BAD_CONTINUATION, NULL);
            return;
        }
        BT_GET16_BE(data, offset);
        if (offset != connection->offset) {
            sdpu_build_n_send_error(connection, transaction, SDP_BAD_CONTINUATION, NULL);
            return;
        }
        isContinued = TRUE;
    } else {
        connection->offset = 0;
        answer = &connection->answer[3];
        for (record = sdp_db_service_search(NULL, &uuids); record; record = sdp_db_service_search(record, &uuids)) {
            ranges = allRanges;
            listStart = answer;
            answer += 3;
            for (i = 0; i < ranges.count; i++) {
                attribute = sdp_db_find_attr_in_rec(record, ranges.entries[i].first, ranges.entries[i].last);
                if (attribute) {
                    freeSize = sizeof(connection->answer) - (u16)(answer - &connection->answer[0]);
                    if (attribute->size > (u32)(freeSize - 6)) {
                        isFull = TRUE;
                        break;
                    }

                    answer = sdpu_build_attrib_entry(answer, attribute);
                    if (ranges.entries[i].first != ranges.entries[i].last) {
                        ranges.entries[i].first = attribute->id + 1;
                        i--;
                    }
                }
            }

            if (isFull) {
                break;
            }

            listSize = (u16)(answer - listStart - 3);
            if (listSize != 0) {
                BT_PUT8(listStart, SDP_DESCRIPTOR(SDP_LIST, SDP_SIZE_IN_U16));
                BT_PUT16_BE(listStart, listSize);
            } else {
                answer = listStart;
            }
        }

        connection->answerSize = (u16)(answer - &connection->answer[0]);
        if (connection->answerSize > 255) {
            connection->answer[0] = (u8)SDP_DESCRIPTOR(SDP_LIST, SDP_SIZE_IN_U16);
            connection->answer[1] = (u8)((connection->answerSize - 3) >> 8);
            connection->answer[2] = (u8)(connection->answerSize - 3);
        } else {
            connection->offset = 1;
            connection->answer[1] = (u8)SDP_DESCRIPTOR(SDP_LIST, SDP_SIZE_IN_U8);
            connection->answer[2] = (u8)(connection->answerSize - 3);
            connection->answerSize--;
        }
    }

    if ((message = (BT_HDR*)GKI_getpoolbuf(SDP_POOL)) == NULL) {
        SDP_LOG(ERROR, LogMsg_0(SDP_TRACE | BT_TRACE_ERROR, "SDP - no buf for search rsp"));
        return;
    }

    message->offset = L2C_OFFSET;
    answer = start = (u8*)(message + 1) + L2C_OFFSET;
    BT_PUT8(answer, SDP_MESSAGE_SEARCH_ATTRIBUTES_ANSWER);
    BT_PUT16_BE(answer, transaction);
    sizeData = answer;
    answer += 2;

    if (connection->answerSize <= maxSize) {
        sentSize = connection->answerSize;
    } else {
        sentSize = maxSize;
    }
    BT_PUT16_BE(answer, sentSize);
    memcpy(answer, &connection->answer[connection->offset], sentSize);
    answer += sentSize;
    connection->offset += sentSize;
    connection->answerSize -= sentSize;

    if (connection->answerSize) {
        isContinued = TRUE;
        BT_PUT8(answer, SDP_CONTINUATION_SIZE);
        BT_PUT16_BE(answer, connection->offset);
    } else {
        BT_PUT8(answer, 0);
    }

    answerSize = answer - sizeData - 2;
    BT_PUT16_BE(sizeData, answerSize);
    message->len = answer - start;
    L2CA_DataWrite(connection->channel, message);
}
