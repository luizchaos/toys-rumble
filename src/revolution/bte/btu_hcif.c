#include "revolution/bte_hid.h"
#include "revolution/bte_l2cap_private.h"

#include <string.h>

// The commands that go to the controller and the events that come from it

#define COMMAND_TIME 8
#define DEVICE_WAIT_RESET 0
#define DEVICE_STATUS_COMMAND_TIMEOUT 2
#define ROLE_UNKNOWN 255
#define STORED_KEYS_EVENT 1

static void KeepCommand(BT_HDR* message);
static void OnInquiryEnd(u8* data, u16 size);
static void OnInquiryResult(u8* data, u16 size);
static void OnInquiryResultSignal(u8* data, u16 size);
static void OnLinkCreated(u8* data, u16 size);
static void OnLinkRequest(u8* data, u16 size);
static void OnLinkEnded(u8* data, u16 size);
static void OnAuthenticated(u8* data, u16 size);
static void OnRemoteName(u8* data, u16 size);
static void OnEncryption(u8* data, u16 size);
static void OnLinkKeyChanged(u8* data, u16 size);
static void OnMasterKey(u8* data, u16 size);
static void OnRemoteFeatures(u8* data, u16 size);
static void OnRemoteVersion(u8* data, u16 size);
static void OnQos(u8* data, u16 size);
static void OnVoiceCreated(u8* data, u16 size);
static void OnVoiceChanged(u8* data, u16 size);
static void HandleResult(u16 command, u8* data, u16 size);
static void OnCommandEnd(u8* data, u16 size);
static void HandleStatus(u16 command, u8 status, u8* data);
static void OnCommandStatus(u8* data, u16 size);
static void OnHardwareError(u8* data, u16 size);
static void OnFlushed(u8* data, u16 size);
static void OnRole(u8* data, u16 size);
static void OnPacketsDone(u8* data, u16 size);
static void OnMode(u8* data, u16 size);
static void OnStoredKeys(u8* data, u16 size);
static void OnPinRequest(u8* data, u16 size);
static void OnKeyRequest(u8* data, u16 size);
static void OnKey(u8* data, u16 size);
static void OnLoopback(u8* data, u16 size);
static void OnOverflow(u8* data, u16 size);
static void OnMaxSlots(u8* data, u16 size);
static void OnClock(u8* data, u16 size);
static void OnPacketTypes(u8* data, u16 size);
static void OnQosViolation(u8* data, u16 size);
static void OnPageScanMode(u8* data, u16 size);
static void OnPageScanRepetition(u8* data, u16 size);

// A copy waits for the answer
static void KeepCommand(BT_HDR* message) {
    u16 command;
    BT_HDR* copy;
    u8* data = BT_DATA(message);

    BT_GET16(data, command);
    if (command == HCI_COMMAND_RESET || command == HCI_COMMAND_HOST_PACKETS_DONE) {
        return;
    }
    if ((copy = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND)) == NULL) {
        return;
    }
    memcpy(copy, message, sizeof(BT_HDR));
    memcpy(BT_DATA(copy), BT_DATA(message), message->len);
    GKI_enqueue(&gBtu.sentCommands, copy);
    btu_start_timer(&gBtu.commandTimer, BTU_TIMER_COMMAND, COMMAND_TIME);
}

