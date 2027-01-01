#ifndef REVOLUTION_BTE_L2CAP_H
#define REVOLUTION_BTE_L2CAP_H

#include "revolution/bte_internal.h"

#ifdef __cplusplus
extern "C" {
#endif

// The channels over a link (L2CAP)

#define L2C_DEFAULT_MTU 672
#define L2C_MIN_MTU 48
#define L2C_FIRST_CHANNEL 0x40
#define L2C_OFFSET 9 // Room for the headers of the lower layers
#define L2C_NO_TIMEOUT 0xFFFF

#define L2C_LOG(level, call) BT_LOG(gL2c.traceLevel, level, call)

enum {
    L2C_CONNECT_OK,
    L2C_CONNECT_PENDING,
    L2C_CONNECT_NO_SERVICE,
    L2C_CONNECT_SECURITY,
    L2C_CONNECT_NO_RESOURCES,
    L2C_CONNECT_TIMEOUT = 0xEEEE,
};

enum {
    L2C_CONFIG_OK,
    L2C_CONFIG_UNACCEPTABLE,
    L2C_CONFIG_UNKNOWN_OPTION = 3,
};

enum {
    L2C_WRITE_FAILED,
    L2C_WRITE_OK,
    L2C_WRITE_CONGESTED,
};

enum {
    L2C_PRIORITY_NORMAL,
    L2C_PRIORITY_HIGH,
};

typedef struct L2cFlow {
    u8 flags;
    u8 type;
    u32 tokenRate;
    u32 bucketSize;
    u32 peakBandwidth;
    u32 latency;
    u32 delayVariation;
} L2cFlow;

typedef struct L2cRetransmit {
    u8 mode;
    u8 window;
    u8 maxCount;
    u16 timeout;
    u16 monitorTimeout;
    u16 packetSize;
    u8 sendPool;
    u16 sendSize;
    u8 receivePool;
} L2cRetransmit;

typedef struct L2cConfig {
    u16 result;
    u8 hasMtu;
    u16 mtu;
    u8 hasFlow;
    L2cFlow flow;
    u8 hasFlushTimeout;
    u16 flushTimeout;
    u8 hasRetransmit;
    L2cRetransmit retransmit;
    u16 _3C;
    u16 flags;
} L2cConfig;

// What the user of a service gives
typedef struct L2cCallbacks {
    void (*onConnect)(BD_ADDR address, u16 channel, u16 service, u8 id);
    void (*onConnected)(u16 channel, u16 result);
    void (*onPending)(u16 channel);
    void (*onConfig)(u16 channel, L2cConfig* config);
    void (*onConfigured)(u16 channel, L2cConfig* config);
    void (*onDisconnect)(u16 channel, u8 mustAnswer);
    void (*onDisconnected)(u16 channel, u16 result);
    void (*onQosViolation)(BD_ADDR address);
    void (*onData)(u16 channel, BT_HDR* message);
    void (*onCongestion)(u16 channel, u8 isCongested);
} L2cCallbacks;

typedef void (*L2cEchoCallback)(u16 result);
typedef u8 (*L2cCompressCallback)(BD_ADDR address, int a, int b, int c, int d, int e, int f, u8** pool, u32* size);

u8 L2CA_Register(u16 service, L2cCallbacks* callbacks);
void L2CA_Deregister(u16 service);
u16 L2CA_ConnectReq(u16 service, BD_ADDR address);
u8 L2CA_ConnectRsp(BD_ADDR address, u8 id, u16 channel, u16 result, u16 status);
u8 L2CA_ConfigReq(u16 channel, L2cConfig* config);
u8 L2CA_ConfigRsp(u16 channel, L2cConfig* config);
u8 L2CA_DisconnectReq(u16 channel);
u8 L2CA_DisconnectRsp(u16 channel);
u8 L2CA_DataWrite(u16 channel, BT_HDR* message);
u8 L2CA_SetIdleTimeout(u16 channel, u16 timeout, u8 isForAll);
u8 L2CA_SetIdleTimeoutByBdAddr(BD_ADDR address, u16 timeout);
void L2CA_RegisterCompression(L2cCompressCallback callback, int unused);
u8 L2CA_SetDesireRole(u8 role);

// ----------------------------------------------------------------------------------------------------------- Internal

#define L2C_LINKS 4
#define L2C_CHANNELS 10
#define L2C_SERVICES 8

typedef enum L2cChannelState {
    L2C_CHANNEL_CLOSED,
    L2C_CHANNEL_SECURITY_OUT,
    L2C_CHANNEL_SECURITY_IN,
    L2C_CHANNEL_WAIT_PEER_CONNECT,
    L2C_CHANNEL_WAIT_USER_CONNECT,
    L2C_CHANNEL_CONFIG,
    L2C_CHANNEL_OPEN,
    L2C_CHANNEL_WAIT_PEER_DISCONNECT,
    L2C_CHANNEL_WAIT_USER_DISCONNECT,
} L2cChannelState;

typedef enum L2cLinkState {
    L2C_LINK_DISCONNECTED,
    L2C_LINK_HOLDING,
    L2C_LINK_WAIT_SWITCH,
    L2C_LINK_CONNECTING,
    L2C_LINK_CONNECTED,
    L2C_LINK_DISCONNECTING,
} L2cLinkState;

typedef struct L2cService {
    u8 isUsed;
    u16 service;
    L2cCallbacks callbacks;
} L2cService;

typedef struct L2cChannel {
    u8 isUsed;
    L2cChannelState state;
    struct L2cChannel* next;
    struct L2cChannel* prev;
    struct L2cLink* link;
    u16 localId;
    u16 remoteId;
    BtTimer timer;
    L2cService* service;
    u8 configDone;
    u8 localRequest;
    u8 remoteRequest;
    u8 flags;
    u16 receiveMtu;
    u16 sendMtu;
    u16 flushTimeout;
    L2cFlow receiveFlow;
    L2cFlow sendFlow;
    BtQueue held;
} L2cChannel;

typedef struct L2cLink {
    u8 isUsed;
    L2cLinkState state;
    L2cChannel* firstChannel;
    L2cChannel* lastChannel;
    BtTimer timer;
    u16 handle;
    BD_ADDR address;
    u8 role;
    u8 request;
    u16 flushTimeout;
    u16 quota;
    u16 window;
    u16 notAcked;
    u16 congestionStart;
    u16 congestionEnd;
    u16 congestionDiscard;
    u8 isSendingSegments;
    u8 isCongested;
    BtQueue sending;
    BT_HDR* partial;
    L2cEchoCallback echoCallback;
    u16 idleTimeout;
    u8 priority;
} L2cLink;

typedef struct L2c {
    u8 traceLevel;
    u8 wantedRole;
    u16 bufferCount;
    u16 controllerWindow;
    L2cLink links[L2C_LINKS];
    L2cChannel channels[L2C_CHANNELS];
    L2cService services[L2C_SERVICES];
    L2cChannel* firstFree;
    L2cChannel* lastFree;
    u16 linkCount;
    u16 idleTimeout;
    L2cLink* currentLink;
    BtQueue received;
    BtTimer receivedTimer;
    u8 compressPool;
} L2c;

extern L2c gL2c;

BT_HDR* l2cap_link_chk_pkt_start(BT_HDR* message);
u8 l2cap_link_chk_pkt_end(void);
void l2c_init(void);

#ifdef __cplusplus
}
#endif

#endif
