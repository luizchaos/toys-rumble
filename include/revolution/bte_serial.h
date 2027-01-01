#ifndef REVOLUTION_BTE_SERIAL_H
#define REVOLUTION_BTE_SERIAL_H

#include "revolution/bte_internal.h"
#include "revolution/bte_l2cap.h"
#include "revolution/bte_manager_private.h"

#ifdef __cplusplus
extern "C" {
#endif

// The serial ports over a channel (RFCOMM)

#define RFC_PORTS 5
#define RFC_LINKS 1
#define RFC_MAX_PORT_ID 61

#define RFC_LOG(level, call) BT_LOG(gRfc.traceLevel, level, call)

#define RFC_SERVICE 3 // Of the channels
#define RFC_MTU 1691
#define RFC_DEFAULT_MTU 127
#define RFC_MIN_MTU 23
#define RFC_MAX_MTU 32767
#define RFC_HEADER_SIZE 5
#define RFC_OVERHEAD (RFC_HEADER_SIZE + 1)
#define RFC_CHANNEL_OVERHEAD 4

// Limits of the queues, in bytes and in messages
#define RFC_RECEIVE_LOW 5000
#define RFC_RECEIVE_HIGH 8000
#define RFC_RECEIVE_CRITICAL 12000
#define RFC_RECEIVE_LOW_COUNT 8
#define RFC_RECEIVE_HIGH_COUNT 16
#define RFC_SEND_HIGH 8000
#define RFC_SEND_HIGH_COUNT 16

// In seconds
#define RFC_CONNECT_TIME 120
#define RFC_START_TIME 60
#define RFC_ANSWER_TIME 60
#define RFC_UNUSED_TIME 60
#define RFC_RELEASE_TIME 2
#define RFC_DISCONNECT_TIME 3

#define RFC_OK 0
#define RFC_ERROR 1
#define RFC_ERROR_SECURITY 112

// How the other side is stopped
#define RFC_FLOW_UNKNOWN 0
#define RFC_FLOW_SIGNALS 1
#define RFC_FLOW_CREDITS 2

// ------------------------------------------------------------------------------------------------------- The frames

#define RFC_FRAME_START 0x2F
#define RFC_FRAME_ACCEPT 0x63
#define RFC_FRAME_REJECT 0x0F
#define RFC_FRAME_DISCONNECT 0x43
#define RFC_FRAME_DATA 0xEF
#define RFC_FRAME_SIZE 3

#define RFC_EXTENSION 1
#define RFC_COMMAND_BIT 2
#define RFC_POLL 0x10
#define RFC_ID_SHIFT 2

// The messages between the two multiplexers, in the port 0
#define RFC_MUX_PORT 0
#define RFC_MUX_PARAMETERS 0x80
#define RFC_MUX_PARAMETERS_SIZE 8
#define RFC_MUX_TEST 0x20
#define RFC_MUX_FLOW_ON 0xA0
#define RFC_MUX_FLOW_OFF 0x60
#define RFC_MUX_FLOW_SIZE 0
#define RFC_MUX_SIGNALS 0xE0
#define RFC_MUX_SIGNALS_SIZE 2
#define RFC_MUX_SIGNALS_BREAK_SIZE 3
#define RFC_MUX_UNKNOWN 0x10
#define RFC_MUX_UNKNOWN_SIZE 1
#define RFC_MUX_SETTINGS 0x90
#define RFC_MUX_SETTINGS_ASK_SIZE 1
#define RFC_MUX_SETTINGS_SIZE 8
#define RFC_MUX_STATUS 0x50
#define RFC_MUX_STATUS_SIZE 2

#define RFC_LAYER_SIGNALS 0
#define RFC_LAYER_CREDITS_ASK 0xF0
#define RFC_LAYER_CREDITS 0xE0
#define RFC_MAX_START_CREDITS 7

#define RFC_SIGNAL_STOP 0x02
#define RFC_SIGNAL_READY 0x04
#define RFC_SIGNAL_SEND 0x08
#define RFC_SIGNAL_RING 0x40
#define RFC_SIGNAL_VALID 0x80
#define RFC_SIGNAL_HAS_BREAK 2

#define RFC_SETTING_SPEED 1
#define RFC_SETTING_DATA_BITS 2
#define RFC_SETTING_STOP_BITS 4
#define RFC_SETTING_PARITY 8
#define RFC_SETTING_PARITY_TYPE 0x10
#define RFC_SETTING_XON 0x20
#define RFC_SETTING_XOFF 0x40
#define RFC_SETTING_XON_FLOW 0x300
#define RFC_SETTING_SEND_FLOW 0xC00
#define RFC_SETTING_READY_FLOW 0x3000
#define RFC_SETTING_ALL 0x3F7F

#define RFC_PORT_FLOW_SEND 0x0C
#define RFC_PORT_FLOW_READY 0x30

// A frame that came
typedef struct RfcFrame {
    u8 port;
    u8 type;
    u8 isCommand;
    u8 isLast;
    u8 isPoll;
    u8 credits;
    union {
        struct {
            u8 port;
            u8 type;
            u8 layer;
            u8 priority;
            u8 time;
            u16 mtu;
            u8 retries;
            u8 credits;
        } parameters;
        struct {
            u8* data;
            u16 size;
        } test;
        struct {
            u8 port;
            u8 signals;
            u8 hasBreak;
            u8 breakTime;
        } signals;
        struct {
            u8 isLast;
            u8 isCommand;
            u8 type;
        } unknown;
        struct {
            u8 port;
            u8 isQuestion;
            u8 speed;
            u8 dataBits;
            u8 stopBits;
            u8 parity;
            u8 parityType;
            u8 flow;
            u8 xon;
            u8 xoff;
            u16 mask;
        } settings;
        struct {
            u8 port;
            u8 status;
        } status;
    };
} RfcFrame;

// ------------------------------------------------------------------------------------------------------- The states

enum {
    RFC_LINK_IDLE,
    RFC_LINK_WAIT_CONNECT,
    RFC_LINK_CONFIG,
    RFC_LINK_WAIT_ACCEPT,
    RFC_LINK_WAIT_START,
    RFC_LINK_CONNECTED,
    RFC_LINK_WAIT_DISCONNECT,
};

enum {
    RFC_PORT_CLOSED,
    RFC_PORT_WAIT_ACCEPT,
    RFC_PORT_SECURITY_OUT,
    RFC_PORT_SECURITY_IN,
    RFC_PORT_OPENED,
    RFC_PORT_WAIT_DISCONNECT,
};

enum {
    PORT_CLOSED,
    PORT_OPENING,
    PORT_OPENED,
    PORT_CLOSING,
};

// The events of the frames are of the links and of the ports
enum {
    RFC_EVENT_START,
    RFC_EVENT_ACCEPT,
    RFC_EVENT_REJECT,
    RFC_EVENT_DISCONNECT,
    RFC_EVENT_DATA,
    RFC_EVENT_TIMEOUT,
    RFC_EVENT_BAD_FRAME = 50,
};

enum {
    RFC_LINK_EVENT_START = 6,
    RFC_LINK_EVENT_ANSWER,
    RFC_LINK_EVENT_CLOSE,
    RFC_LINK_EVENT_CONNECTED,
    RFC_LINK_EVENT_CONNECT,
    RFC_LINK_EVENT_CONFIGURED,
    RFC_LINK_EVENT_CONFIG,
    RFC_LINK_EVENT_QOS,
    RFC_LINK_EVENT_LOST,
};

enum {
    RFC_PORT_EVENT_OPEN = 9,
    RFC_PORT_EVENT_ANSWER = 11,
    RFC_PORT_EVENT_CLOSE,
    RFC_PORT_EVENT_CLEAR,
    RFC_PORT_EVENT_SEND,
    RFC_PORT_EVENT_SECURITY,
};

// The answers that a port waits for
#define RFC_WAIT_PARAMETERS 1
#define RFC_WAIT_SETTINGS_ASK 2
#define RFC_WAIT_SETTINGS 4
#define RFC_WAIT_SIGNALS 8
#define RFC_WAIT_STATUS 0x10

// --------------------------------------------------------------------------------------------- For the user of a port

#define PORT_EVENT_RECEIVED 1
#define PORT_EVENT_CHARACTER 2
#define PORT_EVENT_SEND_EMPTY 4
#define PORT_EVENT_SEND_SIGNAL 8
#define PORT_EVENT_READY_SIGNAL 0x10
#define PORT_EVENT_LINE_SIGNAL 0x20
#define PORT_EVENT_BREAK 0x40
#define PORT_EVENT_ERROR 0x80
#define PORT_EVENT_RING 0x100
#define PORT_EVENT_CONNECTED 0x200
#define PORT_EVENT_SEND_SIGNAL_ON 0x400
#define PORT_EVENT_READY_SIGNAL_ON 0x800
#define PORT_EVENT_LINE_SIGNAL_ON 0x1000
#define PORT_EVENT_OVERRUN 0x2000
#define PORT_EVENT_SENT 0x4000
#define PORT_EVENT_CONNECT_ERROR 0x8000
#define PORT_EVENT_FLOW 0x10000
#define PORT_EVENT_FLOW_ON 0x20000

#define PORT_SIGNAL_READY 1
#define PORT_SIGNAL_SEND 2
#define PORT_SIGNAL_RING 4
#define PORT_SIGNAL_LINE 8

#define PORT_STATUS_BREAK 1
#define PORT_STATUS_OVERRUN 2
#define PORT_STATUS_FAILED 0x10

#define PORT_RESULT_OK 0
#define PORT_RESULT_NO_RESOURCES 6
#define PORT_RESULT_START_FAILED 12
#define PORT_RESULT_PARAMETERS_FAILED 13
#define PORT_RESULT_SETTINGS_FAILED 14
#define PORT_RESULT_SECURITY_FAILED 15
#define PORT_RESULT_PEER_FAILED 16
#define PORT_RESULT_TIMEOUT 18
#define PORT_RESULT_CLOSED 19
#define PORT_RESULT_PAGE_TIMEOUT 24

// Of the exchange of the signals
#define PORT_CONTROL_SENT 1
#define PORT_CONTROL_CONFIRMED 2
#define PORT_CONTROL_RECEIVED 4
#define PORT_CONTROL_ANSWERED 8

typedef void (*PortCallback)(u32 events, u16 port);
typedef int (*PortDataCallback)(u16 port, void* data, u16 size);

typedef struct PortSettings {
    u8 speed;
    u8 dataBits;
    u8 stopBits;
    u8 parity;
    u8 parityType;
    u8 flow;
    u8 eventCharacter;
    u8 xon;
    u8 xoff;
} PortSettings;

typedef struct PortSignals {
    u8 signals;
    u8 breakTime;
    u8 mustDrop;
    u8 breakOrder;
    u8 isStopped;
} PortSignals;

typedef struct PortQueue {
    BtQueue queue;
    u8 isPeerStopped;
    u8 isUserStopped;
    u32 size;
    PortCallback callback;
} PortQueue;

// The multiplexer of a device
typedef struct RfcLink {
    BtTimer timer;
    BtQueue commands;
    u8 ports[RFC_MAX_PORT_ID + 1]; // Index plus one, 0 without a port
    BD_ADDR address;
    u16 channel;
    u16 peerMtu;
    u8 state;
    u8 isStarter;
    u8 isLocalConfigured;
    u8 isPeerConfigured;
    u8 mustRestart;
    u8 isPeerReady;
    u8 flow;
    u8 isCongested;
    u8 isCloser;
} RfcLink;

typedef struct RfcSession {
    u8 state;
    u8 waiting;
    RfcLink* link;
    BtTimer timer;
} RfcSession;

typedef struct RfcPort {
    u8 index; // Plus one
    u8 isUsed;
    u8 state;
    u8 service;
    u16 uuid;
    BD_ADDR address;
    u8 isServer;
    u8 id;
    u8 error;
    u8 lineStatus;
    u8 defaultSignals;
    u16 mtu;
    u16 peerMtu;
    PortQueue send;
    PortQueue receive;
    PortSettings settings;
    PortSettings peerSettings;
    PortSignals signals;
    PortSignals peerSignals;
    u8 control;
    u8 hasCharacterEvent;
    RfcSession session;
    u32 eventMask;
    PortCallback callback;
    PortCallback stateCallback;
    PortDataCallback dataCallback;
    u16 sendCredits;
    u16 receiveCredits;
    u16 maxCredits;
    u16 lowCredits;
    u16 criticalCount;
} RfcPort;

typedef struct Rfc {
    RfcFrame frame;
    L2cCallbacks callbacks;
    RfcLink* channelLinks[L2C_CHANNELS];
    u8 isPeerStopped;
    u8 lastLink;
    u8 lastPort;
    RfcPort ports[RFC_PORTS];
    RfcLink links[RFC_LINKS];
    u8 traceLevel;
} Rfc;

extern Rfc gRfc;

void RFCOMM_Init(void);

// -------------------------------------------------------------------------------- From the ports to the link

void RFCOMM_StartReq(RfcLink* link);
void RFCOMM_StartRsp(RfcLink* link, u16 result);
void RFCOMM_DlcEstablishReq(RfcLink* link, u8 id, u16 mtu);
void RFCOMM_DlcEstablishRsp(RfcLink* link, u8 id, u16 mtu, u16 result);
void RFCOMM_ParNegReq(RfcLink* link, u8 id, u16 mtu);
void RFCOMM_ParNegRsp(RfcLink* link, u8 id, u16 mtu, u8 layer, u8 credits);
void RFCOMM_PortNegReq(RfcLink* link, u8 id, PortSettings* settings);
void RFCOMM_PortNegRsp(RfcLink* link, u8 id, PortSettings* settings, u16 mask);
void RFCOMM_ControlReq(RfcLink* link, u8 id, PortSignals* signals);
void RFCOMM_FlowReq(RfcLink* link, u8 id, u8 isOn);
void RFCOMM_LineStatusReq(RfcLink* link, u8 id, u8 status);
void RFCOMM_DlcReleaseReq(RfcLink* link, u8 id);
void RFCOMM_DataReq(RfcLink* link, u8 id, BT_HDR* message);

// -------------------------------------------------------------------------------- From the link to the ports

void PORT_StartCnf(RfcLink* link, u16 result);
void PORT_StartInd(RfcLink* link);
void PORT_ParNegInd(RfcLink* link, u8 id, u16 mtu, u8 layer, u8 credits);
void PORT_ParNegCnf(RfcLink* link, u8 id, u16 mtu, u8 layer, u8 credits);
void PORT_DlcEstablishInd(RfcLink* link, u8 id, u16 mtu);
void PORT_DlcEstablishCnf(RfcLink* link, u8 id, u16 mtu, u16 result);
void PORT_PortNegInd(RfcLink* link, u8 id, PortSettings* settings, u16 mask);
void PORT_PortNegCnf(RfcLink* link, u8 id, PortSettings* settings, u16 result);
void PORT_ControlInd(RfcLink* link, u8 id, PortSignals* signals);
void PORT_ControlCnf(RfcLink* link, u8 id, PortSignals* signals);
void PORT_LineStatusInd(RfcLink* link, u8 id, u8 status);
void PORT_DlcReleaseInd(RfcLink* link, u8 id);
void PORT_CloseInd(RfcLink* link);
void Port_TimeOutCloseMux(RfcLink* link);
void PORT_DataInd(RfcLink* link, u8 id, BT_HDR* message);
void PORT_FlowInd(RfcLink* link, u8 id, u8 isOn);

int port_open_continue(RfcPort* port);
void port_start_control(RfcPort* port);
void port_start_par_neg(RfcPort* port);
void port_start_close(RfcPort* port);
u32 port_rfc_send_tx_data(RfcPort* port);
void port_rfc_closed(RfcPort* port, u8 result);
void port_get_credits(RfcPort* port, u8 credits);

RfcPort* port_allocate_port(u8 id, BD_ADDR address);
void port_set_defaults(RfcPort* port);
void port_select_mtu(RfcPort* port);
void port_release_port(RfcPort* port);
RfcLink* port_find_mcb(BD_ADDR address);
RfcPort* port_find_mcb_dlci_port(RfcLink* link, u8 id);
RfcPort* port_find_dlci_port(u8 id);
RfcPort* port_find_port(u8 id, BD_ADDR address);
u32 port_flow_control_user(RfcPort* port);
u32 port_get_signal_changes(RfcPort* port, u8 oldSignals, u8 signals);
void port_flow_control_peer(RfcPort* port, u8 isOn, u16 count);

// ------------------------------------------------------------------------------------------------- Inside of the link

void rfcomm_l2cap_if_init(void);
RfcLink* rfc_find_lcid_mcb(u16 channel);
void rfc_save_lcid_mcb(RfcLink* link, u16 channel);

void rfc_mx_sm_execute(RfcLink* link, u16 event, void* data);
void rfc_port_sm_execute(RfcPort* port, u16 event, void* data);

void rfc_process_pn(RfcLink* link, u8 isCommand, RfcFrame* frame);
void rfc_process_rpn(RfcLink* link, u8 isCommand, u8 isQuestion, RfcFrame* frame);
void rfc_process_msc(RfcLink* link, u8 isCommand, RfcFrame* frame);
void rfc_process_rls(RfcLink* link, u8 isCommand, RfcFrame* frame);
void rfc_process_nsc(RfcLink* link, RfcFrame* frame);
void rfc_process_test_rsp(RfcLink* link, BT_HDR* message);
void rfc_process_fcon(RfcLink* link, u8 isCommand);
void rfc_process_fcoff(RfcLink* link, u8 isCommand);
void rfc_process_l2cap_congestion(RfcLink* link, u8 isCongested);

void rfc_send_sabme(RfcLink* link, u8 id);
void rfc_send_ua(RfcLink* link, u8 id);
void rfc_send_dm(RfcLink* link, u8 id, u8 isPoll);
void rfc_send_disc(RfcLink* link, u8 id);
void rfc_send_buf_uih(RfcLink* link, u8 id, BT_HDR* message);
void rfc_send_pn(RfcLink* link, u8 id, u8 isCommand, u16 mtu, u8 layer, u8 credits);
void rfc_send_fcon(RfcLink* link, u8 isCommand);
void rfc_send_fcoff(RfcLink* link, u8 isCommand);
void rfc_send_msc(RfcLink* link, u8 id, u8 isCommand, PortSignals* signals);
void rfc_send_rls(RfcLink* link, u8 id, u8 isCommand, u8 status);
void rfc_send_nsc(RfcLink* link);
void rfc_send_rpn(RfcLink* link, u8 id, u8 isCommand, PortSettings* settings, u16 mask);
void rfc_send_test(RfcLink* link, u8 isCommand, BT_HDR* message);
void rfc_send_credit(RfcLink* link, u8 id, u8 credits);
u8 rfc_parse_data(RfcLink* link, RfcFrame* frame, BT_HDR* message);
void rfc_process_mx_message(RfcLink* link, BT_HDR* message);

u8 rfc_calc_fcs(u16 size, u8* data);
u8 rfc_check_fcs(u16 size, u8* data, u8 check);
RfcLink* rfc_alloc_multiplexer_channel(BD_ADDR address, u8 isStarter);
void rfc_release_multiplexer_channel(RfcLink* link);
void rfc_timer_start(RfcLink* link, u16 time);
void rfc_timer_stop(RfcLink* link);
void rfc_port_timer_start(RfcPort* port, u16 time);
void rfc_port_timer_stop(RfcPort* port);
void rfc_check_mcb_active(RfcLink* link);
void rfcomm_process_timeout(BtTimer* timer);
void rfc_sec_check_complete(BD_ADDR address, void* data, u8 result);
void rfc_port_closed(RfcPort* port);
void rfc_inc_credit(RfcPort* port, u8 credits);
void rfc_dec_credit(RfcPort* port);
void rfc_check_send_cmd(RfcLink* link, BT_HDR* message);

#ifdef __cplusplus
}
#endif

#endif