void btu_hcif_process_event(BT_HDR* message) {
    u8* data = BT_DATA(message);
    u8 event, size;

    BT_GET8(data, event);
    BT_GET8(data, size);
    if (gBtm.controller.state == DEVICE_WAIT_RESET && event != HCI_EVENT_COMMAND_END &&
        event != HCI_EVENT_COMMAND_STATUS) {
        return;
    }

    switch (event) {
        case HCI_EVENT_INQUIRY_END:
            OnInquiryEnd(data, size);
            break;
        case HCI_EVENT_INQUIRY_RESULT:
            OnInquiryResult(data, size);
            break;
        case HCI_EVENT_INQUIRY_RESULT_SIGNAL:
            OnInquiryResultSignal(data, size);
            break;
        case HCI_EVENT_LINK_CREATED:
            OnLinkCreated(data, size);
            break;
        case HCI_EVENT_LINK_REQUEST:
            OnLinkRequest(data, size);
            break;
        case HCI_EVENT_LINK_ENDED:
            OnLinkEnded(data, size);
            break;
        case HCI_EVENT_AUTHENTICATED:
            OnAuthenticated(data, size);
            break;
        case HCI_EVENT_REMOTE_NAME:
            OnRemoteName(data, size);
            break;
        case HCI_EVENT_ENCRYPTION:
            OnEncryption(data, size);
            break;
        case HCI_EVENT_LINK_KEY_CHANGED:
            OnLinkKeyChanged(data, size);
            break;
        case HCI_EVENT_MASTER_KEY:
            OnMasterKey(data, size);
            break;
        case HCI_EVENT_REMOTE_FEATURES:
            OnRemoteFeatures(data, size);
            break;
        case HCI_EVENT_REMOTE_VERSION:
            OnRemoteVersion(data, size);
            break;
        case HCI_EVENT_QOS:
            OnQos(data, size);
            break;
        case HCI_EVENT_COMMAND_END:
            OnCommandEnd(data, size);
            break;
        case HCI_EVENT_COMMAND_STATUS:
            OnCommandStatus(data, size);
            break;
        case HCI_EVENT_HARDWARE_ERROR:
            OnHardwareError(data, size);
            break;
        case HCI_EVENT_FLUSHED:
            OnFlushed(data, size);
            break;
        case HCI_EVENT_ROLE:
            OnRole(data, size);
            break;
        case HCI_EVENT_PACKETS_DONE:
            OnPacketsDone(data, size);
            break;
        case HCI_EVENT_MODE:
            OnMode(data, size);
            break;
        case HCI_EVENT_STORED_KEYS:
            OnStoredKeys(data, size);
            break;
        case HCI_EVENT_PIN_REQUEST:
            OnPinRequest(data, size);
            break;
        case HCI_EVENT_KEY_REQUEST:
            OnKeyRequest(data, size);
            break;
        case HCI_EVENT_KEY:
            OnKey(data, size);
            break;
        case HCI_EVENT_LOOPBACK:
            OnLoopback(data, size);
            break;
        case HCI_EVENT_OVERFLOW:
            OnOverflow(data, size);
            break;
        case HCI_EVENT_MAX_SLOTS:
            OnMaxSlots(data, size);
            break;
        case HCI_EVENT_CLOCK:
            OnClock(data, size);
            break;
        case HCI_EVENT_PACKET_TYPES:
            OnPacketTypes(data, size);
            break;
        case HCI_EVENT_QOS_VIOLATION:
            OnQosViolation(data, size);
            break;
        case HCI_EVENT_PAGE_SCAN_MODE:
            OnPageScanMode(data, size);
            break;
        case HCI_EVENT_PAGE_SCAN_REPETITION:
            OnPageScanRepetition(data, size);
            break;
        case HCI_EVENT_VOICE_CREATED:
            OnVoiceCreated(data, size);
            break;
        case HCI_EVENT_VOICE_CHANGED:
            OnVoiceChanged(data, size);
            break;
        case HCI_EVENT_VENDOR_OLD:
        case HCI_EVENT_VENDOR:
            btm_vendor_specific_evt(data, size);
            break;
    }
}

// Also sends the ones that wait, as many as the controller takes
void btu_hcif_send_cmd(BT_HDR* message) {
    if (message != NULL && gBtu.waitingCommands.count != 0) {
        GKI_enqueue(&gBtu.waitingCommands, message);
        message = NULL;
    }
    if (gBtu.commandWindow == 0 && gBtm.controller.state == DEVICE_WAIT_RESET) {
        gBtu.commandWindow = gBtu.waitingCommands.count + 1;
    }
    while (gBtu.commandWindow != 0) {
        if (message == NULL) {
            message = (BT_HDR*)GKI_dequeue(&gBtu.waitingCommands);
        }
        if (message == NULL) {
            break;
        }
        KeepCommand(message);
        gBtu.commandWindow--;
        bte_hcisu_send(message, BT_EVENT_TO_COMMAND);
        message = NULL;
    }
    if (message != NULL) {
        GKI_enqueue(&gBtu.waitingCommands, message);
    }
}

static void OnInquiryEnd(u8* data, u16 size) {
    u8 status;

    BT_GET8(data, status);
    btm_process_inq_complete(status);
}

