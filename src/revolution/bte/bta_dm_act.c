#include "revolution/bte_app.h"
#include "revolution/bte_commands.h"
#include "revolution/bte_l2cap.h"

#include <string.h>

// What each step of our device and of the search of others does

#define DISABLE_DELAY 1000
#define DISABLE_TIME 5000
#define SEARCH_SIZE 250
#define LINK_IDLE_TIME 2
#define NO_IDLE_TIME 0xFFFF
#define MAX_PAGE_TIME 30000

#define SIGNAL_STRENGTH 1
#define SIGNAL_QUALITY 2

#define ANSWER_ALWAYS 0
#define ANSWER_NO 2

#define ROLE_MASTER 0
#define ROLE_SLAVE 1

#define NO_SCATTERNET 0
#define PARTIAL_SCATTERNET 1

#define SERVICE_MASK(service) (1 << (service))

#define COPY_CLASS(dst, src)                                                                                           \
    do {                                                                                                               \
        ((u8*)(dst))[0] = ((u8*)(src))[0];                                                                             \
        ((u8*)(dst))[1] = ((u8*)(src))[1];                                                                             \
        ((u8*)(dst))[2] = ((u8*)(src))[2];                                                                             \
    } while (FALSE)

static void OnDisableTime(BtTimer* timer);
static void OnSearchTime(BtTimer* timer);
static void FindServices(BD_ADDR address);
static void DiscoverNext(void);
static void OnServices(u16 result);
static void OnFound(BtmInquiryResult* found);
static void OnInquiryEnd(void* result);
static void OnNameSeen(BD_ADDR address, DEV_CLASS deviceClass, BtmName name);
static void OnName(BtmRemoteName* name);
static void OnDiscoveredName(BtmRemoteName* name);
static void StartNameTimer(void);
static void StopNameTimer(void);
static void SendNoName(u8* address);
static u8 OnAuthorize(BD_ADDR address, DEV_CLASS deviceClass, BtmName name, u8* service, u8 id, u8 isOut);
static void OnPinName(void* result);
static u8 OnPin(BD_ADDR address, DEV_CLASS deviceClass, BtmName name);
static u8 OnKeyRequest(BD_ADDR address, LINK_KEY key);
static u8 OnKey(BD_ADDR address, DEV_CLASS deviceClass, BtmName name, u8* key, u8 type);
static u8 OnAuthenticated(BD_ADDR address, DEV_CLASS deviceClass, BtmName name, int result);
static void OnLocalAddress(void* address);
static void OnSignalTime(BtTimer* timer);
static void OnLinkChange(BD_ADDR address, DEV_CLASS deviceClass, BD_NAME name, BD_FEATURES features, u8 isNew);
static void OnLinksDown(BtTimer* timer);
static void OnSignal(BtmSignal* signal);
static void OnQuality(BtmQuality* quality);
static u8 OnCompress(BD_ADDR address, int a, int b, int c, int d, int e, int f, u8** pool, u32* size);
static void InitCompress(void);
static void OnCompressConnection(u8 status, u8 id, u8 app, BD_ADDR address);
static void OnRoleConnection(u8 status, u8 id, u8 app, BD_ADDR address);
static char* GetName(void);

// The services of this layer, in the numbers of the standard
const u16 bta_service_id_to_uuid_lkup_tbl[DM_MAX_SERVICE] = {
    0x1200,
    0x1101,
    0x1103,
    0x1111,
    0x1102,
    0x1108,
    0x111E,
    0x1105,
    0x1106,
    0x1109,
    0x1110,
    0x1104,
    0x1118,
    0x111B,
    0x1115,
    0x1116,
    0x1117,
    0x112D,
    0x110B,
    0x110E,
    0x1124,
    0x1304,
    0x112F,
};

// The same, in the numbers of the manager
const u32 bta_service_id_to_btm_srv_id_lkup_tbl[DM_MAX_SERVICE] = {
    0, 1, 3, 11, 2, 12, 29, 6, 7, 9, 10, 4, 22, 35, 25, 27, 26, 40, 37, 39, 32, 37, 44,
};

const BtmSecurityCallbacks gDmSecurity = {
    &OnAuthorize, &OnPin, &OnKey, &OnKeyRequest, &OnAuthenticated, NULL,
};

static DmService sCompressed[DM_SERVICES];

void bta_dm_enable(DmMessage* message) {
    DEV_CLASS deviceClass;

    memset(&gDmSearch, 0, sizeof(gDmSearch));
    memset(&gDmServices, 0, sizeof(gDmServices));
    memcpy(deviceClass, gDmConfig.deviceClass, DEV_CLASS_LEN);
    BTM_SetDeviceClass(deviceClass);
    gDm.callback = message->enable.callback;
    BTM_SecRegister((BtmSecurityCallbacks*)&gDmSecurity);
    BTM_SetDefaultLinkSuperTout(gDmConfig.linkTimeout);
    BTM_WritePageTimeout(gDmConfig.pageTimeout);
    BTM_SetDefaultLinkPolicy(gDmConfig.policy);
    BTM_AclRegisterForChanges(&OnLinkChange);
    BTM_ReadLocalDeviceAddr(&OnLocalAddress);
    bta_sys_rm_register(&OnRoleConnection);
    bta_sys_compress_register(&OnCompressConnection);
    bta_dm_init_pm();
    InitCompress();
    WBT_ExtCreateRecord();
}

