#ifndef REVOLUTION_BTE_COMMANDS_H
#define REVOLUTION_BTE_COMMANDS_H

#include "revolution/bte_internal.h"

#ifdef __cplusplus
extern "C" {
#endif

// The commands and the events of the controller (HCI)

#define HCI_COMMAND_HEADER_SIZE 3
#define HCI_MAX_COMMAND_KEYS 11
#define HCI_LAST_CHANNEL 78
#define HCI_NO_HANDLE 0xFFFF
#define HCI_HANDLE(value) ((u16)((value)&0xFFF))

// Chooses who answers an inquiry
typedef u8 ACCESS_CODE[3];
#define BT_PUT_CODE(data, src) BT_PUT_REVERSED(data, src, 3)

#define HCI_COMMAND_NONE 0
#define HCI_COMMAND_INQUIRY 0x401
#define HCI_COMMAND_CANCEL_INQUIRY 0x402
#define HCI_COMMAND_PERIODIC_INQUIRY 0x403
#define HCI_COMMAND_CREATE_LINK 0x405
#define HCI_COMMAND_DISCONNECT 0x406
#define HCI_COMMAND_ADD_VOICE 0x407
#define HCI_COMMAND_ACCEPT_LINK 0x409
#define HCI_COMMAND_REJECT_LINK 0x40A
#define HCI_COMMAND_GIVE_KEY 0x40B
#define HCI_COMMAND_REFUSE_KEY 0x40C
#define HCI_COMMAND_GIVE_PIN 0x40D
#define HCI_COMMAND_REFUSE_PIN 0x40E
#define HCI_COMMAND_SET_PACKET_TYPES 0x40F
#define HCI_COMMAND_AUTHENTICATE 0x411
#define HCI_COMMAND_ENCRYPT 0x413
#define HCI_COMMAND_GET_REMOTE_NAME 0x419
#define HCI_COMMAND_CANCEL_REMOTE_NAME 0x41A
#define HCI_COMMAND_GET_REMOTE_FEATURES 0x41B
#define HCI_COMMAND_GET_REMOTE_VERSION 0x41D
#define HCI_COMMAND_GET_REMOTE_CLOCK 0x41F
#define HCI_COMMAND_SETUP_VOICE 0x428
#define HCI_COMMAND_ACCEPT_VOICE 0x429
#define HCI_COMMAND_REJECT_VOICE 0x42A
#define HCI_COMMAND_HOLD 0x801
#define HCI_COMMAND_SNIFF 0x803
#define HCI_COMMAND_EXIT_SNIFF 0x804
#define HCI_COMMAND_PARK 0x805
#define HCI_COMMAND_EXIT_PARK 0x806
#define HCI_COMMAND_SETUP_QOS 0x807
#define HCI_COMMAND_SWITCH_ROLE 0x80B
#define HCI_COMMAND_GET_LINK_POLICY 0x80C
#define HCI_COMMAND_SET_LINK_POLICY 0x80D
#define HCI_COMMAND_RESET 0xC03
#define HCI_COMMAND_SET_EVENT_FILTER 0xC05
#define HCI_COMMAND_SET_PIN_TYPE 0xC0A
#define HCI_COMMAND_GET_STORED_KEY 0xC0D
#define HCI_COMMAND_SET_STORED_KEY 0xC11
#define HCI_COMMAND_DELETE_STORED_KEY 0xC12
#define HCI_COMMAND_SET_NAME 0xC13
#define HCI_COMMAND_GET_NAME 0xC14
#define HCI_COMMAND_SET_PAGE_TIMEOUT 0xC18
#define HCI_COMMAND_SET_SCAN 0xC1A
#define HCI_COMMAND_SET_PAGE_SCAN_TIMES 0xC1C
#define HCI_COMMAND_SET_INQUIRY_SCAN_TIMES 0xC1E
#define HCI_COMMAND_SET_AUTHENTICATION 0xC20
#define HCI_COMMAND_SET_ENCRYPTION_MODE 0xC22
#define HCI_COMMAND_SET_CLASS 0xC24
#define HCI_COMMAND_SET_VOICE_SETTINGS 0xC26
#define HCI_COMMAND_SET_FLUSH_TIMEOUT 0xC28
#define HCI_COMMAND_SET_HOST_BUFFERS 0xC33
#define HCI_COMMAND_HOST_PACKETS_DONE 0xC35
#define HCI_COMMAND_SET_LINK_TIMEOUT 0xC37
#define HCI_COMMAND_SET_ACCESS_CODES 0xC3A
#define HCI_COMMAND_SET_OFF_CHANNELS 0xC3F
#define HCI_COMMAND_SET_INQUIRY_SCAN_TYPE 0xC43
#define HCI_COMMAND_SET_INQUIRY_MODE 0xC45
#define HCI_COMMAND_SET_PAGE_SCAN_TYPE 0xC47
#define HCI_COMMAND_GET_VERSION 0x1001
#define HCI_COMMAND_GET_FEATURES 0x1003
#define HCI_COMMAND_GET_BUFFERS 0x1005
#define HCI_COMMAND_GET_ADDRESS 0x1009
#define HCI_COMMAND_GET_LINK_QUALITY 0x1403
#define HCI_COMMAND_GET_SIGNAL 0x1405
#define HCI_COMMAND_START_TEST_MODE 0x1803
#define HCI_COMMAND_VENDOR 0xFC00

#define HCI_VENDOR_WRITE_MEMORY (HCI_COMMAND_VENDOR | 0x4C)
#define HCI_VENDOR_SET_PRIORITY (HCI_COMMAND_VENDOR | 0x57)

#define HCI_FILTER_CLASS 1
#define HCI_FILTER_ADDRESS 2

enum {
    HCI_EVENT_INQUIRY_END = 1,
    HCI_EVENT_INQUIRY_RESULT,
    HCI_EVENT_LINK_CREATED,
    HCI_EVENT_LINK_REQUEST,
    HCI_EVENT_LINK_ENDED,
    HCI_EVENT_AUTHENTICATED,
    HCI_EVENT_REMOTE_NAME,
    HCI_EVENT_ENCRYPTION,
    HCI_EVENT_LINK_KEY_CHANGED,
    HCI_EVENT_MASTER_KEY,
    HCI_EVENT_REMOTE_FEATURES,
    HCI_EVENT_REMOTE_VERSION,
    HCI_EVENT_QOS,
    HCI_EVENT_COMMAND_END,
    HCI_EVENT_COMMAND_STATUS,
    HCI_EVENT_HARDWARE_ERROR,
    HCI_EVENT_FLUSHED,
    HCI_EVENT_ROLE,
    HCI_EVENT_PACKETS_DONE,
    HCI_EVENT_MODE,
    HCI_EVENT_STORED_KEYS,
    HCI_EVENT_PIN_REQUEST,
    HCI_EVENT_KEY_REQUEST,
    HCI_EVENT_KEY,
    HCI_EVENT_LOOPBACK,
    HCI_EVENT_OVERFLOW,
    HCI_EVENT_MAX_SLOTS,
    HCI_EVENT_CLOCK,
    HCI_EVENT_PACKET_TYPES,
    HCI_EVENT_QOS_VIOLATION,
    HCI_EVENT_PAGE_SCAN_MODE,
    HCI_EVENT_PAGE_SCAN_REPETITION,
    HCI_EVENT_INQUIRY_RESULT_SIGNAL = 34,
    HCI_EVENT_VOICE_CREATED = 44,
    HCI_EVENT_VOICE_CHANGED,
    HCI_EVENT_VENDOR_OLD = 239,
    HCI_EVENT_VENDOR = 255,
};

#define HCI_LINK_VOICE 0
#define HCI_LINK_DATA 1
#define HCI_LINK_VOICE_EXTENDED 2

u8 btsnd_hcic_inquiry(const ACCESS_CODE code, u8 duration, u8 maxCount);
u8 btsnd_hcic_inq_cancel(void);
u8 btsnd_hcic_per_inq_mode(u16 maxPeriod, u16 minPeriod, const ACCESS_CODE code, u8 duration, u8 maxCount);
u8 btsnd_hcic_create_conn(BD_ADDR address, u16 packetTypes, u8 repetitionMode, u8 scanMode, u16 clockOffset,
                          u8 canSwitch);
u8 btsnd_hcic_disconnect(u16 handle, u8 reason);
u8 btsnd_hcic_add_SCO_conn(u16 handle, u16 packetTypes);
void btsnd_hcic_accept_conn(void* message, BD_ADDR address, u8 role);
void btsnd_hcic_reject_conn(void* message, BD_ADDR address, u8 reason);
u8 btsnd_hcic_link_key_req_reply(BD_ADDR address, LINK_KEY key);
u8 btsnd_hcic_link_key_neg_reply(BD_ADDR address);
u8 btsnd_hcic_pin_code_req_reply(BD_ADDR address, u8 size, u8* pin);
u8 btsnd_hcic_pin_code_neg_reply(BD_ADDR address);
u8 btsnd_hcic_change_conn_type(u16 handle, u16 packetTypes);
u8 btsnd_hcic_auth_request(u16 handle);
u8 btsnd_hcic_set_conn_encrypt(u16 handle, u8 isOn);
u8 btsnd_hcic_rmt_name_req(BD_ADDR address, u8 repetitionMode, u8 scanMode, u16 clockOffset);
u8 btsnd_hcic_rmt_name_req_cancel(BD_ADDR address);
u8 btsnd_hcic_rmt_features_req(u16 handle);
u8 btsnd_hcic_rmt_ver_req(u16 handle);
u8 btsnd_hcic_read_rmt_clk_offset(u16 handle);
u8 btsnd_hcic_setup_esco_conn(u16 handle, u32 sendBandwidth, u32 receiveBandwidth, u16 latency, u16 format, u8 effort,
                              u16 packetTypes);
void btsnd_hcic_accept_esco_conn(void* message, BD_ADDR address, u32 sendBandwidth, u32 receiveBandwidth, u16 latency,
                                 u16 format, u8 effort, u16 packetTypes);
void btsnd_hcic_reject_esco_conn(void* message, BD_ADDR address, u8 reason);
u8 btsnd_hcic_hold_mode(void* message, u16 handle, u16 maxTime, u16 minTime);
u8 btsnd_hcic_sniff_mode(void* message, u16 handle, u16 maxTime, u16 minTime, u16 attempt, u16 timeout);
u8 btsnd_hcic_exit_sniff_mode(void* message, u16 handle);
u8 btsnd_hcic_park_mode(void* message, u16 handle, u16 maxTime, u16 minTime);
u8 btsnd_hcic_exit_park_mode(void* message, u16 handle);
u8 btsnd_hcic_qos_setup(u16 handle, u8 flags, u8 type, u32 tokenRate, u32 peakBandwidth, u32 latency,
                        u32 delayVariation);
u8 btsnd_hcic_switch_role(BD_ADDR address, u8 role);
u8 btsnd_hcic_read_policy_set(u16 handle);
u8 btsnd_hcic_write_policy_set(u16 handle, u16 policy);
u8 btsnd_hcic_reset(void);
void btsnd_hcic_set_event_filter(void* message, u8 filter, u8 condition, u8* values, u8 size);
u8 btsnd_hcic_write_pin_type(u8 type);
void btsnd_hcic_read_stored_key(void* message, BD_ADDR address, u8 isAll);
void btsnd_hcic_write_stored_key(void* message, u8 count, BD_ADDR* addresses, LINK_KEY* keys);
u8 btsnd_hcic_delete_stored_key(BD_ADDR address, u8 isAll);
void btsnd_hcic_change_name(void* message, BD_NAME name);
void btsnd_hcic_write_page_tout(void* message, u16 timeout);
void btsnd_hcic_write_scan_enable(void* message, u8 scans);
void btsnd_hcic_write_pagescan_cfg(void* message, u16 period, u16 window);
void btsnd_hcic_write_inqscan_cfg(void* message, u16 period, u16 window);
u8 btsnd_hcic_write_auth_enable(u8 isOn);
u8 btsnd_hcic_write_encr_mode(u8 mode);
void btsnd_hcic_write_dev_class(void* message, DEV_CLASS deviceClass);
void btsnd_hcic_write_voice_settings(void* message, u16 settings);
void btsnd_hcic_write_auto_flush_tout(void* message, u16 handle, u16 timeout);
u8 btsnd_hcic_set_host_buf_size(u16 dataSize, u8 voiceSize, u16 dataCount, u16 voiceCount);
u8 btsnd_hcic_write_link_super_tout(u16 handle, u16 timeout);
void btsnd_hcic_write_cur_iac_lap(void* message, u8 count, ACCESS_CODE* const codes);
u8 btsnd_hcic_read_local_ver(void);
u8 btsnd_hcic_read_local_features(void);
void btsnd_hcic_read_buffer_size(void* message);
u8 btsnd_hcic_read_bd_addr(void);
u8 btsnd_hcic_get_link_quality(u16 handle);
void btsnd_hcic_enable_test_mode(void* message);
u8 btsnd_hcic_read_rssi(u16 handle);
u8 btsnd_hcic_set_afh_channels(u8 first, u8 last);
void btsnd_hcic_write_inqscan_type(void* message, u8 type);
void btsnd_hcic_write_inquiry_mode(void* message, u8 mode);
void btsnd_hcic_write_pagescan_type(void* message, u8 type);
void btsnd_hcic_vendor_spec_cmd(void* message, u16 id, u8 size, u8* bytes);

#ifdef __cplusplus
}
#endif

#endif