static void OnInquiryResult(u8* data, u16 size) {
    btm_process_inq_results(data, FALSE);
}

static void OnInquiryResultSignal(u8* data, u16 size) {
    btm_process_inq_results(data, TRUE);
}

static void OnLinkCreated(u8* data, u16 size) {
    u8 status;
    u16 handle;
    BD_ADDR address;
    u8 type, isEncrypted;
    BtmVoiceData voice;

    BT_GET8(data, status);
    BT_GET16(data, handle);
    BT_GET_ADDRESS(data, address);
    BT_GET8(data, type);
    BT_GET8(data, isEncrypted);
    handle = HCI_HANDLE(handle);
    if (type == HCI_LINK_DATA) {
        btm_sec_connected(address, handle, status, isEncrypted);
        l2c_link_hci_conn_comp(status, handle, address);
    } else {
        memset(&voice, 0, sizeof(BtmVoiceData));
        memcpy(voice.address, address, BD_ADDR_LEN);
        btm_sco_connected(status, address, handle, &voice);
    }
}

static void OnLinkRequest(u8* data, u16 size) {
    BD_ADDR address;
    DEV_CLASS deviceClass;
    u8 type;

    BT_GET_ADDRESS(data, address);
    BT_GET_CLASS(data, deviceClass);
    BT_GET8(data, type);
    if (type == HCI_LINK_DATA) {
        btm_sec_conn_req(address, deviceClass);
    } else {
        btm_sco_conn_req(address, deviceClass, type);
    }
}

static void OnLinkEnded(u8* data, u16 size) {
    u8 status;
    u16 handle;
    u8 reason;

    BT_GET8(data, status);
    BT_GET16(data, handle);
    BT_GET8(data, reason);
    handle = HCI_HANDLE(handle);
    if (!l2c_link_hci_disc_comp(handle, reason)) {
        btm_sco_removed(handle, reason);
    }
    btm_sec_disconnected(handle, reason);
}

static void OnAuthenticated(u8* data, u16 size) {
    u8 status;
    u16 handle;

    BT_GET8(data, status);
    BT_GET16(data, handle);
    btm_sec_auth_complete(handle, status);
}

static void OnRemoteName(u8* data, u16 size) {
    u8 status;
    BD_ADDR address;

    BT_GET8(data, status);
    BT_GET_ADDRESS(data, address);
    size -= BD_ADDR_LEN + 1;
    btm_process_remote_name(address, data, size, status);
    btm_sec_rmt_name_request_complete(address, data, status);
}

static void OnEncryption(u8* data, u16 size) {
    u8 status;
    u16 handle;
    u8 isOn;

    BT_GET8(data, status);
    BT_GET16(data, handle);
    BT_GET8(data, isOn);
    btm_acl_encrypt_change(handle, status, isOn);
    btm_sec_encrypt_change(handle, status, isOn);
}

static void OnLinkKeyChanged(u8* data, u16 size) {}

static void OnMasterKey(u8* data, u16 size) {
    u8 status;
    u16 handle;
    u8 flag;

    BT_GET8(data, status);
    BT_GET16(data, handle);
    BT_GET8(data, flag);
    btm_sec_mkey_comp_event(handle, status, flag);
}

static void OnRemoteFeatures(u8* data, u16 size) {
    btm_read_remote_features_complete(data);
}

static void OnRemoteVersion(u8* data, u16 size) {
    btm_read_remote_version_complete(data);
}

static void OnQos(u8* data, u16 size) {
    u8 status;
    u16 handle;
    L2cFlow flow;

    BT_GET8(data, status);
    BT_GET16(data, handle);
    BT_GET8(data, flow.flags);
    BT_GET8(data, flow.type);
    BT_GET32(data, flow.tokenRate);
    BT_GET32(data, flow.peakBandwidth);
    BT_GET32(data, flow.latency);
    BT_GET32(data, flow.delayVariation);
    btm_qos_setup_complete(status, handle, &flow);
}