void bta_dm_disable(DmMessage* message) {
    L2CA_SetIdleTimeoutByBdAddr((u8*)BT_BD_ANY, 0);
    bta_sys_disable();
    BTM_SetDiscoverability(0, 0, 0);
    BTM_SetConnectability(0, 0, 0);
    bta_dm_disable_pm();
    if (BTM_GetNumAclLinks() == 0) {
        gDm.disableTimer.callback = &OnLinksDown;
        bta_sys_start_timer(&gDm.disableTimer, 0, DISABLE_DELAY);
    } else {
        gDm.isDisabling = TRUE;
        gDm.disableTimer.callback = &OnDisableTime;
        bta_sys_start_timer(&gDm.disableTimer, 0, DISABLE_TIME);
    }
}

// The links did not close by themselves
static void OnDisableTime(BtTimer* timer) {
    u8 i;

    BTA_LOG(EVENT, LogMsg_0(BTA_TRACE | BT_TRACE_EVENT, " bta_dm_disable_timer_cback  "));
    if (BTM_GetNumAclLinks() != 0 && !gDm.mustKeepLinks) {
        for (i = 0; i < gDm.links.count; i++) {
            btm_remove_acl(gDm.links.links[i].address);
        }
    } else {
        gDm.isDisabling = FALSE;
        gDm.callback(BTA_DM_DISABLE_EVT, NULL);
    }
}

void bta_dm_set_dev_name(DmMessage* message) {
    BTM_SetLocalDeviceName(message->setName.name);
}

void bta_dm_set_visibility(DmMessage* message) {
    BTM_SetDiscoverability((u8)message->setVisibility.discoverable, 0, 0);
    BTM_SetConnectability((u8)message->setVisibility.connectable, 0, 0);
}

void bta_dm_bond(DmMessage* message) {
    u32 trusted[BTM_TRUST_WORDS];
    u32* current;

    current = btm_read_trusted_mask(message->bond.address);
    if (current) {
        memcpy(trusted, current, sizeof(trusted));
    } else {
        memset(trusted, 0, sizeof(trusted));
    }
    BTM_SecBond(message->bond.address, message->bond.size, message->bond.pin, trusted);
}

void bta_dm_pin_reply(DmMessage* message) {
    u32 trusted[BTM_TRUST_WORDS];
    u32* current;

    current = btm_read_trusted_mask(message->pinReply.address);
    if (current) {
        memcpy(trusted, current, sizeof(trusted));
    } else {
        memset(trusted, 0, sizeof(trusted));
    }
    if (message->pinReply.isAccepted) {
        BTM_PINCodeReply(message->pinReply.address, BTM_OK, message->pinReply.size, message->pinReply.pin, trusted);
    } else {
        BTM_PINCodeReply(message->pinReply.address, BTM_NO_PERMISSION, 0, NULL, trusted);
    }
}

void bta_dm_auth_reply(DmMessage* message) {
    u32 trusted[BTM_TRUST_WORDS];
    u8 word = 0;
    u32* current;

    current = btm_read_trusted_mask(message->authorizeReply.address);
    if (current) {
        memcpy(trusted, current, sizeof(trusted));
    } else {
        memset(trusted, 0, sizeof(trusted));
    }
    if (message->authorizeReply.answer != ANSWER_NO) {
        if (message->authorizeReply.answer == ANSWER_ALWAYS) {
            if (message->authorizeReply.service <= DM_MAX_SERVICE) {
                word = bta_service_id_to_btm_srv_id_lkup_tbl[message->authorizeReply.service] / 32;
                trusted[word] |=
                    1 << (bta_service_id_to_btm_srv_id_lkup_tbl[message->authorizeReply.service] - word * 32);
            }
        }
        BTM_DeviceAuthorized(message->authorizeReply.address, BTM_OK, trusted);
    } else {
        BTM_DeviceAuthorized(message->authorizeReply.address, BTM_NO_PERMISSION, trusted);
    }
}

void bta_dm_search_start(DmMessage* message) {
    BTM_ClearInqDb(NULL);
    gDmSearch.callback = message->search.callback;
    gDmSearch.services = message->search.services;
    BTM_StartInquiry((BtmInquiryParams*)&message->search.inquiry, (BtmCallback)&OnFound, &OnInquiryEnd);
}

void bta_dm_search_cancel(DmMessage* message) {
    DmMessage* next;

    BTM_ClearInqDb(NULL);
    if (BTM_IsInquiryActive()) {
        BTM_CancelInquiry();
        bta_dm_search_cancel_notify(NULL);
        if ((next = GKI_getbuf(sizeof(*next))) != NULL) {
            next->header.event = DM_EVENT_SEARCH_DONE;
            bta_sys_sendmsg(next);
        }
    } else if (!gDmSearch.services) {
        BTM_CancelRemoteDeviceName();
    }
}

