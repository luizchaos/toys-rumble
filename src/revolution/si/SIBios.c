#include "revolution/os/OSAlarm.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSRtc.h"
#include "revolution/os/OSTime.h"
#include "revolution/si.h"
#include "revolution/vi.h"

// Each channel has an output, an input high and an input low register
#define CHANNEL_REG(chan, reg) (3 * (chan) + (reg))
#define SIPOLL 0x0C
#define SICOMCSR 0x0D
#define SISR 0x0E
#define SIBUF 0x20

volatile u32 __SIRegs[0x40] : 0xCD006400;

#define COMCSR_TSTART (1u << 0)
#define COMCSR_RDSTINTMSK (1u << 27)
#define COMCSR_RDSTINT (1u << 28)
#define COMCSR_COMERR (1u << 29)
#define COMCSR_TCINTMSK (1u << 30)
#define COMCSR_TCINT (1u << 31)

#define SR_WR (1u << 31)
#define SR_CHANNEL(chan) (0x0F000000 >> (8 * (chan)))

#define POLL_X_MASK 0x03FF0000
#define POLL_X_SHIFT 16
#define POLL_Y_MASK 0x0000FF00
#define POLL_Y_SHIFT 8
#define POLL_ENABLE(chan) (0x80000000 >> (31 - 7 + (chan)))

#define MAX_TRANSFER 128

#define SI_INTERRUPT 20
#define SI_INTERRUPT_MASK (0x80000000u >> SI_INTERRUPT)

#define MAX_HANDLERS 4

#define TYPE_ANSWER_SIZE 3
#define TYPE_DELAY OSMicrosecondsToTicks(65)

#define CMD_FIX_DEVICE 0x4E000000

#define ROUND_UP(value, align) (((u32)(value) + (align) - 1) & ~((align) - 1))

typedef struct SIControl {
    s32 chan;
    u32 poll;
    u32 inputSize;
    void* input;
    SICallback callback;
} SIControl;

typedef struct SIPacket {
    s32 chan;
    void* output;
    u32 outputSize;
    void* input;
    u32 inputSize;
    SICallback callback;
    OSTime fire;
} SIPacket;

typedef union SIComControl {
    u32 value;
    struct {
        u32 tcint : 1;
        u32 tcintmsk : 1;
        u32 comerr : 1;
        u32 rdstint : 1;
        u32 rdstintmsk : 1;
        u32 : 4;
        u32 outlngth : 7;
        u32 : 1;
        u32 inlngth : 7;
        u32 : 5;
        u32 channel : 2;
        u32 tstart : 1;
    } bits;
} SIComControl;

const char* __SIVersion = "<< RVL_SDK - SI \trelease build: Feb 27 2009 10:04:44 (0x4302_145) >>";

static SIControl Si = {-1, 0, 0, NULL, NULL};
static SIPacket Packet[SI_MAX_CHAN];
static OSAlarm Alarm[SI_MAX_CHAN];
static u32 Type[SI_MAX_CHAN] = {
    SI_ERROR_NO_RESPONSE,
    SI_ERROR_NO_RESPONSE,
    SI_ERROR_NO_RESPONSE,
    SI_ERROR_NO_RESPONSE,
};
static OSTime TypeTime[SI_MAX_CHAN];
static OSTime XferTime[SI_MAX_CHAN];
static SITypeAndStatusCallback TypeCallback[SI_MAX_CHAN][MAX_HANDLERS];
static __OSInterruptHandler RDSTHandler[MAX_HANDLERS];
u32 __PADFixBits;
static BOOL InputBufferValid[SI_MAX_CHAN];
static u32 InputBuffer[SI_MAX_CHAN][2];
static volatile u32 InputBufferVcount[SI_MAX_CHAN];

static BOOL __SITransfer(s32 chan, void* output, u32 outputSize, void* input, u32 inputSize, SICallback callback);
static BOOL SIGetResponseRaw(s32 chan);
static void GetTypeCallback(s32 chan, u32 error, OSContext* context);

BOOL SIBusy(void) {
    return Si.chan != -1 ? TRUE : FALSE;
}

BOOL SIIsChanBusy(s32 chan) {
    return Packet[chan].chan != -1 || Si.chan == chan;
}

static void ClearTransferInterrupt(void) {
    u32 reg;

    reg = __SIRegs[SICOMCSR];
    reg |= COMCSR_TCINT;
    reg &= ~COMCSR_TSTART;
    __SIRegs[SICOMCSR] = reg;
}