static void OnVoiceCreated(u8* data, u16 size) {
    BtmVoiceData voice;
    u16 handle;
    BD_ADDR address;
    u8 status;

    BT_GET8(data, status);
    BT_GET16(data, handle);
    BT_GET_ADDRESS(data, address);
    BT_GET8(data, voice.type);
    BT_GET8(data, voice.interval);
    BT_GET8(data, voice.window);
    BT_GET16(data, voice.receiveSize);
    BT_GET16(data, voice.sendSize);
    BT_GET8(data, voice.airMode);
    memcpy(voice.address, address, BD_ADDR_LEN);
    btm_sco_connected(status, address, handle, &voice);
}

static void OnVoiceChanged(u8* data, u16 size) {
    u16 handle, sendSize, receiveSize;
    u8 status, interval, window;

    BT_GET8(data, status);
    BT_GET16(data, handle);
    BT_GET8(data, interval);
    BT_GET8(data, window);
    BT_GET16(data, receiveSize);
    BT_GET16(data, sendSize);
    btm_esco_proc_conn_chg(status, handle, interval, window, receiveSize, sendSize);
}

static void HandleResult(u16 command, u8* data, u16 size) {
    switch (command) {
        case HCI_COMMAND_RESET:
            btm_reset_complete();
            break;
        case HCI_COMMAND_CANCEL_INQUIRY:
            btm_process_inq_complete(HCI_OK);
            break;
        case HCI_COMMAND_SET_EVENT_FILTER:
            btm_event_filter_complete(data);
            break;
        case HCI_COMMAND_GET_STORED_KEY:
            btm_read_stored_link_key_complete(data);
            break;
        case HCI_COMMAND_SET_STORED_KEY:
            btm_write_stored_link_key_complete(data);
            break;
        case HCI_COMMAND_DELETE_STORED_KEY:
            btm_delete_stored_link_key_complete(data);
            break;
        case HCI_COMMAND_GET_VERSION:
            btm_read_local_version_complete(data, size);
            break;
        case HCI_COMMAND_GET_LINK_POLICY:
            btm_read_link_policy_complete(data);
            break;
        case HCI_COMMAND_GET_BUFFERS:
            btm_read_hci_buf_size_complete(data, size);
            break;
        case HCI_COMMAND_GET_FEATURES:
            btm_read_local_features_complete(data, size);
            break;
        case HCI_COMMAND_GET_NAME:
            btm_read_local_name_complete(data, size);
            break;
        case HCI_COMMAND_GET_ADDRESS:
            btm_read_local_addr_complete(data, size);
            break;
        case HCI_COMMAND_GET_LINK_QUALITY:
            btm_read_link_quality_complete(data);
            break;
        case HCI_COMMAND_GET_SIGNAL:
            btm_read_rssi_complete(data);
            break;
        default:
            if ((command & HCI_COMMAND_VENDOR) == HCI_COMMAND_VENDOR) {
                btm_vsc_complete(data, command, size);
            }
            break;
    }
}

static void OnCommandEnd(u8* data, u16 size) {
    u16 command;
    BT_HDR* sent;
    u8* sentData;
    u16 sentCommand;

    BT_GET8(data, gBtu.commandWindow);
    BT_GET16(data, command);
    size -= 3;
    if (command != HCI_COMMAND_RESET && command != HCI_COMMAND_HOST_PACKETS_DONE && command != HCI_COMMAND_NONE) {
        sent = (BT_HDR*)GKI_dequeue(&gBtu.sentCommands);
        if (sent != NULL) {
            sentData = (u8*)(sent + 1);
            BT_GET16(sentData, sentCommand);
            if (command == HCI_VENDOR_WRITE_MEMORY && sentCommand != command) {
                GKI_enqueue_head(&gBtu.sentCommands, sent);
                return;
            }
            GKI_freebuf(sent);
        }
        if (!GKI_queue_is_empty(&gBtu.sentCommands)) {
            btu_start_timer(&gBtu.commandTimer, BTU_TIMER_COMMAND, COMMAND_TIME);
        } else {
            btu_stop_timer(&gBtu.commandTimer);
        }
    }
    HandleResult(command, data, size);
    btu_hcif_send_cmd(NULL);
}