void bta_dm_discover(DmMessage* message) {
    gDmSearch.callback = message->discover.callback;
    gDmSearch.services = message->discover.services;
    gDmSearch.servicesLeft = gDmSearch.services;
    gDmSearch.serviceIndex = 0;
    gDmSearch.servicesFound = 0;
    gDmSearch.name[0] = '\0';
    BTM_SecAddRmtNameNotifyCallback(&OnNameSeen);
    bdcpy(gDmSearch.address, message->discover.address);
    if (gDmSearch.services) {
        FindServices(gDmSearch.address);
    } else {
        StartNameTimer();
        if (BTM_ReadRemoteDeviceName(gDmSearch.address, (BtmCallback)&OnDiscoveredName) != BTM_STARTED) {
            StopNameTimer();
            SendNoName(gDmSearch.address);
        }
    }
}

// Then the services, or only the names, of each device
void bta_dm_inq_cmpl(DmMessage* message) {
    DmMessage* next;
    tBTA_DM_SEARCH result;
    u8 isDone = TRUE;
    tBTA_DM_DISC_RES found;

    if ((gDmSearch.info = BTM_InqDbFirst()) != NULL) {
        isDone = FALSE;
        if (gDmSearch.services) {
            if (BTM_IsAclConnectionUp(gDmSearch.info->result.address)) {
                gDmSearch.mustWait = FALSE;
            } else {
                gDmSearch.mustWait = TRUE;
            }
            gDmSearch.hasResults = FALSE;
            BTM_SecAddRmtNameNotifyCallback(&OnNameSeen);
            gDmSearch.serviceIndex = 0;
            gDmSearch.servicesFound = 0;
            gDmSearch.servicesLeft = gDmSearch.services;
            gDmSearch.name[0] = '\0';
            bdcpy(gDmSearch.address, gDmSearch.info->result.address);
            FindServices(gDmSearch.info->result.address);
        } else {
            isDone = TRUE;
            for (; gDmSearch.info; gDmSearch.info = BTM_InqDbNext(gDmSearch.info)) {
                if (gDmSearch.info->isNameKnown) {
                    bdcpy(found.bd_addr, gDmSearch.info->result.address);
                    found.bd_name[0] = '\0';
                    found.services = 0;
                    gDmSearch.callback(BTA_DM_DISC_RES_EVT, (tBTA_DM_SEARCH*)&found);
                } else {
                    StartNameTimer();
                    if (BTM_ReadRemoteDeviceName(gDmSearch.info->result.address, (BtmCallback)&OnName) != BTM_STARTED) {
                        StopNameTimer();
                        SendNoName(gDmSearch.info->result.address);
                    }
                    isDone = FALSE;
                    break;
                }
            }
        }
    }
    if (isDone) {
        gDmSearch.services = 0;
        if ((next = GKI_getbuf(sizeof(*next))) != NULL) {
            next->header.event = DM_EVENT_SEARCH_DONE;
            bta_sys_sendmsg(next);
        }
    }
    result.inq_cmpl.num_resps = message->inquiryDone.count;
    gDmSearch.callback(BTA_DM_INQ_CMPL_EVT, &result);
}

void bta_dm_rmt_name(DmMessage* message) {
    DmMessage* next;
    u8 isDone = TRUE;
    tBTA_DM_DISC_RES found;

    while ((gDmSearch.info = BTM_InqDbNext(gDmSearch.info)) != NULL) {
        if (gDmSearch.info->isNameKnown) {
            bdcpy(found.bd_addr, gDmSearch.info->result.address);
            found.bd_name[0] = '\0';
            found.services = 0;
            gDmSearch.callback(BTA_DM_DISC_RES_EVT, (tBTA_DM_SEARCH*)&found);
        } else {
            StartNameTimer();
            if (BTM_ReadRemoteDeviceName(gDmSearch.info->result.address, (BtmCallback)&OnName) != BTM_STARTED) {
                StopNameTimer();
                SendNoName(gDmSearch.info->result.address);
            }
            isDone = FALSE;
            break;
        }
    }
    if (isDone) {
        if ((next = GKI_getbuf(sizeof(*next))) != NULL) {
            next->header.event = DM_EVENT_SEARCH_DONE;
            bta_sys_sendmsg(next);
        }
    }
    gDmSearch.callback(BTA_DM_DISC_RES_EVT, &message->result.result);
}

void bta_dm_disc_rmt_name(DmMessage* message) {
    DmMessage* next;

    if ((next = GKI_getbuf(sizeof(*next))) != NULL) {
        next->header.event = DM_EVENT_SEARCH_DONE;
        bta_sys_sendmsg(next);
    }
    message->result.result.disc_res.services = 0;
    gDmSearch.callback(BTA_DM_DISC_RES_EVT, &message->result.result);
}

