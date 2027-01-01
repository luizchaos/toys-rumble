#include "revolution/bte_commands.h"

#include <string.h>

// The messages of the commands

#define NEW_COMMAND() ((BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND))

#define START_COMMAND(command, data, id, size)                                                                         \
    do {                                                                                                               \
        (data) = (u8*)((command) + 1);                                                                                 \
        (command)->len = HCI_COMMAND_HEADER_SIZE + (size);                                                             \
        (command)->offset = 0;                                                                                         \
        BT_PUT16(data, id);                                                                                            \
        BT_PUT8(data, size);                                                                                           \
    } while (0)

u8 btsnd_hcic_inquiry(const ACCESS_CODE code, u8 duration, u8 maxCount) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_INQUIRY, 5);
    BT_PUT_CODE(data, code);
    BT_PUT8(data, duration);
    BT_PUT8(data, maxCount);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_inq_cancel(void) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_CANCEL_INQUIRY, 0);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_per_inq_mode(u16 maxPeriod, u16 minPeriod, const ACCESS_CODE code, u8 duration, u8 maxCount) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_PERIODIC_INQUIRY, 9);
    BT_PUT16(data, maxPeriod);
    BT_PUT16(data, minPeriod);
    BT_PUT_CODE(data, code);
    BT_PUT8(data, duration);
    BT_PUT8(data, maxCount);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_create_conn(BD_ADDR address, u16 packetTypes, u8 repetitionMode, u8 scanMode, u16 clockOffset,
                          u8 canSwitch) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_CREATE_LINK, 13);
    BT_PUT_ADDRESS(data, address);
    BT_PUT16(data, packetTypes);
    BT_PUT8(data, repetitionMode);
    BT_PUT8(data, scanMode);
    BT_PUT16(data, clockOffset);
    BT_PUT8(data, canSwitch);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_disconnect(u16 handle, u8 reason) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_DISCONNECT, 3);
    BT_PUT16(data, handle);
    BT_PUT8(data, reason);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_add_SCO_conn(u16 handle, u16 packetTypes) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_ADD_VOICE, 4);
    BT_PUT16(data, handle);
    BT_PUT16(data, packetTypes);
    btu_hcif_send_cmd(command);
    return TRUE;
}

void btsnd_hcic_accept_conn(void* message, BD_ADDR address, u8 role) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_ACCEPT_LINK, 7);
    BT_PUT_ADDRESS(data, address);
    BT_PUT8(data, role);
    btu_hcif_send_cmd(command);
}

void btsnd_hcic_reject_conn(void* message, BD_ADDR address, u8 reason) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_REJECT_LINK, 7);
    BT_PUT_ADDRESS(data, address);
    BT_PUT8(data, reason);
    btu_hcif_send_cmd(command);
}

