#include "revolution/os/OSAddress.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSContext.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSReset.h"
#include "revolution/os/OSRtc.h"
#include "revolution/os/OSTime.h"
#include "revolution/pad.h"
#include "revolution/si.h"
#include "revolution/vi.h"
#include "stddef.h"
#include "string.h"

#define CHAN_BIT(chan) (PAD_CHAN0_BIT >> (chan))
#define ALL_CHANNELS (PAD_CHAN0_BIT | PAD_CHAN1_BIT | PAD_CHAN2_BIT | PAD_CHAN3_BIT)

// Value of ResettingChan when no channel is being reset: what __cntlzw answers for an empty mask
#define NO_CHANNEL 32

#define SI_ERROR_ANY (SI_ERROR_UNDER_RUN | SI_ERROR_OVER_RUN | SI_ERROR_COLLISION | SI_ERROR_NO_RESPONSE)
#define DEVICE_ID(type) ((type) & 0xFFFF0000)

// Commands sent to the controllers
#define CMD_READ_ORIGIN 0x41000000
#define CMD_CALIBRATE 0x42000000
#define CMD_PROBE_DEVICE 0x4D000000
#define CMD_POLL 0x00400000

// What the bytes after the main stick carry, by the mode asked in the poll command
#define ANALOG_MODE_MASK 0x700
#define ANALOG_MODE(mode) ((mode) << 8)

// Bits of the first word of a response besides the buttons
#define BUTTON_MASK 0x3FFF
#define BUTTON_USE_ORIGIN 0x0080
#define BUTTON_GET_ORIGIN 0x2000
#define RESPONSE_ERROR 0x80000000

#define ORIGIN_SIZE 10
#define PROBE_SIZE 8
#define WIRELESS_ID_MASK 0x3FFF

// Size of the part of PADStatus that a controller fills
#define INPUT_SIZE offsetof(PADStatus, err)

// Low memory shared with the rest of the system
#define OS_PAD_FLAGS (*(u8*)OSPhysicalToCached(0x30E3))
#define PAD_FLAG_NO_RUMBLE 0x20
#define PAD_FLAG_NO_RECALIBRATION 0x40

#define ABS(x) __abs(x)

// Checks nothing in a release build, but the empty statement is enough to keep a function from being inlined
#define ASSERT(condition) ((void)0)

u16 __OSWirelessPadFixMode : 0x800030E0;

typedef void (*MakeStatusFunction)(s32 chan, PADStatus* status, u32* data);

static void PADTypeAndStatusCallback(s32 chan, u32 type);
static void PADOriginUpdateCallback(s32 chan, u32 error, OSContext* context);
static void SPEC0_MakeStatus(s32 chan, PADStatus* status, u32* data);
static void SPEC1_MakeStatus(s32 chan, PADStatus* status, u32* data);
static void SPEC2_MakeStatus(s32 chan, PADStatus* status, u32* data);
static BOOL OnShutdown(BOOL final, u32 event);

const char* __PADVersion = "<< RVL_SDK - PAD \trelease build: Feb 27 2009 10:04:43 (0x4302_145) >>";

static s32 ResettingChan = NO_CHANNEL;
static u32 XPatchBits = ALL_CHANNELS;
static u32 AnalogMode = ANALOG_MODE(3);
static u32 Spec = PAD_SPEC_5;
static MakeStatusFunction MakeStatus = SPEC2_MakeStatus;
static u32 CmdReadOrigin = CMD_READ_ORIGIN;
static u32 CmdCalibrate = CMD_CALIBRATE;

// One bit per channel in each mask
static BOOL Initialized;
static u32 EnabledBits;
static u32 ResettingBits;
static u32 RecalibrateBits;
static u32 WaitingBits;
static u32 CheckingBits;
static u32 PendingBits;
static u32 BarrelBits;
u32 __PADSpec;
static PADSamplingCallback SamplingCallback;

static PADStatus Origin[PAD_MAX_CONTROLLERS];
static u32 Type[PAD_MAX_CONTROLLERS];
static u32 CmdProbeDevice[PAD_MAX_CONTROLLERS];