void bta_dm_sdp_result(DmMessage* message) {
    SdpFoundRecord* record = NULL;
    DmMessage* next;
    u8 isFound = FALSE;
    u16 service;

    if (message->services.result == SDP_OK || message->services.result == SDP_NO_MATCH ||
        message->services.result == SDP_DATABASE_FULL) {
        service = bta_service_id_to_uuid_lkup_tbl[gDmSearch.serviceIndex - 1];
        if (message->services.result == SDP_DATABASE_FULL ||
            ((record = SDP_FindServiceInDb(gDmSearch.search, service, record)) != NULL)) {
            if (service == SDP_CLASS_DEVICE_INFO) {
                if (record) {
                    if (SDP_FindAttributeInRec(record, SDP_ATTRIBUTE_STACK_VERSION)) {
                        isFound = TRUE;
                    }
                }
            } else {
                isFound = TRUE;
            }
            if (isFound) {
                gDmSearch.servicesFound |= SERVICE_MASK(gDmSearch.serviceIndex - 1);
            }
        }
        GKI_freebuf(gDmSearch.search);
        gDmSearch.search = NULL;
        if (gDmSearch.servicesLeft) {
            FindServices(gDmSearch.address);
        } else {
            BTM_SecDeleteRmtNameNotifyCallback(&OnNameSeen);
            if ((next = GKI_getbuf(sizeof(*next))) != NULL) {
                next->header.event = DM_EVENT_RESULT;
                next->result.result.disc_res.result = BTA_SUCCESS;
                next->result.result.disc_res.services = gDmSearch.servicesFound;
                bdcpy(next->result.result.disc_res.bd_addr, gDmSearch.address);
                strncpy((char*)next->result.result.disc_res.bd_name, GetName(), DM_NAME_SIZE);
                bta_sys_sendmsg(next);
            }
        }
    } else {
        if (message->services.result == SDP_CONNECT_FAILED || message->services.result == SDP_CONNECT_REJECTED ||
            message->services.result == SDP_SECURITY_FAILED) {
            gDmSearch.mustWait = FALSE;
        }
        GKI_freebuf(gDmSearch.search);
        gDmSearch.search = NULL;
        BTM_SecDeleteRmtNameNotifyCallback(&OnNameSeen);
        if ((next = GKI_getbuf(sizeof(*next))) != NULL) {
            next->header.event = DM_EVENT_RESULT;
            next->result.result.disc_res.result = BTA_FAILURE;
            next->result.result.disc_res.services = gDmSearch.servicesFound;
            bdcpy(next->result.result.disc_res.bd_addr, gDmSearch.address);
            strncpy((char*)next->result.result.disc_res.bd_name, GetName(), DM_NAME_SIZE);
            bta_sys_sendmsg(next);
        }
    }
}

void bta_dm_search_cmpl(DmMessage* message) {
    gDmSearch.callback(BTA_DM_DISC_CMPL_EVT, NULL);
}

void bta_dm_disc_result(DmMessage* message) {
    DmMessage* next;

    gDmSearch.callback(BTA_DM_DISC_RES_EVT, &message->result.result);
    if ((next = GKI_getbuf(sizeof(*next))) != NULL) {
        next->header.event = DM_EVENT_SEARCH_DONE;
        bta_sys_sendmsg(next);
    }
}

void bta_dm_search_result(DmMessage* message) {
    if (message->result.result.disc_res.services) {
        gDmSearch.callback(BTA_DM_DISC_RES_EVT, &message->result.result);
    }
    if (!gDmSearch.mustWait) {
        gDmSearch.mustWait = FALSE;
        DiscoverNext();
    } else {
        // The link must close before the next one
        gDmSearch.hasResults = TRUE;
        gDmSearch.searchTimer.callback = &OnSearchTime;
        bta_sys_start_timer(&gDmSearch.searchTimer, 0, 1000 * (LINK_IDLE_TIME + 1));
    }
}

static void OnSearchTime(BtTimer* timer) {
    BTA_LOG(EVENT, LogMsg_0(BTA_TRACE | BT_TRACE_EVENT, " bta_dm_search_timer_cback  "));
    gDmSearch.mustWait = FALSE;
    DiscoverNext();
}

void bta_dm_free_sdp_db(DmMessage* message) {
    if (gDmSearch.search) {
        GKI_freebuf(gDmSearch.search);
        gDmSearch.search = NULL;
    }
}

void bta_dm_queue_search(DmMessage* message) {
    gDmSearch.queue = GKI_getbuf(sizeof(gDmSearch.queue->search));
    memcpy(&gDmSearch.queue->search, &message->search, sizeof(gDmSearch.queue->search));
}

void bta_dm_queue_disc(DmMessage* message) {
    gDmSearch.queue = GKI_getbuf(sizeof(gDmSearch.queue->discover));
    memcpy(gDmSearch.queue, message, sizeof(gDmSearch.queue->discover));
}

void bta_dm_search_clear_queue(DmMessage* message) {
    if (gDmSearch.queue) {
        GKI_freebuf(gDmSearch.queue);
        gDmSearch.queue = NULL;
    }
}

void bta_dm_search_cancel_cmpl(DmMessage* message) {
    if (gDmSearch.queue) {
        bta_sys_sendmsg(gDmSearch.queue);
        gDmSearch.queue = NULL;
    }
}

void bta_dm_search_cancel_transac_cmpl(DmMessage* message) {
    if (gDmSearch.search) {
        GKI_freebuf(gDmSearch.search);
        gDmSearch.search = NULL;
    }
    bta_dm_search_cancel_notify(NULL);
}