u8 btsnd_hcic_link_key_req_reply(BD_ADDR address, LINK_KEY key) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_GIVE_KEY, 22);
    BT_PUT_ADDRESS(data, address);
    BT_PUT_REVERSED(data, key, 16);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_link_key_neg_reply(BD_ADDR address) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_REFUSE_KEY, 6);
    BT_PUT_ADDRESS(data, address);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_pin_code_req_reply(BD_ADDR address, u8 size, u8* pin) {
    BT_HDR* command;
    u8* data;
    int i;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_GIVE_PIN, 23);
    BT_PUT_ADDRESS(data, address);
    BT_PUT8(data, size);

    for (i = 0; i < size; i++) {
        *data++ = *pin++;
    }
    for (; i < 16; i++) {
        *data++ = 0;
    }
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_pin_code_neg_reply(BD_ADDR address) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_REFUSE_PIN, 6);
    BT_PUT_ADDRESS(data, address);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_change_conn_type(u16 handle, u16 packetTypes) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_SET_PACKET_TYPES, 4);
    BT_PUT16(data, handle);
    BT_PUT16(data, packetTypes);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_auth_request(u16 handle) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_AUTHENTICATE, 2);
    BT_PUT16(data, handle);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_set_conn_encrypt(u16 handle, u8 isOn) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_ENCRYPT, 3);
    BT_PUT16(data, handle);
    BT_PUT8(data, isOn);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_rmt_name_req(BD_ADDR address, u8 repetitionMode, u8 scanMode, u16 clockOffset) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_GET_REMOTE_NAME, 10);
    BT_PUT_ADDRESS(data, address);
    BT_PUT8(data, repetitionMode);
    BT_PUT8(data, scanMode);
    BT_PUT16(data, clockOffset);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_rmt_name_req_cancel(BD_ADDR address) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_CANCEL_REMOTE_NAME, 6);
    BT_PUT_ADDRESS(data, address);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_rmt_features_req(u16 handle) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_GET_REMOTE_FEATURES, 2);
    BT_PUT16(data, handle);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_rmt_ver_req(u16 handle) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_GET_REMOTE_VERSION, 2);
    BT_PUT16(data, handle);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_read_rmt_clk_offset(u16 handle) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_GET_REMOTE_CLOCK, 2);
    BT_PUT16(data, handle);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_setup_esco_conn(u16 handle, u32 sendBandwidth, u32 receiveBandwidth, u16 latency, u16 format, u8 effort,
                              u16 packetTypes) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_SETUP_VOICE, 17);
    BT_PUT16(data, handle);
    BT_PUT32(data, sendBandwidth);
    BT_PUT32(data, receiveBandwidth);
    BT_PUT16(data, latency);
    BT_PUT16(data, format);
    BT_PUT8(data, effort);
    BT_PUT16(data, packetTypes);
    btu_hcif_send_cmd(command);
    return TRUE;
}

void btsnd_hcic_accept_esco_conn(void* message, BD_ADDR address, u32 sendBandwidth, u32 receiveBandwidth, u16 latency,
                                 u16 format, u8 effort, u16 packetTypes) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_ACCEPT_VOICE, 21);
    BT_PUT_ADDRESS(data, address);
    BT_PUT32(data, sendBandwidth);
    BT_PUT32(data, receiveBandwidth);
    BT_PUT16(data, latency);
    BT_PUT16(data, format);
    BT_PUT8(data, effort);
    BT_PUT16(data, packetTypes);
    btu_hcif_send_cmd(command);
}

void btsnd_hcic_reject_esco_conn(void* message, BD_ADDR address, u8 reason) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_REJECT_VOICE, 7);
    BT_PUT_ADDRESS(data, address);
    BT_PUT8(data, reason);
    btu_hcif_send_cmd(command);
}