static OSShutdownFunctionInfo ShutdownFunctionInfo = {OnShutdown, 127, NULL, NULL};

static void PADEnable(s32 chan) {
    u32 command;
    u32 data[2];

    EnabledBits |= CHAN_BIT(chan);

    // Throws away whatever was waiting from before
    SIGetResponse(chan, data);
    command = CMD_POLL | AnalogMode;
    SISetCommand(chan, command);
    SIEnablePolling(EnabledBits);
}

static void PADDisable(s32 chan) {
    BOOL enabled;
    u32 chanBit;

    enabled = OSDisableInterrupts();
    chanBit = CHAN_BIT(chan);
    SIDisablePolling(chanBit);
    EnabledBits &= ~chanBit;
    WaitingBits &= ~chanBit;
    CheckingBits &= ~chanBit;
    PendingBits &= ~chanBit;
    BarrelBits &= ~chanBit;
    OSSetWirelessID(chan, 0);
    OSRestoreInterrupts(enabled);
}

// Starts resetting the next channel of the queue. Only one channel is reset at a time.
static void DoReset(void) {
    u32 chanBit;

    ResettingChan = __cntlzw(ResettingBits);
    if (ResettingChan == NO_CHANNEL) {
        return;
    }

    chanBit = CHAN_BIT(ResettingChan);
    ResettingBits &= ~chanBit;
    memset(&Origin[ResettingChan], 0, sizeof(PADStatus));
    SIGetTypeAsync(ResettingChan, PADTypeAndStatusCallback);
}

// Converts the position of the controls at rest, just received, to the same form as PADRead uses
static void UpdateOrigin(s32 chan) {
    PADStatus* origin;
    u32 chanBit = CHAN_BIT(chan);

    // The controls that come with only 4 bits in the current mode lose the lower ones here too
    origin = &Origin[chan];
    switch (AnalogMode & ANALOG_MODE_MASK) {
        case ANALOG_MODE(0u):
        case ANALOG_MODE(5u):
        case ANALOG_MODE(6u):
        case ANALOG_MODE(7u):
            origin->triggerLeft &= ~15;
            origin->triggerRight &= ~15;
            origin->analogA &= ~15;
            origin->analogB &= ~15;
            break;
        case ANALOG_MODE(1u):
            origin->substickX &= ~15;
            origin->substickY &= ~15;
            origin->analogA &= ~15;
            origin->analogB &= ~15;
            break;
        case ANALOG_MODE(2u):
            origin->substickX &= ~15;
            origin->substickY &= ~15;
            origin->triggerLeft &= ~15;
            origin->triggerRight &= ~15;
            break;
        case ANALOG_MODE(3u):
        case ANALOG_MODE(4u):
            break;
    }

    origin->stickX -= 128;
    origin->stickY -= 128;
    origin->substickX -= 128;
    origin->substickY -= 128;

    // A center so far to the right is taken as a wrong answer
    if (XPatchBits & chanBit) {
        if (origin->stickX > 64 && DEVICE_ID(SIGetType(chan)) == SI_GC_CONTROLLER) {
            origin->stickX = 0;
        }
    }
}

static void PADOriginCallback(s32 chan, u32 error, OSContext* context) {
    if (!(error & SI_ERROR_ANY)) {
        UpdateOrigin(ResettingChan);
        PADEnable(ResettingChan);
    }
    DoReset();
}

static void PADOriginUpdateCallback(s32 chan, u32 error, OSContext* context) {
    if (!(EnabledBits & CHAN_BIT(chan))) {
        return;
    }
    if (!(error & SI_ERROR_ANY)) {
        UpdateOrigin(chan);
    }
    if (error & SI_ERROR_NO_RESPONSE) {
        PADDisable(chan);
    }
}

static void PADProbeCallback(s32 chan, u32 error, OSContext* context) {
    if (!(error & SI_ERROR_ANY)) {
        PADEnable(ResettingChan);
        WaitingBits |= CHAN_BIT(ResettingChan);
    }
    DoReset();
}