// The commands that answer later, or that failed at once
static void HandleStatus(u16 command, u8 status, u8* data) {
    BD_ADDR address;
    u16 handle;
    BtmVoiceData voice;

    switch (command) {
        case HCI_COMMAND_EXIT_SNIFF:
        case HCI_COMMAND_EXIT_PARK:
        case HCI_COMMAND_HOLD:
        case HCI_COMMAND_SNIFF:
        case HCI_COMMAND_PARK:
            btm_pm_proc_cmd_status(status);
            return;
    }
    if (status == HCI_OK) {
        return;
    }
    switch (command) {
        case HCI_COMMAND_INQUIRY:
            btm_process_inq_complete(status);
            break;
        case HCI_COMMAND_GET_REMOTE_NAME:
            btm_process_remote_name(NULL, NULL, 0, status);
            btm_sec_rmt_name_request_complete(NULL, NULL, status);
            break;
        case HCI_EVENT_QOS: // An event and not a command, by mistake
            btm_qos_setup_complete(status, 0, NULL);
            break;
        case HCI_COMMAND_SWITCH_ROLE:
            btm_acl_role_changed(status, NULL, ROLE_UNKNOWN);
            l2c_link_role_change_failed();
            break;
        case HCI_COMMAND_CREATE_LINK:
            if (data != NULL) {
                data++;
                BT_GET_ADDRESS(data, address);
                btm_sec_connected(address, HCI_NO_HANDLE, status, 0);
                l2c_link_hci_conn_comp(status, HCI_NO_HANDLE, address);
            }
            break;
        case HCI_COMMAND_SETUP_VOICE:
            if (data != NULL) {
                data++;
                BT_GET16(data, handle);
                if (btm_is_sco_active(handle)) {
                    btm_esco_proc_conn_chg(status, handle, 0, 0, 0, 0);
                } else {
                    btm_sco_connected(status, NULL, handle, &voice);
                }
            }
            break;
        default:
            if ((command & HCI_COMMAND_VENDOR) == HCI_COMMAND_VENDOR) {
                btm_vsc_complete(data, command, 1);
            }
            break;
    }
}

static void OnCommandStatus(u8* data, u16 size) {
    u8 status;
    u16 command;
    BT_HDR* sent = NULL;
    u16 sentCommand;
    u8* sentData = NULL;

    BT_GET8(data, status);
    BT_GET8(data, gBtu.commandWindow);
    BT_GET16(data, command);
    if (command != HCI_COMMAND_RESET && command != HCI_COMMAND_HOST_PACKETS_DONE && command != HCI_COMMAND_NONE) {
        if ((sent = (BT_HDR*)GKI_dequeue(&gBtu.sentCommands)) != NULL) {
            sentData = BT_DATA(sent);
            BT_GET16(sentData, sentCommand);
            if (sentCommand != command) {
                sentData = NULL;
                HCI_LOG(WARNING, LogMsg_2(HCI_TRACE | BT_TRACE_WARNING, "Event mismatch opcode=%X cmd opcode=%X",
                    command, sentCommand));
            }
        }
        if (!GKI_queue_is_empty(&gBtu.sentCommands)) {
            btu_start_timer(&gBtu.commandTimer, BTU_TIMER_COMMAND, COMMAND_TIME);
        } else {
            btu_stop_timer(&gBtu.commandTimer);
        }
    }
    HandleStatus(command, status, sentData);
    if (sent != NULL) {
        GKI_freebuf(sent);
    }
    btu_hcif_send_cmd(NULL);
}

// The command without an answer ends with an error
void btu_hcif_cmd_timeout(void) {
    BT_HDR* sent;
    u8* data;
    u16 command;
    u8 status[1];

    gBtu.commandWindow = 1;
    if ((sent = (BT_HDR*)GKI_dequeue(&gBtu.sentCommands)) == NULL) {
        HCI_LOG(WARNING, LogMsg_0(HCI_TRACE | BT_TRACE_WARNING, "Cmd timeout; no cmd in queue"));
        return;
    }
    if (!GKI_queue_is_empty(&gBtu.sentCommands)) {
        btu_start_timer(&gBtu.commandTimer, BTU_TIMER_COMMAND, COMMAND_TIME);
    }
    data = BT_DATA(sent);
    BT_GET16(data, command);
    HCI_LOG(WARNING, LogMsg_1(HCI_TRACE | BT_TRACE_WARNING, "BTU HCI command timeout - cmd opcode = 0x%02x", command));

    switch (command) {
        case HCI_COMMAND_HOLD:
        case HCI_COMMAND_SNIFF:
        case HCI_COMMAND_EXIT_SNIFF:
        case HCI_COMMAND_PARK:
        case HCI_COMMAND_EXIT_PARK:
        case HCI_COMMAND_INQUIRY:
        case HCI_COMMAND_GET_REMOTE_NAME:
        case HCI_EVENT_QOS:
        case HCI_COMMAND_CREATE_LINK:
            HandleStatus(command, HCI_ERROR_UNKNOWN, data);
            break;
        default:
            status[0] = HCI_ERROR_UNKNOWN;
            HandleResult(command, status, 1);
            break;
    }
    GKI_freebuf(sent);
    btm_report_device_status(DEVICE_STATUS_COMMAND_TIMEOUT);
    btu_hcif_send_cmd(NULL);
}