static u32 CompleteTransfer(void) {
    u32 status;
    u32 i;
    u32 count;
    u8* input;

    status = __SIRegs[SISR];
    ClearTransferInterrupt();

    if (Si.chan != -1) {
        XferTime[Si.chan] = __OSGetSystemTime();

        input = Si.input;
        count = Si.inputSize / 4;
        for (i = 0; i < count; i++) {
            *(u32*)input = __SIRegs[SIBUF + i];
            input += 4;
        }
        count = Si.inputSize & 3;
        if (count) {
            u32 word = __SIRegs[SIBUF + i];

            for (i = 0; i < count; i++) {
                *input++ = (u8)((word >> ((3 - i) * 8)) & 0xFF);
            }
        }

        if (__SIRegs[SICOMCSR] & COMCSR_COMERR) {
            status >>= 8 * (3 - Si.chan);
            status &= 0xF;
            if ((status & SI_ERROR_NO_RESPONSE) && !(Type[Si.chan] & SI_ERROR_BUSY)) {
                Type[Si.chan] = SI_ERROR_NO_RESPONSE;
            }
            if (status == 0) {
                status = SI_ERROR_COLLISION;
            }
        } else {
            TypeTime[Si.chan] = __OSGetSystemTime();
            status = 0;
        }
        Si.chan = -1;
    }
    return status;
}

static void StartNextTransfer(s32 chan) {
    int i;
    SIPacket* packet;

    for (i = 0; i < SI_MAX_CHAN; i++) {
        chan++;
        chan %= SI_MAX_CHAN;
        packet = &Packet[chan];
        if (packet->chan != -1 && packet->fire <= __OSGetSystemTime()) {
            if (__SITransfer(packet->chan, packet->output, packet->outputSize, packet->input, packet->inputSize,
                             packet->callback)) {
                OSCancelAlarm(&Alarm[chan]);
                packet->chan = -1;
            }
            break;
        }
    }
}

static void SIInterruptHandler(__OSInterrupt interrupt, OSContext* context) {
    u32 reg;

    reg = __SIRegs[SICOMCSR];

    if ((reg & (COMCSR_TCINT | COMCSR_TCINTMSK)) == (COMCSR_TCINT | COMCSR_TCINTMSK)) {
        s32 chan;
        u32 status;
        SICallback callback;

        chan = Si.chan;
        status = CompleteTransfer();
        callback = Si.callback;
        Si.callback = NULL;

        StartNextTransfer(chan);

        if (callback) {
            callback(chan, status, context);
        }

        status = __SIRegs[SISR];
        status &= SR_CHANNEL(chan);
        __SIRegs[SISR] = status;

        if (Type[chan] == SI_ERROR_BUSY && !SIIsChanBusy(chan)) {
            static u32 cmdTypeAndStatus = 0;

            SITransfer(chan, &cmdTypeAndStatus, 1, &Type[chan], TYPE_ANSWER_SIZE, GetTypeCallback, TYPE_DELAY);
        }
    }

    if ((reg & (COMCSR_RDSTINT | COMCSR_RDSTINTMSK)) == (COMCSR_RDSTINT | COMCSR_RDSTINTMSK)) {
        int i;
        u32 vcount;
        u32 x;

        vcount = VIGetCurrentLine() + 1;
        x = (Si.poll & POLL_X_MASK) >> POLL_X_SHIFT;

        for (i = 0; i < SI_MAX_CHAN; i++) {
            if (SIGetResponseRaw(i)) {
                InputBufferVcount[i] = vcount;
            }
        }

        // Wait until every polled channel answered in this round
        for (i = 0; i < SI_MAX_CHAN; i++) {
            if (!(Si.poll & POLL_ENABLE(i))) {
                continue;
            }
            if (InputBufferVcount[i] == 0 || InputBufferVcount[i] + (x / 2) < vcount) {
                return;
            }
        }

        for (i = 0; i < SI_MAX_CHAN; i++) {
            InputBufferVcount[i] = 0;
        }

        for (i = 0; i < MAX_HANDLERS; i++) {
            if (RDSTHandler[i]) {
                RDSTHandler[i](interrupt, context);
            }
        }
    }
}