void bta_dm_search_cancel_notify(DmMessage* message) {
    gDmSearch.callback(BTA_DM_SEARCH_CANCEL_CMPL_EVT, NULL);
}

// Asks for one service at a time
static void FindServices(BD_ADDR address) {
    SdpUuid uuid;
    u16 attributes[] = {SDP_ATTRIBUTE_CLASSES, SDP_ATTRIBUTE_STACK_VERSION};
    u16 count = 1;
    DmMessage* next;

    while (gDmSearch.serviceIndex < DM_MAX_SERVICE) {
        if (gDmSearch.servicesLeft & SERVICE_MASK(gDmSearch.serviceIndex)) {
            if ((gDmSearch.search = GKI_getbuf(SEARCH_SIZE)) != NULL) {
                gDmSearch.servicesLeft &= ~SERVICE_MASK(gDmSearch.serviceIndex);
                uuid.size = sizeof(uuid.value.uuid16);
                uuid.value.uuid16 = bta_service_id_to_uuid_lkup_tbl[gDmSearch.serviceIndex];
                if (uuid.value.uuid16 == SDP_CLASS_DEVICE_INFO) {
                    count = 2;
                }
                SDP_InitDiscoveryDb(gDmSearch.search, SEARCH_SIZE, 1, &uuid, count, attributes);
                if (!SDP_ServiceSearchAttributeRequest(address, gDmSearch.search, &OnServices)) {
                    GKI_freebuf(gDmSearch.search);
                    gDmSearch.search = NULL;
                    gDmSearch.serviceIndex = DM_MAX_SERVICE;
                } else {
                    gDmSearch.serviceIndex++;
                    return;
                }
            }
        }
        gDmSearch.serviceIndex++;
    }
    if (gDmSearch.serviceIndex >= DM_MAX_SERVICE) {
        if ((next = GKI_getbuf(sizeof(*next))) != NULL) {
            next->header.event = DM_EVENT_RESULT;
            next->result.result.disc_res.services = gDmSearch.servicesFound;
            bdcpy(next->result.result.disc_res.bd_addr, gDmSearch.address);
            strncpy((char*)next->result.result.disc_res.bd_name, GetName(), DM_NAME_SIZE);
            bta_sys_sendmsg(next);
        }
    }
}

static void DiscoverNext(void) {
    DmMessage* next;

    if ((gDmSearch.info = BTM_InqDbNext(gDmSearch.info)) != NULL) {
        if (BTM_IsAclConnectionUp(gDmSearch.info->result.address)) {
            gDmSearch.mustWait = FALSE;
        } else {
            gDmSearch.mustWait = TRUE;
        }
        gDmSearch.hasResults = FALSE;
        BTM_SecAddRmtNameNotifyCallback(&OnNameSeen);
        gDmSearch.serviceIndex = 0;
        gDmSearch.servicesFound = 0;
        gDmSearch.name[0] = '\0';
        gDmSearch.servicesLeft = gDmSearch.services;
        bdcpy(gDmSearch.address, gDmSearch.info->result.address);
        FindServices(gDmSearch.info->result.address);
    } else {
        gDmSearch.services = 0;
        if ((next = GKI_getbuf(sizeof(*next))) != NULL) {
            next->header.event = DM_EVENT_SEARCH_DONE;
            bta_sys_sendmsg(next);
        }
    }
}

static void OnServices(u16 result) {
    DmServices* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        message->header.event = DM_EVENT_SERVICES;
        message->result = result;
        bta_sys_sendmsg(message);
    }
}

static void OnFound(BtmInquiryResult* found) {
    tBTA_DM_SEARCH result;
    BtmInquiryInfo* info;

    bdcpy(result.inq_res.bd_addr, found->address);
    memcpy(result.inq_res.dev_class, found->deviceClass, DEV_CLASS_LEN);
    result.inq_res.rssi = found->rssi;
    if ((info = BTM_InqDbRead(found->address)) != NULL) {
        result.inq_res.remt_name_not_required = FALSE;
    }
    gDmSearch.callback(BTA_DM_INQ_RES_EVT, &result);
    if (info) {
        info->isNameKnown = result.inq_res.remt_name_not_required;
    }
}

static void OnInquiryEnd(void* result) {
    DmMessage* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        message->inquiryDone.header.event = DM_EVENT_INQUIRY_DONE;
        message->inquiryDone.count = ((BtmInquiryEnd*)result)->count;
        bta_sys_sendmsg(message);
    }
}

static void OnNameSeen(BD_ADDR address, DEV_CLASS deviceClass, BtmName name) {
    strncpy((char*)gDmSearch.name, (char*)name, DM_NAME_SIZE - 1);
    BTM_SecDeleteRmtNameNotifyCallback(&OnNameSeen);
}

static void OnName(BtmRemoteName* name) {
    DmResult* message;

    StopNameTimer();
    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        bdcpy(message->result.disc_res.bd_addr, gDmSearch.info->result.address);
        strncpy((char*)message->result.disc_res.bd_name, (char*)name->name, DM_NAME_SIZE);
        message->header.event = DM_EVENT_NAME;
        bta_sys_sendmsg(message);
    }
}