static void OnHardwareError(u8* data, u16 size) {
    HCI_LOG(ERROR, LogMsg_0(HCI_TRACE | BT_TRACE_ERROR, "Ctlr H/w error event"));
    if (BTM_IsDeviceUp()) {
        BTM_DeviceReset(NULL);
    }
}

static void OnFlushed(u8* data, u16 size) {}

static void OnRole(u8* data, u16 size) {
    u8 status;
    BD_ADDR address;
    u8 role;

    BT_GET8(data, status);
    BT_GET_ADDRESS(data, address);
    BT_GET8(data, role);
    if (status == HCI_OK) {
        l2c_link_role_changed(address, role);
    }
    btm_acl_role_changed(status, address, role);
}

static void OnPacketsDone(u8* data, u16 size) {
    l2c_link_process_num_completed_pkts(data);
}

static void OnMode(u8* data, u16 size) {
    u8 status;
    u16 handle;
    u8 mode;
    u16 interval;

    BT_GET8(data, status);
    BT_GET16(data, handle);
    BT_GET8(data, mode);
    BT_GET16(data, interval);
    btm_sco_chk_pend_unpark(status, handle, mode);
    btm_pm_proc_mode_change(status, handle, mode, interval);
    hidd_pm_proc_mode_change(status, mode, interval);
}

static void OnStoredKeys(u8* data, u16 size) {
    u8 count;
    BtmStoredKeys* keys;

    count = *data;
    if (count == 0) {
        return;
    }
    keys = (BtmStoredKeys*)(data - 1);
    keys->event = STORED_KEYS_EVENT;
    btm_return_link_keys_evt(keys);
}

static void OnPinRequest(u8* data, u16 size) {
    BD_ADDR address;

    BT_GET_ADDRESS(data, address);
    l2c_pin_code_request(address);
    btm_sec_pin_code_request(address);
}

static void OnKeyRequest(u8* data, u16 size) {
    BD_ADDR address;

    BT_GET_ADDRESS(data, address);
    btm_sec_link_key_request(address);
}

static void OnKey(u8* data, u16 size) {
    BD_ADDR address;
    LINK_KEY key;
    u8 type;

    BT_GET_ADDRESS(data, address);
    BT_GET_REVERSED(data, key, 16);
    BT_GET8(data, type);
    btm_sec_link_key_notification(address, key, type);
}

static void OnLoopback(u8* data, u16 size) {}

static void OnOverflow(u8* data, u16 size) {}

static void OnMaxSlots(u8* data, u16 size) {}

static void OnClock(u8* data, u16 size) {
    u8 status;
    u16 handle;
    u16 clockOffset;

    BT_GET8(data, status);
    if (status != HCI_OK) {
        return;
    }
    BT_GET16(data, handle);
    BT_GET16(data, clockOffset);
    handle = HCI_HANDLE(handle);
    btm_process_clk_off_comp_evt(handle, clockOffset);
    btm_sec_update_clock_offset(handle, clockOffset);
}

static void OnPacketTypes(u8* data, u16 size) {}

static void OnQosViolation(u8* data, u16 size) {
    u16 handle;

    BT_GET16(data, handle);
    handle = HCI_HANDLE(handle);
    l2c_link_hci_qos_violation(handle);
}

static void OnPageScanMode(u8* data, u16 size) {}

static void OnPageScanRepetition(u8* data, u16 size) {}