// Second step of the reset: now that the device is known, asks for its origin
static void PADTypeAndStatusCallback(s32 chan, u32 type) {
    u32 chanBit;
    u32 recalibrate;
    BOOL sent = TRUE;
    u32 error;

    chanBit = CHAN_BIT(ResettingChan);
    error = type & 0xFF;
    recalibrate = RecalibrateBits & chanBit;
    RecalibrateBits &= ~chanBit;

    if (error & SI_ERROR_ANY) {
        DoReset();
        return;
    }

    type &= ~0xFF;
    Type[ResettingChan] = type;

    if ((type & SI_TYPE_MASK) != SI_TYPE_GC || !(type & SI_GC_STANDARD)) {
        DoReset();
        return;
    }

    // The first two versions have no origin to read
    if (Spec < PAD_SPEC_2) {
        PADEnable(ResettingChan);
        DoReset();
        return;
    }

    if (!(type & SI_GC_WIRELESS) || (type & SI_WIRELESS_IR)) {
        if (recalibrate) {
            sent = SITransfer(ResettingChan, &CmdCalibrate, 3, &Origin[ResettingChan], ORIGIN_SIZE, PADOriginCallback,
                              0);
        } else {
            sent = SITransfer(ResettingChan, &CmdReadOrigin, 1, &Origin[ResettingChan], ORIGIN_SIZE,
                              PADOriginCallback, 0);
        }
    } else if ((type & SI_WIRELESS_FIX_ID) && !(type & SI_WIRELESS_CONT_MASK) && !(type & SI_WIRELESS_LITE)) {
        if (type & SI_WIRELESS_RECEIVED) {
            sent = SITransfer(ResettingChan, &CmdReadOrigin, 1, &Origin[ResettingChan], ORIGIN_SIZE,
                              PADOriginCallback, 0);
        } else {
            sent = SITransfer(ResettingChan, &CmdProbeDevice[ResettingChan], 3, &Origin[ResettingChan], PROBE_SIZE,
                              PADProbeCallback, 0);
        }
    }

    if (!sent) {
        PendingBits |= chanBit;
        DoReset();
        return;
    }
}

// Answer about a wireless receiver that was still waiting for its controller
static void PADReceiveCheckCallback(s32 chan, u32 type) {
    u32 error;
    u32 chanBit;

    chanBit = CHAN_BIT(chan);
    if (EnabledBits & chanBit) {
        error = type & 0xFF;
        type &= ~0xFF;

        WaitingBits &= ~chanBit;
        CheckingBits &= ~chanBit;

        if (!(error & SI_ERROR_ANY) && (type & SI_GC_WIRELESS) && (type & SI_WIRELESS_FIX_ID) &&
            (type & SI_WIRELESS_RECEIVED) && !(type & SI_WIRELESS_IR) && !(type & SI_WIRELESS_CONT_MASK) &&
            !(type & SI_WIRELESS_LITE)) {
            SITransfer(chan, &CmdReadOrigin, 1, &Origin[chan], ORIGIN_SIZE, PADOriginUpdateCallback, 0);
        } else {
            PADDisable(chan);
        }
    }
}