static void OnDiscoveredName(BtmRemoteName* name) {
    DmResult* message;

    StopNameTimer();
    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        bdcpy(message->result.disc_res.bd_addr, gDmSearch.address);
        strncpy((char*)message->result.disc_res.bd_name, (char*)name->name, DM_NAME_SIZE);
        message->header.event = DM_EVENT_NAME;
        bta_sys_sendmsg(message);
    }
}

static void StartNameTimer(void) {
    if (gBtm.controller.pageTimeout < MAX_PAGE_TIME) {
        bta_sys_start_timer(&gDmSearch.nameTimer, DM_EVENT_NAME_CANCELLED, gBtm.controller.pageTimeout + 100);
    }
}

static void StopNameTimer(void) {
    bta_sys_stop_timer(&gDmSearch.nameTimer);
}

static void SendNoName(u8* address) {
    DmResult* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        bdcpy(message->result.disc_res.bd_addr, address);
        message->result.disc_res.bd_name[0] = '\0';
        message->header.event = DM_EVENT_NAME;
        bta_sys_sendmsg(message);
    }
}

void bta_dm_cancel_rmt_name(DmMessage* message) {
    BTM_CancelRemoteDeviceName();
}

static u8 OnAuthorize(BD_ADDR address, DEV_CLASS deviceClass, BtmName name, u8* service, u8 id, u8 isOut) {
    tBTA_DM_SEC event;
    u8 i = 1;

    bdcpy(event.authorize.bd_addr, address);
    strncpy((char*)event.authorize.bd_name, (char*)name, DM_NAME_SIZE);
    while (i <= DM_MAX_SERVICE) {
        if (bta_service_id_to_btm_srv_id_lkup_tbl[i] == id) {
            event.authorize.service = i;
            break;
        }
        i++;
    }
    if (gDm.callback && i <= DM_MAX_SERVICE) {
        gDm.callback(BTA_DM_AUTHORIZE_EVT, &event);
        return BTM_STARTED;
    } else {
        return BTM_NO_PERMISSION;
    }
}

static void OnPinName(void* result) {
    BtmRemoteName* name = result;
    tBTA_DM_SEC event;
    u32 size;

    bdcpy(event.pin_req.bd_addr, gDm.pinAddress);
    COPY_CLASS(event.pin_req.dev_class, gDm.pinClass);
    if (name && name->status == BTM_OK) {
        size = name->size < DM_NAME_SIZE ? name->size : DM_NAME_SIZE;
        memcpy(event.pin_req.bd_name, name->name, size);
        event.pin_req.bd_name[DM_NAME_SIZE] = '\0';
    } else {
        event.pin_req.bd_name[0] = '\0';
    }
    gDm.callback(BTA_DM_PIN_REQ_EVT, &event);
}

// The application gets the name too: when it is not known, it is asked for first
static u8 OnPin(BD_ADDR address, DEV_CLASS deviceClass, BtmName name) {
    tBTA_DM_SEC event;

    if (!gDm.callback) {
        return BTM_NO_PERMISSION;
    }
    if (name[0] == '\0') {
        bdcpy(gDm.pinAddress, address);
        COPY_CLASS(gDm.pinClass, deviceClass);
        if (BTM_ReadRemoteDeviceName(address, OnPinName) == BTM_STARTED) {
            return BTM_STARTED;
        }
        BTA_LOG(WARNING, LogMsg_0(BTA_TRACE | BT_TRACE_WARNING,
            " bta_dm_pin_cback() -> Failed to start Remote Name Request  "));
    }
    bdcpy(event.pin_req.bd_addr, address);
    COPY_CLASS(event.pin_req.dev_class, deviceClass);
    strncpy((char*)event.pin_req.bd_name, (char*)name, DM_NAME_SIZE);
    event.pin_req.bd_name[DM_NAME_SIZE] = '\0';
    gDm.callback(BTA_DM_PIN_REQ_EVT, &event);
    return BTM_STARTED;
}

static u8 OnKeyRequest(BD_ADDR address, LINK_KEY key) {
    return BTM_NO_PERMISSION;
}

static u8 OnKey(BD_ADDR address, DEV_CLASS deviceClass, BtmName name, u8* key, u8 type) {
    tBTA_DM_SEC event;

    bdcpy(event.auth_cmpl.bd_addr, address);
    memcpy(event.auth_cmpl.bd_name, name, DM_NAME_SIZE - 1);
    event.auth_cmpl.bd_name[DM_NAME_SIZE - 1] = '\0';
    memcpy(event.auth_cmpl.key, key, LINK_KEY_LEN);
    event.auth_cmpl.key_present = TRUE;
    event.auth_cmpl.success = TRUE;
    if (gDm.callback) {
        gDm.callback(BTA_DM_AUTH_CMPL_EVT, &event);
    }
    return BTM_STARTED;
}

static u8 OnAuthenticated(BD_ADDR address, DEV_CLASS deviceClass, BtmName name, int result) {
    tBTA_DM_SEC event;

    if (result != BTM_OK) {
        bdcpy(event.auth_cmpl.bd_addr, address);
        memcpy(event.auth_cmpl.bd_name, name, DM_NAME_SIZE - 1);
        event.auth_cmpl.bd_name[DM_NAME_SIZE - 1] = '\0';
        event.auth_cmpl.success = FALSE;
        event.auth_cmpl.key_present = FALSE;
        if (gDm.callback) {
            gDm.callback(BTA_DM_AUTH_CMPL_EVT, &event);
        }
    }
    return BTM_OK;
}