BOOL SIEnablePollingInterrupt(BOOL enable) {
    BOOL enabled;
    BOOL previous;
    u32 reg;
    int i;

    enabled = OSDisableInterrupts();
    reg = __SIRegs[SICOMCSR];
    previous = (reg & COMCSR_RDSTINTMSK) ? TRUE : FALSE;
    if (enable) {
        reg |= COMCSR_RDSTINTMSK;
        for (i = 0; i < SI_MAX_CHAN; i++) {
            InputBufferVcount[i] = 0;
        }
    } else {
        reg &= ~COMCSR_RDSTINTMSK;
    }
    reg &= ~(COMCSR_TCINT | COMCSR_TSTART);
    __SIRegs[SICOMCSR] = reg;
    OSRestoreInterrupts(enabled);
    return previous;
}

BOOL SIUnregisterPollingHandler(__OSInterruptHandler handler) {
    BOOL enabled;
    int i;

    enabled = OSDisableInterrupts();
    for (i = 0; i < MAX_HANDLERS; i++) {
        if (RDSTHandler[i] == handler) {
            RDSTHandler[i] = NULL;
            for (i = 0; i < MAX_HANDLERS; i++) {
                if (RDSTHandler[i]) {
                    break;
                }
            }
            if (i == MAX_HANDLERS) {
                SIEnablePollingInterrupt(FALSE);
            }
            OSRestoreInterrupts(enabled);
            return TRUE;
        }
    }
    OSRestoreInterrupts(enabled);
    return FALSE;
}

void SIInit(void) {
    static BOOL Initialized = FALSE;

    if (Initialized) {
        return;
    }
    OSRegisterVersion(__SIVersion);

    Packet[0].chan = Packet[1].chan = Packet[2].chan = Packet[3].chan = -1;
    Si.poll = 0;
    SISetSamplingRate(0);

    while (__SIRegs[SICOMCSR] & COMCSR_TSTART) {
    }
    __SIRegs[SICOMCSR] = COMCSR_TCINT;

    __OSSetInterruptHandler(SI_INTERRUPT, SIInterruptHandler);
    __OSUnmaskInterrupts(SI_INTERRUPT_MASK);

    SIGetType(0);
    SIGetType(1);
    SIGetType(2);
    SIGetType(3);
    Initialized = TRUE;
}

static BOOL __SITransfer(s32 chan, void* output, u32 outputSize, void* input, u32 inputSize, SICallback callback) {
    BOOL enabled;
    u32 count;
    u32 i;
    u32 status;
    SIComControl control;

    enabled = OSDisableInterrupts();
    if (Si.chan != -1) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    status = __SIRegs[SISR];
    status &= SR_CHANNEL(chan);
    __SIRegs[SISR] = status;

    Si.chan = chan;
    Si.callback = callback;
    Si.inputSize = inputSize;
    Si.input = input;

    count = ROUND_UP(outputSize, 4) / 4;
    for (i = 0; i < count; i++) {
        __SIRegs[SIBUF + i] = ((u32*)output)[i];
    }

    control.value = __SIRegs[SICOMCSR];
    control.bits.tcint = 1;
    control.bits.tcintmsk = callback ? 1 : 0;
    control.bits.outlngth = (outputSize == MAX_TRANSFER) ? 0 : outputSize;
    control.bits.inlngth = (inputSize == MAX_TRANSFER) ? 0 : inputSize;
    control.bits.channel = chan;
    control.bits.tstart = 1;
    __SIRegs[SICOMCSR] = control.value;

    OSRestoreInterrupts(enabled);
    return TRUE;
}

u32 SIGetStatus(s32 chan) {
    BOOL enabled;
    u32 status;
    int shift;

    enabled = OSDisableInterrupts();
    status = __SIRegs[SISR];
    shift = 8 * (3 - chan);
    status >>= shift;
    if (status & SI_ERROR_NO_RESPONSE) {
        if (!(Type[chan] & SI_ERROR_BUSY)) {
            Type[chan] = SI_ERROR_NO_RESPONSE;
        }
    }
    OSRestoreInterrupts(enabled);
    return status;
}

static BOOL SIGetResponseRaw(s32 chan) {
    u32 status;

    status = SIGetStatus(chan);
    if (status & SI_ERROR_RDST) {
        InputBuffer[chan][0] = __SIRegs[CHANNEL_REG(chan, 1)];
        InputBuffer[chan][1] = __SIRegs[CHANNEL_REG(chan, 2)];
        InputBufferValid[chan] = TRUE;
        return TRUE;
    }
    return FALSE;
}

void SISetCommand(s32 chan, u32 command) {
    __SIRegs[CHANNEL_REG(chan, 0)] = command;
}

