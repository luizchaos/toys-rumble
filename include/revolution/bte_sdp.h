#ifndef REVOLUTION_BTE_SDP_H
#define REVOLUTION_BTE_SDP_H

#include "revolution/bte_l2cap.h"

#ifdef __cplusplus
extern "C" {
#endif

// The search of the services of a device (SDP), and the ones we have

#define SDP_SERVICE 1

#define SDP_OK 0
#define SDP_BAD_RECORD 2
#define SDP_BAD_SYNTAX 3
#define SDP_BAD_SIZE 4
#define SDP_BAD_CONTINUATION 5
#define SDP_NO_RESOURCES 6
#define SDP_DEVICE_INFO_FAILED 7
#define SDP_NO_DEVICE_INFO 9
#define SDP_BAD_ARGUMENT 11
#define SDP_NO_MATCH 0xFFF0
#define SDP_CONNECT_FAILED 0xFFF1
#define SDP_CONFIG_FAILED 0xFFF2
#define SDP_ERROR 0xFFF3
#define SDP_DATABASE_FULL 0xFFF4
#define SDP_SECURITY_FAILED 0xFFF6
#define SDP_CONNECT_REJECTED 0xFFF7

enum {
    SDP_ATTRIBUTE_HANDLE = 0,
    SDP_ATTRIBUTE_CLASSES = 1,
    SDP_ATTRIBUTE_SERVICE = 3,
    SDP_ATTRIBUTE_PROTOCOLS = 4,
    SDP_ATTRIBUTE_BROWSE_GROUPS = 5,
    SDP_ATTRIBUTE_DOCUMENTATION = 0xA,
    SDP_ATTRIBUTE_CLIENT = 0xB,
    SDP_ATTRIBUTE_MORE_PROTOCOLS = 0xD,
    SDP_ATTRIBUTE_NAME = 0x100,
    SDP_ATTRIBUTE_DESCRIPTION = 0x101,
    SDP_ATTRIBUTE_PROVIDER = 0x102,
    SDP_ATTRIBUTE_SPECIFICATION = 0x200,
    SDP_ATTRIBUTE_VENDOR = 0x201,
    SDP_ATTRIBUTE_PRODUCT = 0x202,
    SDP_ATTRIBUTE_VERSION = 0x203,
    SDP_ATTRIBUTE_IS_PRIMARY = 0x204,
    SDP_ATTRIBUTE_VENDOR_SOURCE = 0x205,
    SDP_ATTRIBUTE_STACK_VERSION = 0x8001,
};

#define SDP_CLASS_PUBLIC_GROUP 0x1002
#define SDP_CLASS_HID 0x1124
#define SDP_CLASS_DEVICE_INFO 0x1200

// Type of a value: the high 5 bits of its first byte
enum {
    SDP_UINT = 1,
    SDP_INT,
    SDP_UUID,
    SDP_TEXT,
    SDP_BOOL,
    SDP_LIST,
    SDP_CHOICE,
    SDP_URL,
};

// Its size: the low 3 bits
enum {
    SDP_SIZE_1,
    SDP_SIZE_2,
    SDP_SIZE_4,
    SDP_SIZE_8,
    SDP_SIZE_16,
    SDP_SIZE_IN_U8,
    SDP_SIZE_IN_U16,
    SDP_SIZE_IN_U32,
};

#define SDP_DESCRIPTOR(type, size) (((type) << 3) | (size))

#define SDP_UUID_SIZE 16
#define SDP_TEXT_SIZE 80
#define SDP_UUID_FILTERS 3
#define SDP_ATTRIBUTE_FILTERS 12

typedef struct SdpUuid {
    u16 size;
    union {
        u16 uuid16;
        u32 uuid32;
        u8 bytes[SDP_UUID_SIZE];
    } value;
} SdpUuid;

// What was found in a device

#define SDP_FOUND_TYPE(attribute) ((attribute)->typeAndSize >> 12)
#define SDP_FOUND_SIZE(attribute) ((attribute)->typeAndSize & 0xFFF)

typedef struct SdpFoundAttribute {
    struct SdpFoundAttribute* next;
    u16 id;
    u16 typeAndSize;
    union {
        u8 as8;
        u16 as16;
        u32 as32;
        u8 bytes[4];
        struct SdpFoundAttribute* list;
    } value;
} SdpFoundAttribute;

typedef struct SdpFoundRecord {
    SdpFoundAttribute* firstAttribute;
    struct SdpFoundRecord* next;
    u32 time;
    BD_ADDR address;
} SdpFoundRecord;

typedef struct SdpSearch {
    u32 size;
    u32 freeSize;
    SdpFoundRecord* firstRecord;
    u16 uuidCount;
    SdpUuid uuids[SDP_UUID_FILTERS];
    u16 attributeCount;
    u16 attributes[SDP_ATTRIBUTE_FILTERS];
    u8* freeData;
    // The records follow
} SdpSearch;

typedef void (*SdpCallback)(u16 result);

typedef struct SdpDeviceInfo {
    u16 vendor;
    u16 vendorSource;
    u16 product;
    u16 version;
    u8 isPrimary;
    char client[SDP_TEXT_SIZE];
    char description[SDP_TEXT_SIZE];
    char documentation[SDP_TEXT_SIZE];
} SdpDeviceInfo;

typedef struct SdpLocalDeviceInfo {
    u16 specification;
    SdpDeviceInfo info;
} SdpLocalDeviceInfo;

u8 SDP_InitDiscoveryDb(SdpSearch* search, u32 size, u16 uuidCount, SdpUuid* uuids, u16 attributeCount,
                       u16* attributes);
u8 SDP_ServiceSearchRequest(u8* address, SdpSearch* search, SdpCallback callback);
u8 SDP_ServiceSearchAttributeRequest(u8* address, SdpSearch* search, SdpCallback callback);
SdpFoundAttribute* SDP_FindAttributeInRec(SdpFoundRecord* record, u16 id);
SdpFoundRecord* SDP_FindServiceInDb(SdpSearch* search, u16 service, SdpFoundRecord* after);
SdpFoundRecord* SDP_FindServiceUUIDInDb(SdpSearch* search, SdpUuid* uuid, SdpFoundRecord* after);
u16 SDP_SetLocalDiRecord(SdpDeviceInfo* info, u32* handle);
u16 SDP_GetLocalDiRecord(SdpLocalDeviceInfo* info, u32* handle);
u8 SDP_SetTraceLevel(u8 level);

u32 SDP_CreateRecord(void);
u8 SDP_DeleteRecord(u32 handle);
u8 SDP_AddAttribute(u32 handle, u16 id, u8 type, u32 size, u8* value);
u8 SDP_DeleteAttribute(u32 handle, u16 id);
u8 SDP_AddUuidSequence(u32 handle, u16 id, u16 count, u16* uuids);
u8 SDP_AddServiceClassIdList(u32 handle, u16 count, u16* classes);

// ----------------------------------------------------------------------------------------------------------- Internal

#define SDP_POOL GKI_POOL_COMMAND
#define SDP_RECORDS 20
#define SDP_RECORD_ATTRIBUTES 25
#define SDP_RECORD_DATA_SIZE 350
#define SDP_CONNECTIONS 4
#define SDP_ANSWER_SIZE 1000
#define SDP_MAX_HANDLES 21
#define SDP_MTU 256
#define SDP_TIMEOUT 30
#define SDP_CONTINUATION_SIZE 2
#define SDP_MAX_CONTINUATION_SIZE 16
#define SDP_LIST_COUNT 16

#define SDP_LOG(level, call) BT_LOG(gSdp.traceLevel, level, call)

enum {
    SDP_MESSAGE_ERROR = 1,
    SDP_MESSAGE_SEARCH,
    SDP_MESSAGE_SEARCH_ANSWER,
    SDP_MESSAGE_ATTRIBUTES,
    SDP_MESSAGE_ATTRIBUTES_ANSWER,
    SDP_MESSAGE_SEARCH_ATTRIBUTES,
    SDP_MESSAGE_SEARCH_ATTRIBUTES_ANSWER,
};

enum {
    SDP_STATE_IDLE,
    SDP_STATE_CONNECT,
    SDP_STATE_CONFIG,
    SDP_STATE_CONNECTED,
};

enum {
    SDP_WAIT_CONNECTION,
    SDP_WAIT_HANDLES,
    SDP_WAIT_ATTRIBUTES,
    SDP_WAIT_SEARCH_ATTRIBUTES,
};

#define SDP_IS_CLIENT 1
#define SDP_PEER_CONFIGURED 2
#define SDP_WE_CONFIGURED 4

typedef struct SdpUuidEntry {
    u16 size;
    u8 value[SDP_UUID_SIZE];
} SdpUuidEntry;

typedef struct SdpUuidList {
    u16 count;
    SdpUuidEntry entries[SDP_LIST_COUNT];
} SdpUuidList;

typedef struct SdpRange {
    u16 first;
    u16 last;
} SdpRange;

typedef struct SdpRangeList {
    u16 count;
    SdpRange entries[SDP_LIST_COUNT];
} SdpRangeList;

typedef struct SdpAttribute {
    u32 size;
    u8* value;
    u16 id;
    u8 type;
} SdpAttribute;

typedef struct SdpRecord {
    u32 handle;
    u32 usedSize;
    u16 attributeCount;
    SdpAttribute attributes[SDP_RECORD_ATTRIBUTES];
    u8 data[SDP_RECORD_DATA_SIZE];
} SdpRecord;

typedef struct SdpDatabase {
    u32 deviceInfo; // Handle
    u8 hasStackVersion;
    u16 recordCount;
    SdpRecord records[SDP_RECORDS];
} SdpDatabase;

typedef struct SdpConnection {
    u8 state;
    u8 flags;
    BD_ADDR address;
    BtTimer timer;
    u16 peerMtu;
    u16 channel;
    u16 answerSize;
    u8 answer[SDP_ANSWER_SIZE];
    SdpSearch* search;
    SdpCallback callback;
    u32 handles[SDP_MAX_HANDLES];
    u16 handleCount;
    u16 currentHandle;
    u16 transaction;
    u16 reason;
    u8 searchState;
    u8 isAttributeSearch;
    u16 offset;
} SdpConnection;

typedef struct Sdp {
    L2cConfig config;
    SdpConnection connections[SDP_CONNECTIONS];
    SdpDatabase database;
    L2cCallbacks callbacks;
    u16 maxAnswerSize;
    u16 maxRecords;
    u8 traceLevel;
} Sdp;

extern Sdp gSdp;

void sdp_init(void);
SdpConnection* sdp_conn_originate(u8* address);
void sdp_disconnect(SdpConnection* connection, u16 reason);
void sdp_conn_timeout(SdpConnection* connection);

SdpRecord* sdp_db_service_search(SdpRecord* after, SdpUuidList* uuids);
SdpRecord* sdp_db_find_record(u32 handle);
SdpAttribute* sdp_db_find_attr_in_rec(SdpRecord* record, u16 first, u16 last);

void sdp_disc_connected(SdpConnection* connection);
void sdp_disc_server_rsp(SdpConnection* connection, BT_HDR* message);
void sdp_server_handle_client_req(SdpConnection* connection, BT_HDR* message);

SdpConnection* sdpu_find_ccb_by_cid(u16 channel);
SdpConnection* sdpu_allocate_ccb(void);
void sdpu_release_ccb(SdpConnection* connection);
u8* sdpu_build_attrib_seq(u8* data, u16* ids, u16 count);
u8* sdpu_build_attrib_entry(u8* data, SdpAttribute* attribute);
void sdpu_build_n_send_error(SdpConnection* connection, u16 transaction, u16 error, char* text);
u8* sdpu_extract_uid_seq(u8* data, u16 size, SdpUuidList* list);
u8* sdpu_extract_attr_seq(u8* data, u16 size, SdpRangeList* list);
u8* sdpu_get_len_from_type(u8* data, u8 descriptor, u32* size);
u8 sdpu_is_base_uuid(u8* uuid);
u8 sdpu_compare_uuid_arrays(u8* a, u32 sizeA, u8* b, u16 sizeB);
u8 sdpu_compare_uuid_with_attr(SdpUuid* uuid, SdpFoundAttribute* attribute);
void sdpu_sort_attr_list(u16 count, SdpSearch* search);

#ifdef __cplusplus
}
#endif

#endif
