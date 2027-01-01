#include "revolution/bte_gap.h"

#include <string.h>

static void OnResult(u16 index, void* data);

Gap gGap;

static void OnResult(u16 index, void* data) {
    GapRequest* request;
    GapInquiryEnd end;

    if (index >= GAP_REQUESTS) {
        return;
    }
    if (!gGap.requests[index].isUsed) {
        return;
    }

    request = &gGap.requests[index];
    switch (request->event) {
    case GAP_EVENT_INQUIRY_END:
        end.count = ((BtmInquiryEnd*)data)->count;
        end.status = (((BtmInquiryEnd*)data)->status == BTM_OK) ? GAP_OK : GAP_FAILED;
        data = &end;
        GAP_LOG(EVENT,
                LogMsg_2(GAP_TRACE | BT_TRACE_EVENT, "   GAP Inquiry Complete Event (Status 0x%04x, Result(s) %d)",
                         end.status, end.count));
        break;
    case GAP_EVENT_SEARCH_END:
        if (*(u16*)data) {
            GAP_LOG(EVENT,
                    LogMsg_1(GAP_TRACE | BT_TRACE_EVENT, "   GAP Discovery Complete Event(SDP Result: 0x%04x)",
                             *(u16*)data));
        } else {
            GAP_LOG(EVENT, LogMsg_0(GAP_TRACE | BT_TRACE_EVENT, "   GAP Discovery Successfully Completed"));
        }
        break;
    case GAP_EVENT_NAME:
        ((BtmRemoteName*)data)->status = gap_convert_btm_status(((BtmRemoteName*)data)->status);
        GAP_LOG(EVENT,
                LogMsg_1(GAP_TRACE | BT_TRACE_EVENT, "   GAP Remote Name Complete Event (status 0x%04x)",
                         ((BtmRemoteName*)data)->status));
        break;
    }

    if (request->callback) {
        (*request->callback)(request->event, data);
    }
    gap_free_cb(request);
}

void gap_btm_cback0(void* result) {
    OnResult(0, result);
}

void gap_btm_cback1(void* result) {
    OnResult(1, result);
}

void gap_inq_results_cb(BtmInquiryResult* result) {
    GapRequest* request;
    u8 i;

    GAP_LOG(EVENT,
            LogMsg_6(GAP_TRACE | BT_TRACE_EVENT, "GAP Inquiry Results Callback (bdaddr [%02x%02x%02x%02x%02x%02x])",
                     result->address[0], result->address[1], result->address[2], result->address[3],
                         result->address[4], result->address[5]));
    GAP_LOG(EVENT,
            LogMsg_4(GAP_TRACE | BT_TRACE_EVENT, "                             (COD [%02x%02x%02x], clkoff 0x%04x)",
                     result->deviceClass[0], result->deviceClass[1], result->deviceClass[2], result->clockOffset));

    for (i = 0, request = &gGap.requests[0]; i < GAP_REQUESTS; i++, request++) {
        if (request->isUsed && request->event == GAP_EVENT_INQUIRY_END) {
            if (request->resultCallback) {
                (*request->resultCallback)(GAP_EVENT_INQUIRY_RESULT, result);
            }
        }
    }
}

void gap_find_addr_name_cb(BtmRemoteName* name) {
    GapAddressSearch* search = &gGap.search;
    GapAddress* result = &search->result;

    if (!search->isUsed) {
        return;
    }

    if (name->status == BTM_OK) {
        GAP_LOG(EVENT,
                LogMsg_2(GAP_TRACE | BT_TRACE_EVENT,
                         "   GAP: FindAddrByName Rem Name Cmpl Evt (Status 0x%04x, Name [%s])", name->status,
                             (u32)name->name));
        if (!strncmp((char*)result->name, (char*)name->name, strlen((char*)result->name))) {
            memcpy(result->address, search->info->result.address, BD_ADDR_LEN);
            result->status = GAP_OK;
        } else {
            if ((search->info = BTM_InqDbNext(search->info)) != NULL) {
                if (BTM_ReadRemoteDeviceName(search->info->result.address, (BtmCallback)&gap_find_addr_name_cb) ==
                    BTM_STARTED) {
                    return;
                } else {
                    result->status = gap_convert_btm_status((u8)name->status);
                }
            } else {
                result->status = GAP_NO_MORE_DEVICES;
            }
        }
    } else {
        GAP_LOG(EVENT,
                LogMsg_1(GAP_TRACE | BT_TRACE_EVENT, "   GAP: FindAddrByName Rem Name Cmpl Evt (Status 0x%04x)",
                         name->status));
        result->status = gap_convert_btm_status((u8)name->status);
    }

    if (search->callback) {
        (*search->callback)(GAP_EVENT_ADDRESS, result);
    }
    search->isUsed = FALSE;
    search->callback = NULL;
}

void gap_find_addr_inq_cb(BtmInquiryEnd* end) {
    GapAddressSearch* search = &gGap.search;
    GapAddress* result = &search->result;

    if (!search->isUsed) {
        return;
    }

    GAP_LOG(EVENT,
            LogMsg_2(GAP_TRACE | BT_TRACE_EVENT, "   GAP: FindAddrByName Inq Cmpl Evt (Status 0x%04x, Result(s) %d)",
                     end->status, end->count));
    if (end->status == BTM_OK) {
        if ((result->status = gap_find_local_addr_by_name(result->name, result->address)) == GAP_NO_DATA) {
            if ((search->info = BTM_InqDbFirst()) != NULL) {
                if (BTM_ReadRemoteDeviceName(search->info->result.address, (BtmCallback)&gap_find_addr_name_cb) ==
                    BTM_STARTED) {
                    return;
                } else {
                    result->status = gap_convert_btm_status(end->status);
                }
            } else {
                result->status = GAP_NO_MORE_DEVICES;
            }
        }
    } else {
        result->status = gap_convert_btm_status(end->status);
    }

    if (search->callback) {
        (*search->callback)(GAP_EVENT_ADDRESS, result);
    }
    search->isUsed = FALSE;
    search->callback = NULL;
}

u16 gap_find_local_addr_by_name(const BtmName name, BD_ADDR address) {
    return GAP_NO_DATA;
}

void gap_free_cb(GapRequest* request) {
    if (request) {
        request->callback = NULL;
        request->isUsed = FALSE;
    }
}

u16 gap_convert_btm_status(u8 status) {
    switch (status) {
    case BTM_OK:
        return GAP_OK;
    case BTM_STARTED:
        return GAP_STARTED;
    case BTM_IS_BUSY:
        return GAP_IS_BUSY;
    case BTM_NOT_SUPPORTED:
    case BTM_BAD_VALUE:
        return GAP_BAD_ARGUMENT;
    case BTM_BAD_MODE:
        return GAP_IS_DOWN;
    case BTM_BAD_ADDRESS:
        return GAP_BAD_ADDRESS;
    case BTM_TIMEOUT:
        return GAP_TIMEOUT;
    default:
        return GAP_FAILED;
    }
}
