#ifndef REVOLUTION_BTE_GAP_H
#define REVOLUTION_BTE_GAP_H

#include "revolution/bte_l2cap.h"
#include "revolution/bte_manager.h"

#ifdef __cplusplus
extern "C" {
#endif

// The generic access (GAP), of which only the start is used

#define GAP_REQUESTS 2
#define GAP_CONNECTIONS 8
#define GAP_MTU 1691

#define GAP_LOG(level, call) BT_LOG(gGap.traceLevel, level, call)

#define GAP_OK 0

enum {
    GAP_NO_MORE_DEVICES = 0x102,
    GAP_IS_BUSY = 0x103,
    GAP_BAD_ARGUMENT = 0x109,
    GAP_STARTED = 0x10B,
    GAP_IS_DOWN = 0x10C,
    GAP_BAD_ADDRESS = 0x10D,
    GAP_NO_DATA = 0x111,
    GAP_FAILED = 0x114,
    GAP_TIMEOUT = 0x115,
};

enum {
    GAP_EVENT_INQUIRY_RESULT = 1,
    GAP_EVENT_INQUIRY_END,
    GAP_EVENT_SEARCH_END,
    GAP_EVENT_NAME,
    GAP_EVENT_ADDRESS,
};

#define GAP_EVENT_OPENED 0x100
#define GAP_EVENT_CLOSED 0x101
#define GAP_EVENT_DATA 0x102
#define GAP_EVENT_CONGESTED 0x103
#define GAP_EVENT_NOT_CONGESTED 0x104

enum {
    GAP_STATE_IDLE,
    GAP_STATE_LISTENING,
    GAP_STATE_CONNECT,
    GAP_STATE_CONFIG,
    GAP_STATE_CONNECTED,
};

#define GAP_PEER_CONFIGURED 2
#define GAP_WE_CONFIGURED 4

typedef void (*GapCallback)(u16 event, void* data);
typedef void (*GapConnectionCallback)(u16 connection, u16 event);

typedef struct GapInquiryEnd {
    u16 status;
    u8 count;
} GapInquiryEnd;

typedef struct GapRequest {
    void* data;
    GapCallback callback;
    GapCallback resultCallback;
    u16 event;
    u8 index;
    u8 isUsed;
} GapRequest;

typedef struct GapAddress {
    u16 status;
    BD_ADDR address;
    BtmName name;
} GapAddress;

// The search of an address by its name
typedef struct GapAddressSearch {
    GapCallback callback;
    BtmInquiryInfo* info;
    GapAddress result;
    u8 isUsed;
} GapAddressSearch;

typedef struct GapConnection {
    u8 state;
    u8 flags;
    u8 security;
    u16 id;
    u16 channel;
    u8 hasAddress;
    BD_ADDR address;
    u16 service;
    u16 peerMtu;
    BtQueue received;
    GapConnectionCallback callback;
    L2cConfig config;
} GapConnection;

typedef struct Gap {
    GapRequest requests[GAP_REQUESTS];
    BtmCallback managerCallbacks[GAP_REQUESTS];
    u8 traceLevel;
    GapAddressSearch search;
    BtmInquiryInfo* info;
    L2cCallbacks callbacks;
    GapConnection connections[GAP_CONNECTIONS];
} Gap;

extern Gap gGap;

void GAP_Init(void);
void gap_conn_init(void);
void gap_btm_cback0(void* result);
void gap_btm_cback1(void* result);
void gap_inq_results_cb(BtmInquiryResult* result);
void gap_find_addr_name_cb(BtmRemoteName* name);
void gap_find_addr_inq_cb(BtmInquiryEnd* end);
u16 gap_find_local_addr_by_name(const BtmName name, BD_ADDR address);
void gap_free_cb(GapRequest* request);
u16 gap_convert_btm_status(u8 status);

#ifdef __cplusplus
}
#endif

#endif