u8 btsnd_hcic_hold_mode(void* message, u16 handle, u16 maxTime, u16 minTime) {
    BT_HDR* command;
    u8* data;

    if (message == NULL && (message = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    command = (BT_HDR*)message;
    START_COMMAND(command, data, HCI_COMMAND_HOLD, 6);
    BT_PUT16(data, handle);
    BT_PUT16(data, maxTime);
    BT_PUT16(data, minTime);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_sniff_mode(void* message, u16 handle, u16 maxTime, u16 minTime, u16 attempt, u16 timeout) {
    BT_HDR* command;
    u8* data;

    if (message == NULL && (message = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    command = (BT_HDR*)message;
    START_COMMAND(command, data, HCI_COMMAND_SNIFF, 10);
    BT_PUT16(data, handle);
    BT_PUT16(data, maxTime);
    BT_PUT16(data, minTime);
    BT_PUT16(data, attempt);
    BT_PUT16(data, timeout);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_exit_sniff_mode(void* message, u16 handle) {
    BT_HDR* command;
    u8* data;

    if (message == NULL && (message = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    command = (BT_HDR*)message;
    START_COMMAND(command, data, HCI_COMMAND_EXIT_SNIFF, 2);
    BT_PUT16(data, handle);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_park_mode(void* message, u16 handle, u16 maxTime, u16 minTime) {
    BT_HDR* command;
    u8* data;

    if (message == NULL && (message = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    command = (BT_HDR*)message;
    START_COMMAND(command, data, HCI_COMMAND_PARK, 6);
    BT_PUT16(data, handle);
    BT_PUT16(data, maxTime);
    BT_PUT16(data, minTime);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_exit_park_mode(void* message, u16 handle) {
    BT_HDR* command;
    u8* data;

    if (message == NULL && (message = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    command = (BT_HDR*)message;
    START_COMMAND(command, data, HCI_COMMAND_EXIT_PARK, 2);
    BT_PUT16(data, handle);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_qos_setup(u16 handle, u8 flags, u8 type, u32 tokenRate, u32 peakBandwidth, u32 latency,
                        u32 delayVariation) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_SETUP_QOS, 20);
    BT_PUT16(data, handle);
    BT_PUT8(data, flags);
    BT_PUT8(data, type);
    BT_PUT32(data, tokenRate);
    BT_PUT32(data, peakBandwidth);
    BT_PUT32(data, latency);
    BT_PUT32(data, delayVariation);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_switch_role(BD_ADDR address, u8 role) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_SWITCH_ROLE, 7);
    BT_PUT_ADDRESS(data, address);
    BT_PUT8(data, role);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_read_policy_set(u16 handle) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_GET_LINK_POLICY, 2);
    BT_PUT16(data, handle);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_write_policy_set(u16 handle, u16 policy) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_SET_LINK_POLICY, 4);
    BT_PUT16(data, handle);
    BT_PUT16(data, policy);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_reset(void) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_RESET, 0);
    btu_hcif_send_cmd(command);
    return TRUE;
}

void btsnd_hcic_set_event_filter(void* message, u8 filter, u8 condition, u8* values, u8 size) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data = (u8*)(command + 1);

    command->offset = 0;
    BT_PUT16(data, HCI_COMMAND_SET_EVENT_FILTER);
    if (filter) {
        command->len = (u16)(HCI_COMMAND_HEADER_SIZE + 2 + size);
        BT_PUT8(data, (u8)(2 + size));
        BT_PUT8(data, filter);
        BT_PUT8(data, condition);
        if (condition == HCI_FILTER_CLASS) {
            BT_PUT_CLASS(data, values);
            values += DEV_CLASS_LEN;
            BT_PUT_CLASS(data, values); // The mask
            values += DEV_CLASS_LEN;
            size -= 2 * DEV_CLASS_LEN;
        } else if (condition == HCI_FILTER_ADDRESS) {
            BT_PUT_ADDRESS(data, values);
            values += BD_ADDR_LEN;
            size -= BD_ADDR_LEN;
        }
        if (size) {
            BT_PUT_ARRAY(data, values, size);
        }
    } else {
        command->len = (u16)(HCI_COMMAND_HEADER_SIZE + 1);
        BT_PUT8(data, 1);
        BT_PUT8(data, filter);
    }
    btu_hcif_send_cmd(command);
}

u8 btsnd_hcic_write_pin_type(u8 type) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_SET_PIN_TYPE, 1);
    BT_PUT8(data, type);
    btu_hcif_send_cmd(command);
    return TRUE;
}

void btsnd_hcic_read_stored_key(void* message, BD_ADDR address, u8 isAll) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_GET_STORED_KEY, 7);
    BT_PUT_ADDRESS(data, address);
    BT_PUT8(data, isAll);
    btu_hcif_send_cmd(command);
}

void btsnd_hcic_write_stored_key(void* message, u8 count, BD_ADDR* addresses, LINK_KEY* keys) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data = (u8*)(command + 1);
    int i;

    command->len = HCI_COMMAND_HEADER_SIZE + 1 + count * (BD_ADDR_LEN + sizeof(LINK_KEY));
    command->offset = 0;
    BT_PUT16(data, HCI_COMMAND_SET_STORED_KEY);
    BT_PUT8(data, command->len - HCI_COMMAND_HEADER_SIZE);
    if (count > HCI_MAX_COMMAND_KEYS) {
        count = HCI_MAX_COMMAND_KEYS;
    }
    BT_PUT8(data, count);
    for (i = 0; i < count; i++) {
        BT_PUT_ADDRESS(data, addresses[i]);
        BT_PUT_REVERSED(data, keys[i], 16);
    }
    btu_hcif_send_cmd(command);
}

u8 btsnd_hcic_delete_stored_key(BD_ADDR address, u8 isAll) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_DELETE_STORED_KEY, 7);
    BT_PUT_ADDRESS(data, address);
    BT_PUT8(data, isAll);
    btu_hcif_send_cmd(command);
    return TRUE;
}

void btsnd_hcic_change_name(void* message, BD_NAME name) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data = (u8*)(command + 1);
    u16 size = strlen((char*)name) + 1;

    command->len = HCI_COMMAND_HEADER_SIZE + BD_NAME_LEN;
    command->offset = 0;
    BT_PUT16(data, HCI_COMMAND_SET_NAME);
    BT_PUT8(data, BD_NAME_LEN);
    BT_PUT_ARRAY(data, name, size);
    btu_hcif_send_cmd(command);
}

