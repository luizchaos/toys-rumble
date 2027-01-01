#ifndef REVOLUTION_BTE_INTERNAL_H
#define REVOLUTION_BTE_INTERNAL_H

#include "revolution/bte.h"

#ifdef __cplusplus
extern "C" {
#endif

// What the units of the Bluetooth stack share. The function names are the ones of the stack.

// ----------------------------------------------------------------------------------------------------------- Messages

// The data of the radio is little-endian, and the one of the services is big-endian

#define BT_PUT8(data, value)                                                                                           \
    do {                                                                                                               \
        *(data)++ = (u8)(value);                                                                                       \
    } while (0)

#define BT_PUT16(data, value)                                                                                          \
    do {                                                                                                               \
        *(data)++ = (u8)(value);                                                                                       \
        *(data)++ = (u8)((value) >> 8);                                                                                \
    } while (0)

#define BT_PUT32(data, value)                                                                                          \
    do {                                                                                                               \
        *(data)++ = (u8)(value);                                                                                       \
        *(data)++ = (u8)((value) >> 8);                                                                                \
        *(data)++ = (u8)((value) >> 16);                                                                               \
        *(data)++ = (u8)((value) >> 24);                                                                               \
    } while (0)

#define BT_PUT_REVERSED(data, src, size)                                                                               \
    do {                                                                                                               \
        int byte;                                                                                                      \
        for (byte = 0; byte < (size); byte++) {                                                                        \
            *(data)++ = (u8)(src)[((size) - 1) - byte];                                                                \
        }                                                                                                              \
    } while (0)

#define BT_PUT_ARRAY(data, src, size)                                                                                  \
    do {                                                                                                               \
        int byte;                                                                                                      \
        for (byte = 0; byte < (size); byte++) {                                                                        \
            *(data)++ = (u8)(src)[byte];                                                                               \
        }                                                                                                              \
    } while (0)

#define BT_PUT_ADDRESS(data, src) BT_PUT_REVERSED(data, src, BD_ADDR_LEN)
#define BT_PUT_CLASS(data, src) BT_PUT_REVERSED(data, src, DEV_CLASS_LEN)

#define BT_PUT16_BE(data, value)                                                                                       \
    do {                                                                                                               \
        *(data)++ = (u8)((value) >> 8);                                                                                \
        *(data)++ = (u8)(value);                                                                                       \
    } while (0)

#define BT_PUT32_BE(data, value)                                                                                       \
    do {                                                                                                               \
        *(data)++ = (u8)((value) >> 24);                                                                               \
        *(data)++ = (u8)((value) >> 16);                                                                               \
        *(data)++ = (u8)((value) >> 8);                                                                                \
        *(data)++ = (u8)(value);                                                                                       \
    } while (0)

#define BT_GET8(data, value)                                                                                           \
    do {                                                                                                               \
        (value) = (u8)(*(data));                                                                                       \
        (data) += 1;                                                                                                   \
    } while (0)

#define BT_GET16(data, value)                                                                                          \
    do {                                                                                                               \
        (value) = (u16)((u16)(*(data)) + ((u16)(*((data) + 1)) << 8));                                                 \
        (data) += 2;                                                                                                   \
    } while (0)

#define BT_GET32(data, value)                                                                                          \
    do {                                                                                                               \
        (value) = ((u32)(*(data)) + ((u32)(*((data) + 1)) << 8) + ((u32)(*((data) + 2)) << 16) +                       \
                   ((u32)(*((data) + 3)) << 24));                                                                      \
        (data) += 4;                                                                                                   \
    } while (0)

#define BT_GET_REVERSED(data, dst, size)                                                                               \
    do {                                                                                                               \
        int byte;                                                                                                      \
        u8* end = (u8*)(dst) + (size)-1;                                                                               \
        for (byte = 0; byte < (size); byte++) {                                                                        \
            *end-- = *(data)++;                                                                                        \
        }                                                                                                              \
    } while (0)

#define BT_GET_ADDRESS(data, dst) BT_GET_REVERSED(data, dst, BD_ADDR_LEN)
#define BT_GET_CLASS(data, dst) BT_GET_REVERSED(data, dst, DEV_CLASS_LEN)

#define BT_GET16_BE(data, value)                                                                                       \
    do {                                                                                                               \
        (value) = (u16)(((u16)(*(data)) << 8) + (u16)(*((data) + 1)));                                                 \
        (data) += 2;                                                                                                   \
    } while (0)

#define BT_GET32_BE(data, value)                                                                                       \
    do {                                                                                                               \
        (value) = ((u32)(*((data) + 3)) + ((u32)(*((data) + 2)) << 8) + ((u32)(*((data) + 1)) << 16) +                 \
                   ((u32)(*(data)) << 24));                                                                            \
        (data) += 4;                                                                                                   \
    } while (0)

#define BT_GET_ARRAY(data, dst, size)                                                                                  \
    do {                                                                                                               \
        int byte;                                                                                                      \
        for (byte = 0; byte < (size); byte++) {                                                                        \
            ((u8*)(dst))[byte] = *(data)++;                                                                            \
        }                                                                                                              \
    } while (0)

// Event of a message: who it is for
#define BT_EVENT_MASK 0xFF00
#define BT_EVENT_HCI 0x1000
#define BT_EVENT_ACL_DATA 0x1100
#define BT_EVENT_SCO_DATA 0x1200
#define BT_EVENT_HCI_ERROR 0x1300
#define BT_EVENT_COMMAND 0x1600
#define BT_EVENT_SEGMENTS_SENT 0x1900
#define BT_EVENT_TO_COMMAND 0x2000
#define BT_EVENT_TO_ACL 0x2100
#define BT_EVENT_TO_SCO 0x2200

#define BT_DATA(message) ((u8*)((message) + 1) + (message)->offset)

extern const BD_ADDR bd_addr_null;
extern const BD_ADDR BT_BD_ANY;

void bdcpy(BD_ADDR dst, const BD_ADDR src);
int bdcmp(const BD_ADDR a, const BD_ADDR b);

// ---------------------------------------------------------------------------------------------------------------- Log

typedef enum BtTraceLevel {
    BT_LEVEL_NONE,
    BT_LEVEL_ERROR,
    BT_LEVEL_WARNING,
    BT_LEVEL_API,
    BT_LEVEL_EVENT,
    BT_LEVEL_DEBUG,
} BtTraceLevel;

#define BT_TRACE_ERROR 0
#define BT_TRACE_WARNING 1
#define BT_TRACE_API 2
#define BT_TRACE_EVENT 3
#define BT_TRACE_DEBUG 4

#define BTA_TRACE 0x500
#define HCI_TRACE 0x70000
#define L2C_TRACE 0x80000
#define RFC_TRACE 0x90000
#define SDP_TRACE 0xA0000
#define GAP_TRACE 0xE0000
#define HID_TRACE 0x1E0000
#define BTM_TRACE 0xD0000

#define BT_LOG(current, level, call)                                                                                   \
    if ((current) >= BT_LEVEL_##level) {                                                                               \
        call;                                                                                                          \
    }

#define BTA_LOG(level, call) BT_LOG(appl_trace_level, level, call)
#define HCI_LOG(level, call) call

void LogMsg_0(u32 mask, const char* format);
void LogMsg_1(u32 mask, const char* format, u32 a);
void LogMsg_2(u32 mask, const char* format, u32 a, u32 b);
void LogMsg_3(u32 mask, const char* format, u32 a, u32 b, u32 c);
void LogMsg_4(u32 mask, const char* format, u32 a, u32 b, u32 c, u32 d);
void LogMsg_5(u32 mask, const char* format, u32 a, u32 b, u32 c, u32 d, u32 e);
void LogMsg_6(u32 mask, const char* format, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f);

// ------------------------------------------------------------------------------------------ Kernel: buffers and timers

// There is only one task: an alarm runs it

#define GKI_TASK 2
#define GKI_TASKS 8
#define GKI_MAILBOXES 4
#define GKI_FIXED_POOLS 5
#define GKI_POOLS 9
#define GKI_NO_TASK 240
#define GKI_NO_POOL 0xFF

#define GKI_POOL_SMALL 1
#define GKI_POOL_COMMAND 2
#define GKI_POOL_ACL 3

#define GKI_COMMAND_SIZE 660
#define GKI_COMMAND_COUNT 45
#define GKI_ACL_SIZE 1800
#define GKI_ACL_COUNT 30

#define GKI_SUCCESS 0
#define GKI_FAILURE 1
#define GKI_RESTRICTED 1

#define GKI_MAILBOX_EVENT(mailbox) ((u16)(1 << (mailbox)))
#define GKI_TIMER0_EVENT 0x10
#define GKI_TIMER1_EVENT 0x20

typedef struct BtTimer {
    struct BtTimer* next;
    struct BtTimer* prev;
    void (*callback)(struct BtTimer* timer);
    s32 ticks; // After the previous timer
    u32 param;
    u16 event;
    u8 isActive;
} BtTimer;

typedef struct BtTimerQueue {
    BtTimer* first;
    BtTimer* last;
    s32 lastTicks; // Of all the timers
} BtTimerQueue;

typedef struct BtQueue {
    void* first;
    void* last;
    u16 count;
} BtQueue;

// Before each buffer
typedef struct GkiHeader {
    struct GkiHeader* next;
    u8 pool;
    u8 task;
    u8 state;
    u8 type;
} GkiHeader;

#define GKI_ALIGN(size) ((((size) + 3) / sizeof(u32)) * sizeof(u32))
#define GKI_EXTRA_SIZE (sizeof(GkiHeader) + sizeof(u32))
#define GKI_POOL_BYTES(size, count) ((GKI_ALIGN(size) + GKI_EXTRA_SIZE) * (count))

typedef struct GkiPool {
    GkiHeader* first;
    GkiHeader* last;
    u16 size;
    u16 count;
    u16 used;
    u16 maxUsed;
} GkiPool;

typedef struct GkiControl {
    u8 buffers0[GKI_POOL_BYTES(64, 48)];
    u8 buffers1[GKI_POOL_BYTES(128, 26)];
    u8 buffers2[GKI_POOL_BYTES(GKI_COMMAND_SIZE, GKI_COMMAND_COUNT)];
    u8 buffers3[GKI_POOL_BYTES(GKI_ACL_SIZE, GKI_ACL_COUNT)];
    u8 buffers4[GKI_POOL_BYTES(0x2000, 9)];
    u8* stacks[GKI_TASKS];
    u16 stackSizes[GKI_TASKS];
    char* taskNames[GKI_TASKS];
    u8 isTaskReady[GKI_TASKS];
    u16 taskEvents[GKI_TASKS];
    u16 waitedEvents[GKI_TASKS];
    u32 ticks;
    u32 idleCount;
    s16 disableDepth;
    s16 lockDepth;
    s16 interruptDepth;
    s32 ticksLeft;
    s32 firstTicks;
    s32 waitTimers[GKI_TASKS];
    s32 timers0[GKI_TASKS];
    s32 reloads0[GKI_TASKS];
    s32 timers1[GKI_TASKS];
    s32 reloads1[GKI_TASKS];
    GkiHeader* firstMessages[GKI_TASKS][GKI_MAILBOXES];
    GkiHeader* lastMessages[GKI_TASKS][GKI_MAILBOXES];
    GkiPool pools[GKI_POOLS];
    u8* poolStarts[GKI_POOLS];
    u8* poolEnds[GKI_POOLS];
    u16 poolStrides[GKI_POOLS];
    void* userPool;
    u16 restrictedPools; // Bits
    u8 sortedPools[GKI_POOLS];
    u8 poolCount;
    u8 timerDepth;
} GkiControl;

typedef struct GkiSystem {
    u8 depth;
    int interrupts[20];
} GkiSystem;

typedef struct Gki {
    GkiSystem system;
    GkiControl control;
} Gki;

extern Gki gGki;

void GKI_init(void);
void GKI_shutdown(void);
void GKI_run(void* task);
void GKI_exit_task(u8 task);
void GKI_delay(u32 time);
u8 GKI_send_event(u8 task, u16 event);
u8 GKI_get_taskid(void);
void GKI_enable(void);
void GKI_disable(void);
void GKI_exception(u16 code, char* text);
void* GKI_os_malloc(u32 size);
void GKI_os_free(void* data);
void GKI_sched_lock(void);
void GKI_sched_unlock(void);

void gki_buffer_init(void);
void* GKI_getpoolbuf(u8 pool);
void GKI_freebuf(void* buffer);
u16 GKI_get_buf_size(void* buffer);
u8 gki_chk_buf_damage(void* buffer);
void GKI_send_msg(u8 task, u8 mailbox, void* message);
void* GKI_read_mbox(u8 mailbox);
u8 GKI_create_pool(u16 size, u16 count, u8 isRestricted, void* data);
void GKI_delete_pool(u8 pool);
u8 GKI_set_pool_permission(u8 pool, u8 isRestricted);
void* GKI_find_buf_start(void* data);

void GKI_init_q(BtQueue* queue);
void GKI_enqueue(BtQueue* queue, void* buffer);
void GKI_enqueue_head(BtQueue* queue, void* buffer);
void* GKI_dequeue(BtQueue* queue);
void* GKI_remove_from_queue(BtQueue* queue, void* buffer);
void* GKI_getfirst(BtQueue* queue);
void* GKI_getnext(void* buffer);
u8 GKI_queue_is_empty(BtQueue* queue);

void gki_timers_init(void);
void gki_adjust_timer_count(s32 ticks);
u32 GKI_get_tick_count(void);
void GKI_start_timer(u8 index, s32 ticks, u8 isPeriodic);
void GKI_stop_timer(u8 index);
void GKI_init_timer_list(BtTimerQueue* queue);
u16 GKI_update_timer_list(BtTimerQueue* queue, s32 ticks);
void GKI_add_to_timer_list(BtTimerQueue* queue, BtTimer* timer);
void GKI_remove_from_timer_list(BtTimerQueue* queue, BtTimer* timer);

// Timers of the applications
typedef struct BtPeriodicTimers {
    BtTimerQueue queue;
    s32 period;
    u8 index;
} BtPeriodicTimers;

void ptim_init(BtPeriodicTimers* timers, u16 period, u8 index);
void ptim_timer_update(BtPeriodicTimers* timers);
void ptim_start_timer(BtPeriodicTimers* timers, BtTimer* timer, u16 event, s32 time);
void ptim_stop_timer(BtPeriodicTimers* timers, BtTimer* timer);

void utl_freebuf(void** buffer);

// ----------------------------------------------------------------------------------------------------- USB transport

typedef struct BtUsbIds {
    u16 vendor;
    u16 product;
} BtUsbIds;

typedef struct BtTransport {
    void (*init)(u8 task, u8 mailbox, u16 headerOffset);
    u8 (*open)(BtUsbIds* ids);
    void (*close)(void);
    u8 (*send)(BT_HDR* message);
    u32 (*handleEvent)(u16 event);
} BtTransport;

enum {
    UUSB_COMMAND,
    UUSB_EVENT,
    UUSB_ACL,
    UUSB_SCO,
};

#define UUSB_ON_OPEN 0
#define UUSB_ON_CLOSE 4

typedef void (*UusbCallback)(u8 event, s8 status);

typedef struct UusbConfig {
    u8 _0[4];
    u16 vendor;
    u16 product;
    u16 task;
    u8 _A;
    u8 flags;
} UusbConfig;

extern const BtTransport gBtUsbTransport;
extern BtTransport* gBtTransport;
extern BtUsbIds* gBtTransportIds;
extern volatile u32 gBtIsWaitingUsb;

void UUSB_Register(UusbConfig* config);
void UUSB_Open(UusbConfig* config, UusbCallback callback);
u16 UUSB_Read(u8 port, void* data, u16 size);
u16 UUSB_Write(u8 port, void* data, u16 size, void* message);
void UUSB_Close(void);
void UUSB_Unregister(void);

void bte_hcisu_send(BT_HDR* message, u16 event);
void bte_hcisu_task(u32 param);
void bte_hcisu_close(void);
void bta_ci_hci_msg_handler(void* message);
void bta_usb_close_evt(s8 status);

// ------------------------------------------------------------------------------------------------ Task of the stack

enum {
    BTU_TIMER_DEVICE = 1,
    BTU_TIMER_LINK = 2,
    BTU_TIMER_CHANNEL = 3,
    BTU_TIMER_HOLD = 4,
    BTU_TIMER_SDP = 5,
    BTU_TIMER_DISCOVERY = 8,
    BTU_TIMER_ACL = 9,
    BTU_TIMER_REMOTE_NAME = 10,
    BTU_TIMER_RFC_MUX = 11,
    BTU_TIMER_RFC_PORT = 12,
    BTU_TIMER_USER = 22,
    BTU_TIMER_COMMAND = 60,
    BTU_TIMER_HID_HOST = 66,
    BTU_TIMER_COMPRESS = 73,
};

#define BTU_TIMER_CALLBACKS 2
#define BTU_EVENT_CALLBACKS 6

typedef struct BtuTimerCallback {
    BtTimer* timer;
    void (*callback)(BtTimer* timer);
} BtuTimerCallback;

typedef struct BtuEventCallback {
    u16 event;
    void (*callback)(BT_HDR* message);
} BtuEventCallback;

typedef struct Btu {
    BtuTimerCallback timerCallbacks[BTU_TIMER_CALLBACKS];
    BtuEventCallback eventCallbacks[BTU_EVENT_CALLBACKS];
    BtTimerQueue timers;
    BtTimer commandTimer;
    BtQueue waitingCommands;
    BtQueue sentCommands;
    u16 aclDataSize;
    u16 aclPacketSize;
    u16 commandWindow;
    u8 isResetComplete;
} Btu;

extern Btu gBtu;

void BTE_Init(void);
void BTE_InitStack(void);
void btu_init_core(void);
void btu_task_init(void);
void btu_task_msg_handler(void);
void btu_start_timer(BtTimer* timer, u16 event, u32 ticks);
void btu_stop_timer(BtTimer* timer);
void btu_hcif_process_event(BT_HDR* message);
void btu_hcif_send_cmd(BT_HDR* message);
void btu_hcif_cmd_timeout(void);

// ------------------------------------------------------------------------------------------------------ Applications

enum {
    BTA_ID_SYSTEM = 0,
    BTA_ID_DEVICE = 1,
    BTA_ID_SEARCH = 2,
    BTA_ID_HID_HOST = 23,
    BTA_ID_COUNT = 26,
};

#define BTA_EVENT(id, event) (((id) << 8) + (event))

enum {
    BTA_CONN_OPEN,
    BTA_CONN_CLOSE,
    BTA_APP_OPEN,
    BTA_APP_CLOSE,
    BTA_SCO_OPEN,
    BTA_SCO_CLOSE,
    BTA_CONN_IDLE,
    BTA_CONN_BUSY,
};

typedef void (*BtaConnCallback)(u8 status, u8 id, u8 app, BD_ADDR address);

typedef struct BtaApp {
    u8 (*onEvent)(BT_HDR* message); // TRUE to free the message
    void (*disable)(void);
} BtaApp;

typedef struct BtaConfig {
    u16 mailboxEvent;
    u8 mailbox;
    u8 timer;
    u8 traceLevel;
} BtaConfig;

typedef struct BtaSystem {
    BtaApp* apps[BTA_ID_COUNT];
    BtPeriodicTimers timers;
    u8 hasNoTimers;
    u8 task;
    u8 hasNoEvents;
    BtaConnCallback roleCallback;
    BtaConnCallback powerCallback;
    BtaConnCallback compressCallback;
} BtaSystem;

extern BtaSystem gBtaSystem;
extern BtaConfig* gBtaConfig;
extern u8 appl_trace_level;

void bta_sys_init(void);
void bta_sys_event(BT_HDR* message);
void bta_sys_timer_update(void);
void bta_sys_register(u8 id, const BtaApp* app);
void bta_sys_sendmsg(void* message);
void bta_sys_start_timer(BtTimer* timer, u16 event, s32 time);
void bta_sys_stop_timer(BtTimer* timer);
void bta_sys_disable(void);
void bta_sys_disable_timers(void);
void bta_sys_rm_register(BtaConnCallback callback);
void bta_sys_compress_register(BtaConnCallback callback);
void bta_sys_pm_register(BtaConnCallback callback);
void bta_sys_conn_open(u8 id, u8 app, BD_ADDR address);
void bta_sys_conn_close(u8 id, u8 app, BD_ADDR address);
void bta_sys_sco_close(u8 id, u8 app, BD_ADDR address);
void bta_sys_idle(u8 id, u8 app, BD_ADDR address);
void bta_sys_busy(u8 id, u8 app, BD_ADDR address);

#ifdef __cplusplus
}
#endif

#endif
