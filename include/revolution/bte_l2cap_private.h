#ifndef REVOLUTION_BTE_L2CAP_PRIVATE_H
#define REVOLUTION_BTE_L2CAP_PRIVATE_H

#include "revolution/bte_l2cap.h"
#include "revolution/bte_manager_private.h"

#ifdef __cplusplus
extern "C" {
#endif

// What only the units of the channels use

#define L2C_PACKET_TYPE(handle) (((handle) >> 12) & 3)
#define L2C_PACKET_HANDLE(handle) ((handle)&0xFFF)
#define L2C_PACKET_START 2

#define L2C_IS_BAD_SERVICE(service) (((service)&0x101) != 1)

#define L2C_MAX_MTU 1691
#define L2C_BAD_HANDLE 0xFFFF
#define L2C_PACKET_HEADER 4 // Also the size of the header of the controller, and of a command

#define L2C_SIGNAL_CHANNEL 1
#define L2C_BROADCAST_CHANNEL 2

#define L2C_ROLE_MASTER 0
#define L2C_ROLE_SLAVE 1

#define L2C_ECHO_TIMEOUT 30
#define L2C_LINK_TIMEOUT 60
#define L2C_LINK_START_TIMEOUT 60
#define L2C_IDLE_TIMEOUT 2
#define L2C_PIN_TIMEOUT 120
#define L2C_SWITCH_TIMEOUT 10
#define L2C_CONNECT_TIME 60
#define L2C_PENDING_TIME 120
#define L2C_CONFIG_TIME 30
#define L2C_DISCONNECT_TIME 30

// What a channel has configured
#define L2C_IN_CONFIGURED 1
#define L2C_OUT_CONFIGURED 2

#define L2C_EVENT_TO_CONTROLLER 0x2100

#define L2C_DISCONNECT_OK 0
#define L2C_DISCONNECT_TIMEOUT 0xEEEE

enum {
    L2C_FLOW_NONE,
    L2C_FLOW_BEST_EFFORT,
    L2C_FLOW_GUARANTEED,
};

enum {
    L2C_COMMAND_REJECT = 1,
    L2C_COMMAND_CONNECT,
    L2C_COMMAND_CONNECT_ANSWER,
    L2C_COMMAND_CONFIG,
    L2C_COMMAND_CONFIG_ANSWER,
    L2C_COMMAND_DISCONNECT,
    L2C_COMMAND_DISCONNECT_ANSWER,
    L2C_COMMAND_ECHO,
    L2C_COMMAND_ECHO_ANSWER,
    L2C_COMMAND_INFO,
    L2C_COMMAND_INFO_ANSWER,
};

enum {
    L2C_REJECT_UNKNOWN,
    L2C_REJECT_TOO_BIG,
    L2C_REJECT_BAD_CHANNEL,
};

enum {
    L2C_OPTION_MTU = 1,
    L2C_OPTION_FLUSH_TIMEOUT,
    L2C_OPTION_FLOW,
    L2C_OPTION_RETRANSMIT,
};

enum {
    L2C_ECHO_OK,
    L2C_ECHO_NO_LINK,
    L2C_ECHO_NO_ANSWER,
};

// Events of a channel: from the link, from the peer and from the user
enum {
    L2C_EVENT_LINK_CONNECTED = 0,
    L2C_EVENT_LINK_FAILED = 1,
    L2C_EVENT_LINK_CONNECT = 2,
    L2C_EVENT_LINK_DISCONNECTED = 3,
    L2C_EVENT_LINK_QOS = 6,
    L2C_EVENT_SECURITY_OK = 7,
    L2C_EVENT_SECURITY_FAILED = 8,
    L2C_EVENT_PEER_CONNECT = 10,
    L2C_EVENT_PEER_CONNECTED = 11,
    L2C_EVENT_PEER_PENDING = 12,
    L2C_EVENT_PEER_REJECTED = 13,
    L2C_EVENT_PEER_CONFIG = 14,
    L2C_EVENT_PEER_CONFIGURED = 15,
    L2C_EVENT_PEER_CONFIG_REJECTED = 16,
    L2C_EVENT_PEER_DISCONNECT = 17,
    L2C_EVENT_PEER_DISCONNECTED = 18,
    L2C_EVENT_PEER_DATA = 19,
    L2C_EVENT_CONNECT = 20,
    L2C_EVENT_ACCEPT = 21,
    L2C_EVENT_REJECT = 22,
    L2C_EVENT_CONFIG = 23,
    L2C_EVENT_CONFIG_ACCEPT = 24,
    L2C_EVENT_CONFIG_REJECT = 25,
    L2C_EVENT_DISCONNECT = 26,
    L2C_EVENT_DISCONNECT_ACCEPT = 27,
    L2C_EVENT_WRITE = 29,
    L2C_EVENT_TIMEOUT = 30,
};

typedef struct L2cConnectInfo {
    BD_ADDR address;
    u8 status;
    u16 service;
    u16 result;
    u16 resultStatus;
    u16 remoteId;
} L2cConnectInfo;

void l2c_csm_execute(L2cChannel* channel, u16 event, void* data);

void l2c_rcv_acl_data(BT_HDR* message);
void l2c_process_timeout(BtTimer* timer);
void l2c_process_held_packets(u8 isTimeout);

void l2c_link_timeout(L2cLink* link);
void l2c_link_adjust_allocation(void);
void l2c_link_check_send_pkts(L2cLink* link, L2cChannel* channel, BT_HDR* message);
u8 l2c_link_hci_disc_comp(u16 handle, u8 reason);
void l2c_link_sec_comp(BD_ADDR address, void* data, u8 status);

L2cLink* l2cu_allocate_lcb(BD_ADDR address);
L2cLink* l2cu_find_lcb_by_bd_addr(BD_ADDR address);
L2cLink* l2cu_find_lcb_by_handle(u16 handle);
L2cLink* l2cu_find_lcb_by_state(L2cLinkState state);
void l2cu_release_lcb(L2cLink* link);
u8 l2cu_get_conn_role(L2cLink* link);
u8 l2cu_lcb_disconnecting(void);
u8 l2cu_create_conn(L2cLink* link);
u8 l2cu_create_conn_after_switch(L2cLink* link);
void l2cu_release_ccb(L2cChannel* channel);
u8 l2cu_process_peer_cfg_req(L2cChannel* channel, L2cConfig* config);
void l2cu_process_peer_cfg_rsp(L2cChannel* channel, L2cConfig* config);
void l2cu_process_our_cfg_req(L2cChannel* channel, L2cConfig* config);
void l2cu_process_our_cfg_rsp(L2cChannel* channel, L2cConfig* config);
void l2cu_send_peer_connect_req(L2cChannel* channel);
void l2cu_send_peer_connect_rsp(L2cChannel* channel, u16 result, u16 status);
void l2cu_send_peer_config_req(L2cChannel* channel, L2cConfig* config);
void l2cu_send_peer_config_rsp(L2cChannel* channel, L2cConfig* config);
void l2cu_send_peer_disc_req(L2cChannel* channel);
L2cChannel* l2cu_allocate_ccb(L2cLink* link);
L2cChannel* l2cu_find_ccb_by_cid(L2cLink* link, u16 id);
L2cService* l2cu_allocate_rcb(u16 service);
L2cService* l2cu_find_rcb_by_psm(u16 service);
void l2cu_release_rcb(L2cService* service);
void l2cu_reject_connection(L2cLink* link, u16 remoteId, u8 request, u16 result);
void l2cu_send_peer_cmd_reject(L2cLink* link, u16 reason, u8 request, u16 a, u16 b);
void l2cu_send_peer_config_rej(L2cChannel* channel, u8* data, u16 size, u16 rejectedSize);
void l2cu_send_peer_disc_rsp(L2cLink* link, u8 request, u16 localId, u16 remoteId);
void l2cu_send_peer_echo_req(L2cLink* link, u8* data, u16 size);
void l2cu_send_peer_echo_rsp(L2cLink* link, u8 request, u8* data, u16 size);
void l2cu_send_peer_info_rsp(L2cLink* link, u8 request, u16 type);

u8 BTM_IsDeviceUp(void);
u8* BTM_ReadLocalFeatures(void);
u8 BTM_ReadPowerMode(BD_ADDR address, u8* mode);
u8 BTM_SwitchRole(BD_ADDR address, u8 role, BtmCallback callback);
BtmInquiryInfo* BTM_InqDbRead(BD_ADDR address);
u8 btm_sec_is_bonding(u16 handle);
u8 btm_sec_l2cap_access_req(BD_ADDR address, u16 service, u16 handle, u8 isOut, BtmSecurityCallback callback);
void btm_sec_abort_access_req(BD_ADDR address);
u8 btm_sec_disconnect(u16 handle, u8 reason);
BtmDevice* btm_find_dev(BD_ADDR address);
void btm_acl_created(BD_ADDR address, DEV_CLASS deviceClass, BD_NAME name, u16 handle, u8 role);
void btm_acl_removed(BD_ADDR address);
void btm_sco_acl_removed(BD_ADDR address);
void btm_remove_sco_links(BD_ADDR address);
u8 btm_is_sco_active_by_bdaddr(BD_ADDR address);

u8 btsnd_hcic_create_conn(BD_ADDR address, u16 packetTypes, u8 repetitionMode, u8 scanMode, u16 clockOffset,
                          u8 canSwitch);
void btsnd_hcic_accept_conn(void* message, BD_ADDR address, u8 role);
void btsnd_hcic_reject_conn(void* message, BD_ADDR address, u8 reason);
void btsnd_hcic_write_auto_flush_tout(void* message, u16 handle, u16 timeout);

#ifdef __cplusplus
}
#endif

#endif