BOOL PADReset(u32 mask) {
    BOOL enabled;
    u32 disableBits;

    ASSERT(!(mask & ~ALL_CHANNELS));
    enabled = OSDisableInterrupts();
    mask |= PendingBits;
    PendingBits = 0;
    mask &= ~(WaitingBits | CheckingBits);
    ResettingBits |= mask;
    disableBits = ResettingBits & EnabledBits;
    EnabledBits &= ~mask;
    BarrelBits &= ~mask;
    if (Spec == PAD_SPEC_4) {
        RecalibrateBits |= mask;
    }

    SIDisablePolling(disableBits);
    if (ResettingChan == NO_CHANNEL) {
        DoReset();
    }
    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL PADRecalibrate(u32 mask) {
    BOOL enabled;
    u32 disableBits;

    ASSERT(!(mask & ~ALL_CHANNELS));
    enabled = OSDisableInterrupts();
    mask |= PendingBits;
    PendingBits = 0;
    mask &= ~(WaitingBits | CheckingBits);
    ResettingBits |= mask;
    disableBits = ResettingBits & EnabledBits;
    EnabledBits &= ~mask;
    BarrelBits &= ~mask;
    if (!(OS_PAD_FLAGS & PAD_FLAG_NO_RECALIBRATION)) {
        RecalibrateBits |= mask;
    }

    SIDisablePolling(disableBits);
    if (ResettingChan == NO_CHANNEL) {
        DoReset();
    }
    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL PADInit(void) {
    s32 chan;

    if (Initialized) {
        return TRUE;
    }

    OSRegisterVersion(__PADVersion);
    if (__PADSpec) {
        PADSetSpec(__PADSpec);
    }
    Initialized = TRUE;

    // Makes up a new number for the wireless controllers to recognize this console, from the clock
    if (__PADFixBits != 0) {
        OSTime time = OSGetTime();

        __OSWirelessPadFixMode =
            (u16)(((time & 0xFFFF) + ((time >> 16) & 0xFFFF) + ((time >> 32) & 0xFFFF) + ((time >> 48) & 0xFFFF)) &
                  WIRELESS_ID_MASK);
        RecalibrateBits = ALL_CHANNELS;
    }

    for (chan = 0; chan < SI_MAX_CHAN; ++chan) {
        CmdProbeDevice[chan] = CMD_PROBE_DEVICE | (chan << 22) | ((__OSWirelessPadFixMode & WIRELESS_ID_MASK) << 8);
    }

    SIRefreshSamplingRate();
    OSRegisterShutdownFunction(&ShutdownFunctionInfo);
    return PADReset(ALL_CHANNELS);
}

#define MOVED(field, threshold) (ABS(ABS(status->field) - ABS(previous[chan].field)) >= (threshold))

// Reads the four controllers and returns the mask of those that have a motor
u32 PADRead(PADStatus* status) {
    static PADStatus previous[PAD_MAX_CONTROLLERS];
    BOOL enabled;
    s32 chan;
    u32 data[2];
    u32 chanBit;
    u32 siStatus;
    u32 motor;
    int threshold;

    enabled = OSDisableInterrupts();
    motor = 0;

    for (chan = 0; chan < PAD_MAX_CONTROLLERS; chan++, status++) {
        chanBit = CHAN_BIT(chan);

        if (PendingBits & chanBit) {
            PADReset(0);
            status->err = PAD_ERR_NOT_READY;
            memset(status, 0, INPUT_SIZE);
            continue;
        }

        if ((ResettingBits & chanBit) || ResettingChan == chan) {
            status->err = PAD_ERR_NOT_READY;
            memset(status, 0, INPUT_SIZE);
            continue;
        }

        if (!(EnabledBits & chanBit)) {
            status->err = PAD_ERR_NO_CONTROLLER;
            memset(status, 0, INPUT_SIZE);
            continue;
        }

        if (SIIsChanBusy(chan)) {
            status->err = PAD_ERR_TRANSFER;
            memset(status, 0, INPUT_SIZE);
            continue;
        }

        siStatus = SIGetStatus(chan);
        if (siStatus & SI_ERROR_NO_RESPONSE) {
            SIGetResponse(chan, data);

            // A wireless receiver whose controller has not shown up yet does not count as unplugged
            if (WaitingBits & chanBit) {
                status->err = PAD_ERR_NONE;
                memset(status, 0, INPUT_SIZE);
                if (!(CheckingBits & chanBit)) {
                    CheckingBits |= chanBit;
                    SIGetTypeAsync(chan, PADReceiveCheckCallback);
                }
                continue;
            }

            PADDisable(chan);
            status->err = PAD_ERR_NO_CONTROLLER;
            memset(status, 0, INPUT_SIZE);
            continue;
        }

        if (!(SIGetType(chan) & SI_GC_NOMOTOR)) {
            motor |= chanBit;
        }

        if (!SIGetResponse(chan, data)) {
            status->err = PAD_ERR_TRANSFER;
            memset(status, 0, INPUT_SIZE);
            continue;
        }

        if (data[0] & RESPONSE_ERROR) {
            status->err = PAD_ERR_TRANSFER;
            memset(status, 0, INPUT_SIZE);
            continue;
        }

        MakeStatus(chan, status, data);

        // Any real movement keeps the screen from dimming
        if (DEVICE_ID(Type[chan]) == SI_GC_CONTROLLER && ((status->button & BUTTON_USE_ORIGIN) ^ BUTTON_USE_ORIGIN)) {
            threshold = 10;
        } else {
            threshold = 3;
        }
        if (MOVED(stickX, threshold) || MOVED(stickY, threshold) || MOVED(substickX, threshold) ||
            MOVED(substickY, threshold) || MOVED(triggerLeft, threshold) || MOVED(triggerRight, threshold) ||
            previous[chan].button != status->button) {
            __VIResetSIIdle();
        }
        memcpy(&previous[chan], status, sizeof(PADStatus));

        // The controller asks to have its origin read again
        if (status->button & BUTTON_GET_ORIGIN) {
            status->err = PAD_ERR_TRANSFER;
            memset(status, 0, INPUT_SIZE);
            SITransfer(chan, &CmdReadOrigin, 1, &Origin[chan], ORIGIN_SIZE, PADOriginUpdateCallback, 0);
            continue;
        }

        status->err = PAD_ERR_NONE;
        status->button &= ~BUTTON_USE_ORIGIN;
    }

    OSRestoreInterrupts(enabled);
    return motor;
}

void PADControlMotor(s32 chan, u32 command) {
    BOOL enabled;
    u32 chanBit;

    enabled = OSDisableInterrupts();
    chanBit = CHAN_BIT(chan);
    if ((EnabledBits & chanBit) && !(SIGetType(chan) & SI_GC_NOMOTOR)) {
        if (Spec < PAD_SPEC_2 && command == PAD_MOTOR_STOP_HARD) {
            command = PAD_MOTOR_STOP;
        }
        if (OS_PAD_FLAGS & PAD_FLAG_NO_RUMBLE) {
            command = PAD_MOTOR_STOP;
        }
        SISetCommand(chan, CMD_POLL | AnalogMode | (command & (PAD_MOTOR_RUMBLE | PAD_MOTOR_STOP_HARD)));
        SITransferCommands();
    }
    OSRestoreInterrupts(enabled);
}

void PADSetSpec(u32 spec) {
    __PADSpec = 0;
    switch (spec) {
        case PAD_SPEC_0:
            MakeStatus = SPEC0_MakeStatus;
            break;
        case PAD_SPEC_1:
            MakeStatus = SPEC1_MakeStatus;
            break;
        case PAD_SPEC_2:
        case PAD_SPEC_3:
        case PAD_SPEC_4:
        case PAD_SPEC_5:
            MakeStatus = SPEC2_MakeStatus;
            break;
    }
    Spec = spec;
}

static void SPEC0_MakeStatus(s32 chan, PADStatus* status, u32* data) {
    status->button = 0;
    status->button |= ((data[0] >> 16) & 0x0008) ? PAD_BUTTON_A : 0;
    status->button |= ((data[0] >> 16) & 0x0020) ? PAD_BUTTON_B : 0;
    status->button |= ((data[0] >> 16) & 0x0100) ? PAD_BUTTON_X : 0;
    status->button |= ((data[0] >> 16) & 0x0001) ? PAD_BUTTON_Y : 0;
    status->button |= ((data[0] >> 16) & 0x0010) ? PAD_BUTTON_START : 0;

    status->stickX = (s8)(data[1] >> 16);
    status->stickY = (s8)(data[1] >> 24);
    status->substickX = (s8)data[1];
    status->substickY = (s8)(data[1] >> 8);
    status->triggerLeft = (u8)(data[0] >> 8);
    status->triggerRight = (u8)data[0];
    status->analogA = 0;
    status->analogB = 0;

    // The triggers have no switch at the end: counts as pressed from here on
    if (170 <= status->triggerLeft) {
        status->button |= PAD_TRIGGER_L;
    }
    if (170 <= status->triggerRight) {
        status->button |= PAD_TRIGGER_R;
    }

    status->stickX -= 128;
    status->stickY -= 128;
    status->substickX -= 128;
    status->substickY -= 128;
}

static void SPEC1_MakeStatus(s32 chan, PADStatus* status, u32* data) {
    status->button = 0;
    status->button |= ((data[0] >> 16) & 0x0080) ? PAD_BUTTON_A : 0;
    status->button |= ((data[0] >> 16) & 0x0100) ? PAD_BUTTON_B : 0;
    status->button |= ((data[0] >> 16) & 0x0020) ? PAD_BUTTON_X : 0;
    status->button |= ((data[0] >> 16) & 0x0010) ? PAD_BUTTON_Y : 0;
    status->button |= ((data[0] >> 16) & 0x0200) ? PAD_BUTTON_START : 0;

    status->stickX = (s8)(data[1] >> 16);
    status->stickY = (s8)(data[1] >> 24);
    status->substickX = (s8)data[1];
    status->substickY = (s8)(data[1] >> 8);
    status->triggerLeft = (u8)(data[0] >> 8);
    status->triggerRight = (u8)data[0];
    status->analogA = 0;
    status->analogB = 0;

    if (170 <= status->triggerLeft) {
        status->button |= PAD_TRIGGER_L;
    }
    if (170 <= status->triggerRight) {
        status->button |= PAD_TRIGGER_R;
    }

    status->stickX -= 128;
    status->stickY -= 128;
    status->substickX -= 128;
    status->substickY -= 128;
}

// Makes a stick position relative to its origin, without going over the limits of the type
static s8 ClampS8(s8 value, s8 origin) {
    if (0 < origin) {
        s8 min = (s8)(-128 + origin);

        if (value < min) {
            value = min;
        }
    } else if (origin < 0) {
        s8 max = (s8)(127 + origin);

        if (max < value) {
            value = max;
        }
    }
    return value -= origin;
}

static u8 ClampU8(u8 value, u8 origin) {
    if (value < origin) {
        value = origin;
    }
    return value -= origin;
}

static void SPEC2_MakeStatus(s32 chan, PADStatus* status, u32* data) {
    // Not used, but takes up memory in the original too
    static PADStatus previous[PAD_MAX_CONTROLLERS];
    PADStatus* origin;

    status->button = (u16)((data[0] >> 16) & BUTTON_MASK);
    status->stickX = (s8)(data[0] >> 8);
    status->stickY = (s8)data[0];

    // The second word holds four of the six other controls in full, or some of them with only 4 bits
    switch (AnalogMode & ANALOG_MODE_MASK) {
        case ANALOG_MODE(0):
        case ANALOG_MODE(5):
        case ANALOG_MODE(6):
        case ANALOG_MODE(7):
            status->substickX = (s8)(data[1] >> 24);
            status->substickY = (s8)(data[1] >> 16);
            status->triggerLeft = (u8)(((data[1] >> 12) & 15) << 4);
            status->triggerRight = (u8)(((data[1] >> 8) & 15) << 4);
            status->analogA = (u8)(((data[1] >> 4) & 15) << 4);
            status->analogB = (u8)((data[1] & 15) << 4);
            break;
        case ANALOG_MODE(1):
            status->substickX = (s8)(((data[1] >> 28) & 15) << 4);
            status->substickY = (s8)(((data[1] >> 24) & 15) << 4);
            status->triggerLeft = (u8)(data[1] >> 16);
            status->triggerRight = (u8)(data[1] >> 8);
            status->analogA = (u8)(((data[1] >> 4) & 15) << 4);
            status->analogB = (u8)((data[1] & 15) << 4);
            break;
        case ANALOG_MODE(2):
            status->substickX = (s8)(((data[1] >> 28) & 15) << 4);
            status->substickY = (s8)(((data[1] >> 24) & 15) << 4);
            status->triggerLeft = (u8)(((data[1] >> 20) & 15) << 4);
            status->triggerRight = (u8)(((data[1] >> 16) & 15) << 4);
            status->analogA = (u8)(data[1] >> 8);
            status->analogB = (u8)data[1];
            break;
        case ANALOG_MODE(3):
            status->substickX = (s8)(data[1] >> 24);
            status->substickY = (s8)(data[1] >> 16);
            status->triggerLeft = (u8)(data[1] >> 8);
            status->triggerRight = (u8)data[1];
            status->analogA = 0;
            status->analogB = 0;
            break;
        case ANALOG_MODE(4):
            status->substickX = (s8)(data[1] >> 24);
            status->substickY = (s8)(data[1] >> 16);
            status->triggerLeft = 0;
            status->triggerRight = 0;
            status->analogA = (u8)(data[1] >> 8);
            status->analogB = (u8)data[1];
            break;
    }

    status->stickX -= 128;
    status->stickY -= 128;
    status->substickX -= 128;
    status->substickY -= 128;

    // A standard controller that does not use an origin is taken as a drum set ("barrel"), which has no sticks
    if (DEVICE_ID(Type[chan]) == SI_GC_CONTROLLER && ((status->button & BUTTON_USE_ORIGIN) ^ BUTTON_USE_ORIGIN)) {
        BarrelBits |= CHAN_BIT(chan);
        status->stickX = 0;
        status->stickY = 0;
        status->substickX = 0;
        status->substickY = 0;
        return;
    }
    BarrelBits &= ~CHAN_BIT(chan);

    origin = &Origin[chan];
    status->stickX = ClampS8(status->stickX, origin->stickX);
    status->stickY = ClampS8(status->stickY, origin->stickY);
    status->substickX = ClampS8(status->substickX, origin->substickX);
    status->substickY = ClampS8(status->substickY, origin->substickY);
    status->triggerLeft = ClampU8(status->triggerLeft, origin->triggerLeft);
    status->triggerRight = ClampU8(status->triggerRight, origin->triggerRight);
}

BOOL PADSync(void) {
    return ResettingBits == 0 && ResettingChan == NO_CHANNEL && !SIBusy();
}

// The game never calls this one, so the linker leaves it out
void PADSetAnalogMode(u32 mode) {
    BOOL enabled;
    u32 mask;

    enabled = OSDisableInterrupts();
    AnalogMode = ANALOG_MODE(mode);
    mask = EnabledBits;
    EnabledBits &= ~mask;
    WaitingBits &= ~mask;
    CheckingBits &= ~mask;
    SIDisablePolling(mask);
    OSRestoreInterrupts(enabled);
}

static BOOL OnShutdown(BOOL final, u32 event) {
    static BOOL recalibrated = FALSE;
    BOOL ready;

    if (SamplingCallback) {
        PADSetSamplingCallback(NULL);
    }

    // Leaves the controllers calibrated for the next program, and waits until that is done
    if (!final) {
        ready = PADSync();
        if (!recalibrated && ready) {
            recalibrated = PADRecalibrate(ALL_CHANNELS);
            return FALSE;
        }
        return ready;
    }

    recalibrated = FALSE;
    return TRUE;
}

// Left out by the linker too
void __PADDisableXPatch(void) {
    XPatchBits = 0;
}

static void SamplingHandler(__OSInterrupt interrupt, OSContext* context) {
    OSContext callbackContext;

    if (SamplingCallback) {
        OSClearContext(&callbackContext);
        OSSetCurrentContext(&callbackContext);
        SamplingCallback();
        OSClearContext(&callbackContext);
        OSSetCurrentContext(context);
    }
}

PADSamplingCallback PADSetSamplingCallback(PADSamplingCallback callback) {
    PADSamplingCallback previous;

    previous = SamplingCallback;
    SamplingCallback = callback;
    if (callback) {
        SIRegisterPollingHandler(SamplingHandler);
    } else {
        SIUnregisterPollingHandler(SamplingHandler);
    }
    return previous;
}

BOOL __PADDisableRecalibration(BOOL disable) {
    BOOL enabled;
    BOOL previous;

    enabled = OSDisableInterrupts();
    previous = (OS_PAD_FLAGS & PAD_FLAG_NO_RECALIBRATION) ? TRUE : FALSE;
    OS_PAD_FLAGS &= ~PAD_FLAG_NO_RECALIBRATION;
    if (disable) {
        OS_PAD_FLAGS |= PAD_FLAG_NO_RECALIBRATION;
    }
    OSRestoreInterrupts(enabled);
    return previous;
}