static void OnLocalAddress(void* address) {
    if (gDm.callback) {
        gDm.callback(BTA_DM_ENABLE_EVT, (tBTA_DM_SEC*)address);
    }
}

void bta_dm_signal_strength(DmMessage* message) {
    if (message->signal.isStart) {
        gDm.signalMask = message->signal.mask;
        gDm.signalPeriod = message->signal.period;
        OnSignalTime(NULL);
    } else {
        bta_sys_stop_timer(&gDm.signalTimer);
    }
}

static void OnSignalTime(BtTimer* timer) {
    u8 i;

    if (gDm.signalMask & SIGNAL_STRENGTH) {
        for (i = 0; i < gDm.links.count; i++) {
            BTM_ReadRSSI(gDm.links.links[i].address, (BtmCallback)OnSignal);
        }
    }
    if (gDm.signalMask & SIGNAL_QUALITY) {
        for (i = 0; i < gDm.links.count; i++) {
            BTM_ReadLinkQuality(gDm.links.links[i].address, (BtmCallback)OnQuality);
        }
    }
    if (gDm.signalPeriod) {
        gDm.signalTimer.callback = &OnSignalTime;
        bta_sys_start_timer(&gDm.signalTimer, 0, 1000 * gDm.signalPeriod);
    }
}

static void OnLinkChange(BD_ADDR address, DEV_CLASS deviceClass, BD_NAME name, BD_FEATURES features, u8 isNew) {
    DmLinkChanged* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        bdcpy(message->address, address);
        message->isNew = isNew;
        message->header.event = DM_EVENT_LINK_CHANGED;
        bta_sys_sendmsg(message);
    }
}

void bta_dm_acl_change(DmMessage* message) {
    u8 i;
    tBTA_DM_SEC event;
    u8 isNew = message->linkChanged.isNew;
    u8* address = message->linkChanged.address;

    if (isNew) {
        for (i = 0; i < gDm.links.count; i++) {
            if (bdcmp(gDm.links.links[i].address, address) == 0) {
                break;
            }
        }
        if (i == gDm.links.count) {
            bdcpy(gDm.links.links[gDm.links.count].address, address);
            gDm.links.count++;
        }
        gDm.links.links[i].state = DM_LINK_CONNECTED;
        gDm.links.links[i].role = DM_ROLE_ANY;
        bdcpy(event.link_up.bd_addr, address);
        gDm.callback(BTA_DM_LINK_UP_EVT, &event);
    } else {
        for (i = 0; i < gDm.links.count; i++) {
            if (bdcmp(gDm.links.links[i].address, address) == 0) {
                for (; i < gDm.links.count; i++) {
                    memcpy(&gDm.links.links[i], &gDm.links.links[i + 1], sizeof(gDm.links.links[i]));
                }
                break;
            }
        }
        gDm.links.count--;
        if (gDmSearch.mustWait && bdcmp(gDmSearch.address, address) == 0) {
            gDmSearch.mustWait = FALSE;
            if (gDmSearch.hasResults) {
                BTA_LOG(EVENT, LogMsg_0(BTA_TRACE | BT_TRACE_EVENT, " timer stopped  "));
                bta_sys_stop_timer(&gDmSearch.searchTimer);
                DiscoverNext();
            }
        }
        if (gDm.isDisabling) {
            if (!BTM_GetNumAclLinks()) {
                gDm.isDisabling = FALSE;
                bta_sys_stop_timer(&gDm.disableTimer);
                gDm.disableTimer.callback = &OnLinksDown;
                bta_sys_start_timer(&gDm.disableTimer, 0, DISABLE_DELAY);
            }
        }
        bdcpy(event.link_down.bd_addr, address);
        event.link_down.status = btm_get_acl_disc_reason_code();
        gDm.callback(BTA_DM_LINK_DOWN_EVT, &event);
    }
}

static void OnLinksDown(BtTimer* timer) {
    gDm.callback(BTA_DM_DISABLE_EVT, NULL);
}

static void OnSignal(BtmSignal* signal) {
    tBTA_DM_SIG_STRENGTH result;

    if (signal->status == BTM_OK) {
        bdcpy(result.bd_addr, signal->address);
        result.mask = SIGNAL_STRENGTH;
        result.rssi_value = signal->strength;
        gDm.callback(BTA_DM_SIG_STRENGTH_EVT, (tBTA_DM_SEC*)&result);
    }
}

static void OnQuality(BtmQuality* quality) {
    tBTA_DM_SIG_STRENGTH result;

    if (quality->status == BTM_OK) {
        bdcpy(result.bd_addr, quality->address);
        result.mask = SIGNAL_QUALITY;
        result.link_quality_value = quality->quality;
        gDm.callback(BTA_DM_SIG_STRENGTH_EVT, (tBTA_DM_SEC*)&result);
    }
}