void SITransferCommands(void) {
    __SIRegs[SISR] = SR_WR;
}

u32 SISetXY(u32 x, u32 y) {
    u32 poll;
    BOOL enabled;

    poll = x << POLL_X_SHIFT;
    poll |= y << POLL_Y_SHIFT;

    enabled = OSDisableInterrupts();
    Si.poll &= ~(POLL_X_MASK | POLL_Y_MASK);
    Si.poll |= poll;
    poll = Si.poll;
    __SIRegs[SIPOLL] = poll;
    OSRestoreInterrupts(enabled);
    return poll;
}

u32 SIEnablePolling(u32 poll) {
    BOOL enabled;
    u32 enable;

    if (poll == 0) {
        return Si.poll;
    }

    enabled = OSDisableInterrupts();
    poll >>= 24;
    enable = poll & 0xF0;
    poll &= (enable >> 4) | 0x03FFFFF0;
    Si.poll &= ~(enable >> 4);
    Si.poll |= poll;
    poll = Si.poll;
    __SIRegs[SISR] = SR_WR;
    __SIRegs[SIPOLL] = poll;
    OSRestoreInterrupts(enabled);
    return poll;
}

u32 SIDisablePolling(u32 poll) {
    BOOL enabled;

    if (poll == 0) {
        return Si.poll;
    }

    enabled = OSDisableInterrupts();
    poll >>= 24;
    poll &= 0xF0;
    poll = Si.poll & ~poll;
    __SIRegs[SIPOLL] = poll;
    Si.poll = poll;
    OSRestoreInterrupts(enabled);
    return poll;
}

BOOL SIGetResponse(s32 chan, void* data) {
    BOOL valid;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    SIGetResponseRaw(chan);
    valid = InputBufferValid[chan];
    InputBufferValid[chan] = FALSE;
    if (valid) {
        ((u32*)data)[0] = InputBuffer[chan][0];
        ((u32*)data)[1] = InputBuffer[chan][1];
    }
    OSRestoreInterrupts(enabled);
    return valid;
}

static void AlarmHandler(OSAlarm* alarm, OSContext* context) {
    s32 chan;
    SIPacket* packet;

    chan = alarm - Alarm;
    packet = &Packet[chan];
    if (packet->chan != -1) {
        if (__SITransfer(packet->chan, packet->output, packet->outputSize, packet->input, packet->inputSize,
                         packet->callback)) {
            packet->chan = -1;
        }
    }
}

BOOL SITransfer(s32 chan, void* output, u32 outputSize, void* input, u32 inputSize, SICallback callback, OSTime delay) {
    BOOL enabled;
    SIPacket* packet = &Packet[chan];
    OSTime now;
    OSTime fire;

    enabled = OSDisableInterrupts();
    if (packet->chan != -1 || Si.chan == chan) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    now = __OSGetSystemTime();
    if (delay == 0) {
        fire = now;
    } else {
        fire = XferTime[chan] + delay;
    }

    if (now < fire) {
        delay = fire - now;
        OSSetAlarm(&Alarm[chan], delay, AlarmHandler);
    } else if (__SITransfer(chan, output, outputSize, input, inputSize, callback)) {
        OSRestoreInterrupts(enabled);
        return TRUE;
    }

    packet->chan = chan;
    packet->output = output;
    packet->outputSize = outputSize;
    packet->input = input;
    packet->inputSize = inputSize;
    packet->callback = callback;
    packet->fire = fire;
    OSRestoreInterrupts(enabled);
    return TRUE;
}

static void CallTypeCallbacks(s32 chan, u32 type) {
    SITypeAndStatusCallback callback;
    int i;

    for (i = 0; i < MAX_HANDLERS; i++) {
        callback = TypeCallback[chan][i];
        if (callback) {
            TypeCallback[chan][i] = NULL;
            callback(chan, type);
        }
    }
}

