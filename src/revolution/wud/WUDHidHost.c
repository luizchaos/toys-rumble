#include "revolution/os.h"
#include "revolution/wud/WUDInternal.h"
#include "string.h"

#define APP_ID_REMOTE 3
#define SNIFF_INTERVAL 8

#define IsSimpleDevice(info) ((info)->pairing == WUD_PAIR_SIMPLE_KNOWN || (info)->pairing == WUD_PAIR_SIMPLE)
#define IsNotBoard(info) (!WUDIsLinkedWBC() || (WUDIsLinkedWBC() && IsRemoteName((info)->config.name)))

void WUDHidHostCallback(tBTA_HH_EVT event, tBTA_HH* data) {
    WUDControlBlock* wcb = &_wcb;
    WUDDevInfo* info;
    tBTA_HH_CONN* conn;
    tBTA_HH_CBDATA* closed;
    tBTA_HH_ACL_QUEUE_INFO* queues;
    int i;

    switch (event) {
        case BTA_HH_ENABLE_EVT:
            WUD_DEBUGPrint("BTA_HH_ENABLE_EVT\n");
            wcb->hidFlags |= 1;
            break;
        case BTA_HH_DISABLE_EVT:
            WUD_DEBUGPrint("BTA_HH_DISABLE_EVT\n");
            break;
        case BTA_HH_OPEN_EVT:
            conn = &data->conn;
            WUD_DEBUGPrint("BTA_HH_OPEN_EVT\n");
            WUD_DEBUGPrint("handle: %d, addr: " ADDRESS_FORMAT "\n", conn->handle, ADDRESS_ARGS(conn->bda));

            if (conn->status == BTA_HH_OK) {
                info = WUDiGetDiscoverDevice();
                if (CompareAddress(info->address, conn->bda) != 0) {
                    info = WUDiGetDevInfo(conn->bda);
                }

                switch (info->status) {
                    case WUD_DEV_AUTHENTICATED:
                        wcb->syncState = SYNC_REGISTER_DEVICE;
                        break;
                    case WUD_DEV_OPENING:
                        wcb->syncState = SYNC_COMPLETE;
                        break;
                }

                info->status = WUD_DEV_ACTIVE;
                info->handle = conn->handle;
                wcb->connectedCount++;

                info = WUDiGetDevInfo(conn->bda);
                if (info == NULL) {
                    info = WUDiGetDiscoverDevice();
                }

                WUDiSetDevAddrForHandle(conn->handle, info->address);
                WUDiSetQueueSizeForHandle(conn->handle, 0);
                WUDiSetNotAckNumForHandle(conn->handle, 0);

                if (IsSimpleDevice(info)) {
                    WUDiMoveTopSmpDevInfoPtr(info);
                } else if (IsNotBoard(info)) {
                    WUDiMoveTopStdDevInfoPtr(info);
                }

                WUDSetSniffMode(info->address, SNIFF_INTERVAL);

                if (wcb->connectCallback != NULL) {
                    wcb->connectCallback(info, TRUE);
                }
            } else {
                WUD_DEBUGPrint("error code: %d\n", conn->status);

                if (wcb->syncState != SYNC_IDLE) {
                    info = WUDiGetDiscoverDevice();

                    if (CompareAddress(conn->bda, info->address) == 0 && info->status == WUD_DEV_OPENING) {
                        // The remote no longer has the key of the last pairing
                        if (WUDiGetDevInfo(conn->bda) && conn->status == BTA_HH_ERR_AUTH_FAILED) {
                            WUDiRemoveDevice(conn->bda);
                            wcb->linkedCount--;
                        }

                        wcb->syncState = SYNC_ERROR;
                    }
                } else if (WUDiGetDevInfo(conn->bda) && conn->status == BTA_HH_ERR_AUTH_FAILED) {
                    info = WUDiGetDevInfo(conn->bda);
                    if (info != NULL) {
                        if (IsSimpleDevice(info)) {
                            WUDiMoveBottomSmpDevInfoPtr(info);
                        } else {
                            WUDiMoveBottomStdDevInfoPtr(info);
                        }
                    }

                    WUDiRemoveDevice(conn->bda);
                    wcb->linkedCount--;
                }
            }
            break;
        case BTA_HH_CLOSE_EVT:
            closed = &data->dev_status;
            WUD_DEBUGPrint("BTA_HH_CLOSE_EVT\n");
            wcb->connectedCount--;
            WUD_DEBUGPrint("device handle : %d   status = %d\n", closed->handle, closed->status);

            info = WUDiGetDevInfo(WUDiGetDevAddrForHandle(closed->handle));
            if (info != NULL) {
                if (IsSimpleDevice(info)) {
                    WUDiMoveTopOfDisconnectedSmpDevice(info);
                } else if (IsNotBoard(info)) {
                    WUDiMoveTopOfDisconnectedStdDevice(info);
                }
            }

            WUDiSetDevAddrForHandle(closed->handle, NULL);
            WUDiSetQueueSizeForHandle(closed->handle, 0);
            WUDiSetNotAckNumForHandle(closed->handle, 0);

            if (wcb->connectCallback != NULL) {
                wcb->connectCallback(info, FALSE);
            }
            break;
        case BTA_HH_ADD_DEV_EVT:
            conn = &data->dev_info;
            WUD_DEBUGPrint("BTA_HH_ADD_DEV_EVT\n");
            WUD_DEBUGPrint("result: %d, handle: %d, addr: " ADDRESS_FORMAT "\n", conn->status, conn->handle,
                           ADDRESS_ARGS(conn->bda));

            info = WUDiGetDevInfo(conn->bda);
            info->handle = conn->handle;
            WUDiSetDevAddrForHandle(conn->handle, info->address);
            WUDiSetQueueSizeForHandle(conn->handle, 0);
            WUDiSetNotAckNumForHandle(conn->handle, 0);
            break;
        case BTA_HH_RMV_DEV_EVT:
            conn = &data->dev_info;
            WUD_DEBUGPrint("BTA_HH_RMV_DEV_EVT\n");
            WUD_DEBUGPrint("result: %d, handle: %d, addr: " ADDRESS_FORMAT "\n", conn->status, conn->handle,
                           ADDRESS_ARGS(conn->bda));
            break;
        case BTA_HH_ACL_QUEUE_INFO_EVT:
            queues = &data->acl_queue_info;
            wcb->availableBuffers = queues->num_avail_buffs;
            wcb->totalBuffers = queues->num_buffs;

            if (wcb->linkedCount < queues->num_links) {
                OSReport("WARNING: link num count is modified.\n");
                wcb->linkedCount = queues->num_links;
            }

            for (i = 0; i < queues->num_links; i++) {
                if (queues->queue_info[i].handle < WUD_MAX_DEVICES) {
                    WUDiSetQueueSizeForHandle(queues->queue_info[i].handle, queues->queue_info[i].num_queued);
                    WUDiSetNotAckNumForHandle(queues->queue_info[i].handle, queues->queue_info[i].num_not_acked);
                }
            }
            break;
        case BTA_HH_SET_RPT_EVT:
            WUD_DEBUGPrint("BTA_HH_SET_RPT_EVT\n");
            break;
        case BTA_HH_GET_RPT_EVT:
            WUD_DEBUGPrint("BTA_HH_GET_RPT_EVT\n");
            break;
        case BTA_HH_SET_PROTO_EVT:
            WUD_DEBUGPrint("BTA_HH_SET_PROTO_EVT\n");
            break;
        case BTA_HH_GET_PROTO_EVT:
            WUD_DEBUGPrint("BTA_HH_GET_PROTO_EVT\n");
            break;
        case BTA_HH_SET_IDLE_EVT:
            WUD_DEBUGPrint("BTA_HH_SET_IDLE_EVT\n");
            break;
        case BTA_HH_GET_IDLE_EVT:
            WUD_DEBUGPrint("BTA_HH_GET_IDLE_EVT\n");
            break;
        case BTA_HH_GET_DSCP_EVT:
            WUD_DEBUGPrint("BTA_HH_GET_DCSP_EVT\n");
            break;
        case BTA_HH_VC_UNPLUG_EVT:
            WUD_DEBUGPrint("BTA_HH_VS_UNPLUG_EVT\n");
            break;
    }
}

void bta_hh_co_data(u8 dev_handle, u8* p_rpt, u16 len, tBTA_HH_PROTO_MODE mode, u8 sub_class, u8 app_id) {
    WUDControlBlock* wcb = &_wcb;

    if (app_id == APP_ID_REMOTE) {
        if (wcb->receiveCallback != NULL) {
            wcb->receiveCallback(dev_handle, p_rpt, len);
        }
    } else {
        WUD_DEBUGPrint("Invalid app_id [%d]\n", app_id);
    }
}

void bta_hh_co_open(u8 dev_handle, u8 sub_class, u16 attr_mask, u8 app_id) {
    WUD_DEBUGPrint("bta_hh_co_open()\n");
}

void bta_hh_co_close(u8 dev_handle, u8 app_id) {
    WUD_DEBUGPrint("bta_hh_co_close()\n");
}

u8 bta_dm_co_get_compress_memory(tBTA_SYS_ID id, u8** memory_p, u32* memory_size) {
    return FALSE;
}