void btsnd_hcic_write_page_tout(void* message, u16 timeout) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_SET_PAGE_TIMEOUT, 2);
    BT_PUT16(data, timeout);
    btu_hcif_send_cmd(command);
}

void btsnd_hcic_write_scan_enable(void* message, u8 scans) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_SET_SCAN, 1);
    BT_PUT8(data, scans);
    btu_hcif_send_cmd(command);
}

void btsnd_hcic_write_pagescan_cfg(void* message, u16 period, u16 window) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_SET_PAGE_SCAN_TIMES, 4);
    BT_PUT16(data, period);
    BT_PUT16(data, window);
    btu_hcif_send_cmd(command);
}

void btsnd_hcic_write_inqscan_cfg(void* message, u16 period, u16 window) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_SET_INQUIRY_SCAN_TIMES, 4);
    BT_PUT16(data, period);
    BT_PUT16(data, window);
    btu_hcif_send_cmd(command);
}

u8 btsnd_hcic_write_auth_enable(u8 isOn) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_SET_AUTHENTICATION, 1);
    BT_PUT8(data, isOn);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_write_encr_mode(u8 mode) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_SET_ENCRYPTION_MODE, 1);
    BT_PUT8(data, mode);
    btu_hcif_send_cmd(command);
    return TRUE;
}

void btsnd_hcic_write_dev_class(void* message, DEV_CLASS deviceClass) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_SET_CLASS, 3);
    BT_PUT_CLASS(data, deviceClass);
    btu_hcif_send_cmd(command);
}

void btsnd_hcic_write_voice_settings(void* message, u16 settings) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_SET_VOICE_SETTINGS, 2);
    BT_PUT16(data, settings);
    btu_hcif_send_cmd(command);
}

void btsnd_hcic_write_auto_flush_tout(void* message, u16 handle, u16 timeout) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_SET_FLUSH_TIMEOUT, 4);
    BT_PUT16(data, handle);
    BT_PUT16(data, timeout);
    btu_hcif_send_cmd(command);
}

u8 btsnd_hcic_set_host_buf_size(u16 dataSize, u8 voiceSize, u16 dataCount, u16 voiceCount) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_SET_HOST_BUFFERS, 7);
    BT_PUT16(data, dataSize);
    BT_PUT8(data, voiceSize);
    BT_PUT16(data, dataCount);
    BT_PUT16(data, voiceCount);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_write_link_super_tout(u16 handle, u16 timeout) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_SET_LINK_TIMEOUT, 4);
    BT_PUT16(data, handle);
    BT_PUT16(data, timeout);
    btu_hcif_send_cmd(command);
    return TRUE;
}