static u8 OnCompress(BD_ADDR address, int a, int b, int c, int d, int e, int f, u8** pool, u32* size) {
    u8 hasMemory = FALSE;
    int i;

    for (i = 0; i < DM_SERVICES; i++) {
        if (sCompressed[i].state == TRUE && bdcmp(sCompressed[i].address, address) == 0) {
            BTA_LOG(EVENT, LogMsg_1(BTA_TRACE | BT_TRACE_EVENT, "bta_dm_l2cap_server_compress_cback, BTA ID %d",
                sCompressed[i].id));
            hasMemory = bta_dm_co_get_compress_memory(sCompressed[i].id, pool, size);
            break;
        }
    }
    return hasMemory;
}

static void InitCompress(void) {
    memset(sCompressed, 0, sizeof(sCompressed));
    bta_sys_compress_register(&OnCompressConnection);
    L2CA_RegisterCompression(&OnCompress, 0);
}

static void OnCompressConnection(u8 status, u8 id, u8 app, BD_ADDR address) {
    u8 j;
    u8 k;
    u8 i;
    u8 isBlocked = FALSE;

    if (status == BTA_CONN_OPEN) {
        for (j = 1; j <= gDmCompress->app; j++) {
            if ((app == gDmCompress[j].app || DM_ANY_APP == gDmCompress[j].app) && id == gDmCompress[j].id &&
                gDmCompress[j].mask == 1) {
                // Some services do not live with the compression
                isBlocked = FALSE;
                for (k = 1; k <= gDmCompress->app; k++) {
                    if (gDmCompress[k].mask == 2) {
                        for (i = 0; i < gDmServices.count; i++) {
                            if (gDmServices.services[i].id == gDmCompress[k].id) {
                                isBlocked = TRUE;
                            }
                        }
                    }
                }
                if (isBlocked) {
                    return;
                }
                sCompressed[j - 1].app = app;
                sCompressed[j - 1].id = id;
                bdcpy(sCompressed[j - 1].address, address);
                sCompressed[j - 1].state = TRUE;
                BTA_LOG(EVENT, LogMsg_3(BTA_TRACE | BT_TRACE_EVENT,
                    "bta_dm_compress_cback open app_id %d, BTA id %d, state %d", sCompressed[j - 1].app,
                        sCompressed[j - 1].id, sCompressed[j - 1].state));
                break;
            }
        }
    } else if (status == BTA_CONN_CLOSE) {
        for (j = 1; j <= gDmCompress->app; j++) {
            if ((app == gDmCompress[j].app || DM_ANY_APP == gDmCompress[j].app) && id == gDmCompress[j].id) {
                sCompressed[j - 1].state = FALSE;
                BTA_LOG(EVENT, LogMsg_3(BTA_TRACE | BT_TRACE_EVENT,
                    "bta_dm_compress_cback close app_id %d, BTA id %d, state %d", sCompressed[j - 1].app,
                        sCompressed[j - 1].id, sCompressed[j - 1].state));
                break;
            }
        }
    }
}

static void OnRoleConnection(u8 status, u8 id, u8 app, BD_ADDR address) {
    u8 i;
    u8 j;
    u8 role;

    if (status == BTA_CONN_OPEN) {
        for (i = 0; i < gDm.links.count; i++) {
            if (bdcmp(gDm.links.links[i].address, address) == 0) {
                gDm.links.links[i].state = DM_LINK_CONNECTED;
                for (j = 1; j <= gDmRoles->app; j++) {
                    if ((app == gDmRoles[j].app || DM_ANY_APP == gDmRoles[j].app) && id == gDmRoles[j].id) {
                        role = gDmRoles[j].role;
                        if (role > gDm.links.links[i].role) {
                            gDm.links.links[i].role = role;
                        }
                        break;
                    }
                }
                break;
            }
        }
    }
}

static char* GetName(void) {
    char* name = gDmSearch.name;
    char* other;

    if (*name == '\0') {
        if ((other = BTM_SecReadDevName(gDmSearch.address)) != NULL) {
            name = other;
        }
    }
    return name;
}

void bta_dm_keep_acl(DmMessage* message) {
    gDm.mustKeepLinks = message->header.layer_specific;
    if (gDm.mustKeepLinks) {
        L2CA_SetIdleTimeoutByBdAddr((u8*)BT_BD_ANY, NO_IDLE_TIME);
        L2CA_SetIdleTimeout(0, NO_IDLE_TIME, TRUE);
    } else {
        L2CA_SetIdleTimeoutByBdAddr((u8*)BT_BD_ANY, LINK_IDLE_TIME);
        L2CA_SetIdleTimeout(0, LINK_IDLE_TIME, TRUE);
    }
}

void bta_dm_immediate_disable(void) {
    gDm.callback(BTA_DM_DISABLE_EVT, NULL);
}

void bta_dm_reset_complete(void* result) {
}

void bta_dm_send_hci_reset(DmMessage* message) {
    void* command;

    gBtaSystem.hasNoEvents = TRUE;
    if ((command = GKI_getpoolbuf(GKI_POOL_COMMAND)) != NULL) {
        btsnd_hcic_write_scan_enable(command, 0);
    }
    BTM_SendHciReset(&bta_dm_reset_complete);
}