static void GetTypeCallback(s32 chan, u32 error, OSContext* context) {
    static u32 cmdFixDevice[SI_MAX_CHAN];
    u32 type;
    u32 chanBit;
    BOOL fix;
    u32 id;

    Type[chan] &= ~SI_ERROR_BUSY;
    Type[chan] |= error;
    TypeTime[chan] = __OSGetSystemTime();

    type = Type[chan];
    chanBit = 0x80000000 >> chan;
    fix = __PADFixBits & chanBit;
    __PADFixBits &= ~chanBit;

    if ((error & (SI_ERROR_UNDER_RUN | SI_ERROR_OVER_RUN | SI_ERROR_NO_RESPONSE | SI_ERROR_COLLISION)) ||
        (type & SI_TYPE_MASK) != SI_TYPE_GC || !(type & SI_GC_WIRELESS) || (type & SI_WIRELESS_IR)) {
        OSSetWirelessID(chan, 0);
        CallTypeCallbacks(chan, Type[chan]);
        return;
    }

    // Wireless controller: pair it with the ID kept for this channel
    id = (u32)OSGetWirelessID(chan) << 8;
    if (fix && (id & SI_WIRELESS_FIX_ID)) {
        cmdFixDevice[chan] = CMD_FIX_DEVICE | SI_WIRELESS_FIX_ID | (id & SI_WIRELESS_ID_MASK);
        Type[chan] = SI_ERROR_BUSY;
        SITransfer(chan, &cmdFixDevice[chan], 3, &Type[chan], TYPE_ANSWER_SIZE, GetTypeCallback, 0);
        return;
    }

    if (type & SI_WIRELESS_FIX_ID) {
        if ((id & SI_WIRELESS_ID_MASK) != (type & SI_WIRELESS_ID_MASK)) {
            if (!(id & SI_WIRELESS_FIX_ID)) {
                id = type & SI_WIRELESS_ID_MASK;
                id |= SI_WIRELESS_FIX_ID;
                OSSetWirelessID(chan, (u16)((id >> 8) & 0xFFFF));
            }
            cmdFixDevice[chan] = CMD_FIX_DEVICE | id;
            Type[chan] = SI_ERROR_BUSY;
            SITransfer(chan, &cmdFixDevice[chan], 3, &Type[chan], TYPE_ANSWER_SIZE, GetTypeCallback, 0);
            return;
        }
    } else if (type & SI_WIRELESS_RECEIVED) {
        id = type & SI_WIRELESS_ID_MASK;
        id |= SI_WIRELESS_FIX_ID;
        OSSetWirelessID(chan, (u16)((id >> 8) & 0xFFFF));
        cmdFixDevice[chan] = CMD_FIX_DEVICE | id;
        Type[chan] = SI_ERROR_BUSY;
        SITransfer(chan, &cmdFixDevice[chan], 3, &Type[chan], TYPE_ANSWER_SIZE, GetTypeCallback, 0);
        return;
    } else {
        OSSetWirelessID(chan, 0);
    }
    CallTypeCallbacks(chan, Type[chan]);
}

u32 SIGetType(s32 chan) {
    static u32 cmdTypeAndStatus;
    BOOL enabled;
    u32 type;
    OSTime age;

    enabled = OSDisableInterrupts();
    type = Type[chan];
    age = __OSGetSystemTime() - TypeTime[chan];
    if (Si.poll & (0x80 >> chan)) {
        if (type != SI_ERROR_NO_RESPONSE) {
            TypeTime[chan] = __OSGetSystemTime();
            OSRestoreInterrupts(enabled);
            return type;
        } else {
            type = Type[chan] = SI_ERROR_BUSY;
        }
    } else if (age <= OSMillisecondsToTicks(50) && type != SI_ERROR_NO_RESPONSE) {
        OSRestoreInterrupts(enabled);
        return type;
    } else if (age <= OSMillisecondsToTicks(75)) {
        Type[chan] = SI_ERROR_BUSY;
    } else {
        type = Type[chan] = SI_ERROR_BUSY;
    }
    TypeTime[chan] = __OSGetSystemTime();

    SITransfer(chan, &cmdTypeAndStatus, 1, &Type[chan], TYPE_ANSWER_SIZE, GetTypeCallback, TYPE_DELAY);
    OSRestoreInterrupts(enabled);
    return type;
}

u32 SIGetTypeAsync(s32 chan, SITypeAndStatusCallback callback) {
    BOOL enabled;
    u32 type;

    enabled = OSDisableInterrupts();
    type = SIGetType(chan);
    if (Type[chan] & SI_ERROR_BUSY) {
        int i;

        for (i = 0; i < MAX_HANDLERS; i++) {
            if (TypeCallback[chan][i] == callback) {
                break;
            }
            if (TypeCallback[chan][i] == NULL) {
                TypeCallback[chan][i] = callback;
                break;
            }
        }
    } else {
        callback(chan, type);
    }
    OSRestoreInterrupts(enabled);
    return type;
}