void btsnd_hcic_write_cur_iac_lap(void* message, u8 count, ACCESS_CODE* const codes) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data = (u8*)(command + 1);
    int i;

    command->len = HCI_COMMAND_HEADER_SIZE + 1 + sizeof(ACCESS_CODE) * count;
    command->offset = 0;
    BT_PUT16(data, HCI_COMMAND_SET_ACCESS_CODES);
    BT_PUT8(data, command->len - HCI_COMMAND_HEADER_SIZE);
    BT_PUT8(data, count);
    for (i = 0; i < count; i++) {
        BT_PUT_CODE(data, codes[i]);
    }
    btu_hcif_send_cmd(command);
}

u8 btsnd_hcic_read_local_ver(void) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_GET_VERSION, 0);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_read_local_features(void) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_GET_FEATURES, 0);
    btu_hcif_send_cmd(command);
    return TRUE;
}

void btsnd_hcic_read_buffer_size(void* message) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_GET_BUFFERS, 0);
    btu_hcif_send_cmd(command);
}

u8 btsnd_hcic_read_bd_addr(void) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_GET_ADDRESS, 0);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_get_link_quality(u16 handle) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_GET_LINK_QUALITY, 2);
    BT_PUT16(data, handle);
    btu_hcif_send_cmd(command);
    return TRUE;
}

void btsnd_hcic_enable_test_mode(void* message) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_START_TEST_MODE, 0);
    btu_hcif_send_cmd(command);
}

u8 btsnd_hcic_read_rssi(u16 handle) {
    BT_HDR* command;
    u8* data;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_GET_SIGNAL, 2);
    BT_PUT16(data, handle);
    btu_hcif_send_cmd(command);
    return TRUE;
}

u8 btsnd_hcic_set_afh_channels(u8 first, u8 last) {
    BT_HDR* command;
    u8* data;
    u8 channels[10] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x7F};
    int i;

    if ((command = NEW_COMMAND()) == NULL) {
        return FALSE;
    }
    START_COMMAND(command, data, HCI_COMMAND_SET_OFF_CHANNELS, 10);

    if (first <= last && last <= HCI_LAST_CHANNEL) {
        for (i = first; i <= last; i++) {
            int byte = i / 8;
            int bit = i % 8;

            channels[byte] &= ~(1 << bit);
        }
    }
    for (i = 0; i < (int)sizeof(channels); i++) {
        *data++ = channels[i];
    }
    btu_hcif_send_cmd(command);
    return TRUE;
}

void btsnd_hcic_write_inqscan_type(void* message, u8 type) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_SET_INQUIRY_SCAN_TYPE, 1);
    BT_PUT8(data, type);
    btu_hcif_send_cmd(command);
}

void btsnd_hcic_write_inquiry_mode(void* message, u8 mode) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_SET_INQUIRY_MODE, 1);
    BT_PUT8(data, mode);
    btu_hcif_send_cmd(command);
}

void btsnd_hcic_write_pagescan_type(void* message, u8 type) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data;

    START_COMMAND(command, data, HCI_COMMAND_SET_PAGE_SCAN_TYPE, 1);
    BT_PUT8(data, type);
    btu_hcif_send_cmd(command);
}

void btsnd_hcic_vendor_spec_cmd(void* message, u16 id, u8 size, u8* bytes) {
    BT_HDR* command = (BT_HDR*)message;
    u8* data = (u8*)(command + 1);

    command->len = HCI_COMMAND_HEADER_SIZE + size;
    command->offset = 0;
    BT_PUT16(data, HCI_COMMAND_VENDOR | id);
    BT_PUT8(data, size);
    BT_PUT_ARRAY(data, bytes, size);
    btu_hcif_send_cmd(command);
}
