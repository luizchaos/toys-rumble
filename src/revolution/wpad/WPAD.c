#include "revolution/bte.h"
#include "revolution/os.h"
#include "revolution/os/OSAddress.h"
#include "revolution/os/OSAlarm.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSContext.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSReset.h"
#include "revolution/os/OSThread.h"
#include "revolution/os/OSTime.h"
#include "revolution/sc.h"
#include "revolution/vi.h"
#include "revolution/wpad/WPADInternal.h"
#include "revolution/wud.h"
#include "string.h"

#define SENSOR_BAR_REG (*(volatile u32*)0xCD0000C0)
#define SENSOR_BAR_POWER 0x100

// The console keeps the wireless LAN channel in low memory
#define WIFI_CHANNEL_ADDR 0x31A2

// The manage handler runs once per millisecond. Its other jobs only run every so many calls
#define RADIO_PERIOD 10
#define STATUS_PERIOD 5
#define WIFI_PERIOD 60000
#define RETRY_PERIOD 5
#define RECONNECT_WAIT 50

#define MIN_DPD_SENSITIVITY 1
#define MAX_DPD_SENSITIVITY 5
#define MAX_SPEAKER_VOLUME 127

// The status of a remote is written to the settings after this many minutes without input
#define DEFAULT_SLEEP_MINUTES 5

#define FILTER_ACC 0
#define FILTER_DPD 1
#define FILTER_EXTENSION 2

#define OUTPUT_RUMBLE 0x01
#define OUTPUT_ACK 0x02
#define OUTPUT_ENABLE 0x04

// Input reports of the remote
#define INPUT_BUTTONS 0x30
#define INPUT_BUTTONS_ACC 0x31
#define INPUT_BUTTONS_EXT8 0x32
#define INPUT_BUTTONS_ACC_DPD 0x33
#define INPUT_BUTTONS_EXT19 0x34
#define INPUT_BUTTONS_ACC_EXT16 0x35
#define INPUT_BUTTONS_ACC_DPD_EXT6 0x37
#define INPUT_EXT21 0x3D
#define INPUT_INTERLEAVED 0x3E

#define CALIBRATION_SIZE 42
#define CALIBRATION_SIZE_OLD 20

// Registers of the speaker
#define SPEAKER_CONFIG 0x04A20001
#define SPEAKER_PLAY 0x04A20008
#define SPEAKER_POWER 0x04A20009

// Registers of the infrared camera
#define DPD_SENSITIVITY1 0x04B00000
#define DPD_SENSITIVITY2 0x04B0001A
#define DPD_CONTROL 0x04B00030
#define DPD_MODE 0x04B00033

#define BOARD_POWER_OFFSET 0xF1

#define WRITE_LENGTH_MASK 0x1F
#define LONG_REPORT_LENGTH 21

#define RECALIBRATION_BUTTONS (WPAD_BUTTON_PLUS | WPAD_BUTTON_B | WPAD_BUTTON_A | WPAD_BUTTON_MINUS)
#define RECALIBRATION_CL_BUTTONS (WPAD_CL_BUTTON_A | WPAD_CL_BUTTON_B | WPAD_CL_BUTTON_PLUS | WPAD_CL_BUTTON_MINUS)
#define RECALIBRATION_COUNT 600

#define HORIZONTAL (WPAD_BUTTON_LEFT | WPAD_BUTTON_RIGHT)
#define VERTICAL (WPAD_BUTTON_UP | WPAD_BUTTON_DOWN)
#define CL_HORIZONTAL (WPAD_CL_BUTTON_LEFT | WPAD_CL_BUTTON_RIGHT)
#define CL_VERTICAL (WPAD_CL_BUTTON_UP | WPAD_CL_BUTTON_DOWN)

#define INVALID_HANDLE -1

const char* __WPADVersion = "<< RVL_SDK - WPAD \trelease build: Jun 22 2009 18:33:21 (0x4302_145) >>";

static OSAlarm sManageAlarm;
WPADControlBlock* _wpdcb[WPAD_MAX_CONTROLLERS];
static u8 sManageStack[0x1000] __attribute__((aligned(32)));
static s8 sHandleChannels[WUD_MAX_DEVICES];
static WPADControlBlock sControlBlocks[WPAD_MAX_CONTROLLERS];

// Negative until a reconnection is requested. Then, whether to keep the devices paired with 1 and 2
static s32 sReconnectMode = -1;
static u16 sChangeLimits[WPAD_FILTERS] = {6, 4, 6};
static u16 sSteadyLimits[WPAD_FILTERS] = {30, 30, 30};

static u8 sGameType;
static const char* sGameCode;
static u8 sSleepMinutes;
static u8 sDpdSensitivity;
static u8 sSensorBarPosition;
static BOOL sMotorEnabled;
static u8 sSpeakerVolume;
static u8 sReadSettings;
static u8 sShutdown;
static s8 sWifiChannel;
static u8 sChannelUsed[WPAD_MAX_CONTROLLERS];
static s8 sSyncResults[WPAD_MAX_CONTROLLERS];
static BOOL sInitialized;
static BOOL sUsedByKPAD;
__declspec(weak) BOOL _enabledDRM;
__declspec(weak) BOOL _enabledGTR;
__declspec(weak) BOOL _enabledTRN;
__declspec(weak) BOOL _enabledVSM;
__declspec(weak) void (*_wpadDRMInit)(void);
__declspec(weak) void (*_wpadGTRInit)(void);
__declspec(weak) void (*_wpadTRNInit)(void);
__declspec(weak) void (*_wpadVSMInit)(void);
static s32 sReconnectWait;
static BOOL sStarted;
static u8 sRumbleCounters[WPAD_MAX_CONTROLLERS];
static u8 sExtensionCounters[WPAD_MAX_CONTROLLERS];
static u16 sWifiCounter;
static u8 sStatusCounter;
static u16 sRadioCounter;
static u8 sShutdownRegistered;

static s32 GetConnectionStatus(s32 chan);
static void Disconnect(s32 chan, BOOL ledsOff);
static s8 GetQueueLength(WPADCommandQueue* queue);
static BOOL PeekCommand(WPADCommandQueue* queue, WPADCommand* command);
static BOOL PopCommand(WPADCommandQueue* queue);
static BOOL PushCommand(WPADCommandQueue* queue, WPADCommand command);
static BOOL SetSensorBarPower(BOOL enable);
static void ResetScreenSaver(BOOL active);
static u8 ReadDpdSensitivity(void);
static u8 ReadSensorBarPosition(void);
static u32 ReadMotorMode(void);
static u8 ClampSpeakerVolume(u8 volume);
static u8 ReadSpeakerVolume(void);
static u16 GetQueuedSize(s32 chan);
static u16 GetNotAckedSize(s32 chan);

static void* NoAlloc(u32 size) {
    return NULL;
}

static u8 NoFree(void* block) {
    return 0;
}

BOOL WPADIsEnabledVSM(void) {
    return _enabledVSM;
}

BOOL WPADIsEnabledTRN(void) {
    return _enabledTRN;
}

BOOL WPADIsEnabledGTR(void) {
    return _enabledGTR;
}

BOOL WPADIsEnabledDRM(void) {
    return _enabledDRM;
}

// The balance board library replaces the functions below

__declspec(weak) s32 WBCSetupCalibration(void) {
    return 0;
}

__declspec(weak) s32 WBCGetCalibrationStatus(void) {
    return 0;
}

__declspec(weak) s32 WBCGetBatteryLevel(u8 battery) {
    return 0;
}

__declspec(weak) s32 WBCRead(WPADBLStatus* status, f64* weights, s32 count) {
    DEBUGPrint("WBCReadDummy\n");
    return WPAD_ERR_NO_CONTROLLER;
}

__declspec(weak) s32 WBCSetZEROPoint(f64* zeros, s32 count) {
    DEBUGPrint("WBCSetZEROPointDummy\n");
    return WPAD_ERR_NO_CONTROLLER;
}

__declspec(weak) s32 WBCGetTGCWeight(f64 weight, f64* result, WPADBLStatus* status) {
    DEBUGPrint("WBCGetTGCWeightDummy\n");
    return WPAD_ERR_NO_CONTROLLER;
}

static void Shutdown(BOOL saveSimpleDevices) {
    OSCancelAlarm(&sManageAlarm);
    WUDSetHidRecvCallback(NULL);
    WUDShutdown(saveSimpleDevices);
}

static void StartShutdown(void) {
    BOOL enabled = OSDisableInterrupts();
    s32 chan;

    if (sShutdown) {
        OSRestoreInterrupts(enabled);
        return;
    }

    sShutdown = TRUE;
    WUDSetVisibility(FALSE, FALSE);

    for (chan = 0; chan < WPAD_MAX_CONTROLLERS; chan++) {
        WUDSetDeviceHistory(chan, NULL);
    }

    Shutdown(FALSE);
    OSRestoreInterrupts(enabled);
}

// Shuts down with a delay, so that the remotes connect again to the next title
static void StartReconnect(BOOL saveSimpleDevices) {
    BOOL enabled = OSDisableInterrupts();

    if (!sStarted) {
        OSRestoreInterrupts(enabled);
        return;
    }

    if (sShutdown) {
        OSRestoreInterrupts(enabled);
        return;
    }

    sShutdown = TRUE;
    sReconnectMode = saveSimpleDevices ? TRUE : FALSE;
    DEBUGPrint("Wait for %d ms until start reconnect!\n", sReconnectWait);
    OSRestoreInterrupts(enabled);
}

static BOOL OnShutdown(BOOL final, u32 event) {
    BOOL disconnect;
    s32 status = WPADGetStatus();

    if (final != FALSE || status == WPAD_STATE_DISABLED) {
        return TRUE;
    }

    if (status == WPAD_STATE_DISABLING || status == WPAD_STATE_ENABLING || status == WPAD_STATE_ENABLED) {
        return FALSE;
    }

    if (WUDIsBusy()) {
        WPADCancelSyncDevice();
        return FALSE;
    }

    switch (event) {
        case OS_SHUTDOWN_EVENT_FATAL:
            WPADRegisterAllocator(NoAlloc, NoFree);
            // fallthrough
        case OS_SHUTDOWN_EVENT_SHUTDOWN:
        case OS_SHUTDOWN_EVENT_UNKNOWN3:
            disconnect = TRUE;
            break;
        case OS_SHUTDOWN_EVENT_RESTART:
        case OS_SHUTDOWN_EVENT_LAUNCH_APP:
        case OS_SHUTDOWN_EVENT_MENU_LAUNCH:
            disconnect = FALSE;
            break;
        case OS_SHUTDOWN_EVENT_RETURN_TO_MENU:
            disconnect = __OSIsReturnToIdle ? TRUE : FALSE;
            break;
    }

    if (disconnect) {
        StartShutdown();
    } else {
        StartReconnect(TRUE);
    }

    return FALSE;
}

static void SyncCallback(s32 chan, s32 result) {
    sSyncResults[chan] = result;
    OSWakeupThread(&_wpdcb[chan]->threadQueue);
}

static s32 WaitForResult(s32 chan) {
    OSSleepThread(&_wpdcb[chan]->threadQueue);
    return sSyncResults[chan];
}

static OSShutdownFunctionInfo sShutdownInfo = {OnShutdown, 127, NULL, NULL};

static void SendReport(s32 chan, WPADCommand command) {
    BOOL enabled;
    BOOL rumble;
    s8 handle;
    WPADControlBlock* wpd;
    u8 report;
    BT_HDR* buffer;
    u8* bytes;
    s32 status;
    u8* data;
    u16 length;

    wpd = _wpdcb[chan];
    report = command.report;
    data = command.data;
    length = command.length;

    enabled = OSDisableInterrupts();

    status = wpd->status;
    handle = wpd->handle;
    if (handle < 0) {
        OSRestoreInterrupts(enabled);
        return;
    }

    wpd->status = WPAD_ERR_BUSY;
    rumble = wpd->motor & sMotorEnabled;

    if (report == REPORT_RUMBLE) {
        wpd->status = status;
    } else if (report == REPORT_SPEAKER_DATA) {
        wpd->status = status;
        wpd->streamFrames--;
    } else {
        switch (report) {
            case REPORT_WRITE:
                break;
            case REPORT_READ:
                wpd->readError = 0;
                wpd->readAddress = command.readAddress;
                wpd->readLength = command.readLength;
                wpd->readBuffer = command.readBuffer;
                break;
            case REPORT_GET_STATUS:
                wpd->status = status;
                wpd->infoDest = command.info;
                wpd->waitingStatus = TRUE;
                break;
            default:
                data[0] |= OUTPUT_ACK;
                break;
        }

        wpd->resultCallback = command.callback;
        wpd->lastReport = report;
        wpd->commandTime = __OSGetSystemTime() + OSSecondsToTicks(2);
        wpd->timeoutAction = 0;
    }

    OSRestoreInterrupts(enabled);

    DEBUGPrint("handle = %d, repid = %02x\n", handle, report);

    buffer = (BT_HDR*)GKI_getbuf((u8)(length + 18));
    buffer->len = (u8)(length + 1);
    buffer->offset = 10;

    bytes = (u8*)(buffer + 1) + buffer->offset;
    bytes[0] = report;
    memcpy(&bytes[1], data, length);

    if (rumble) {
        bytes[1] |= OUTPUT_RUMBLE;
    } else {
        bytes[1] &= ~OUTPUT_RUMBLE;
    }

    BTA_HhSendData(handle, buffer);
}

static s32 SendCommand(s32 chan, WPADCommand command) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    s32 status = wpd->waitingStatus ? WPAD_ERR_BUSY : GetConnectionStatus(chan);

    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NONE) {
        SendReport(chan, command);
    }

    // The remote does not answer any more
    if (status == WPAD_ERR_BUSY) {
        if ((s32)OSTicksToSeconds(__OSGetSystemTime() - wpd->commandTime) > 1 && sSleepMinutes) {
            wpd->commandTime = __OSGetSystemTime();
            Disconnect(chan, FALSE);
        }
    }

    return status;
}

// Rates the connection from 0 to 100 by the number of reports. The speaker stops when it is bad
static void UpdateRadioQuality(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    u32 expected = 2;
    u16 quality;

    if (sRadioCounter != RADIO_PERIOD) {
        return;
    }

    quality = wpd->radioQuality * 9;
    quality += (u16)(wpd->packetCount * 100 / expected);
    quality /= 10;
    quality = quality > 100 ? 100 : quality;

    wpd->radioQuality = quality;
    wpd->packetCount = 0;

    if (wpd->streamStopped) {
        if (quality > 85) {
            wpd->streamStopped = FALSE;
            wpd->streamCounter = 0;
        } else if (quality > 80) {
            wpd->streamCounter++;
            if (wpd->streamCounter >= 20) {
                wpd->streamStopped = FALSE;
                wpd->streamCounter = 0;
            }
        }
    } else {
        if (quality < 75) {
            wpd->streamStopped = TRUE;
            wpd->streamCounter = 0;
        } else if (quality < 80) {
            wpd->streamCounter++;
            if (wpd->streamCounter >= 1) {
                wpd->streamStopped = TRUE;
                wpd->streamCounter = 0;
            }
        }
    }
}

static u8 ButtonsChanged(u16 now, u16 before) {
    return now != before ? TRUE : FALSE;
}

static u8 ValueChanged(s32 now, s32 before, s32 limit) {
    s32 difference = now - before < 0 ? before - now : now - before;

    return difference > limit ? TRUE : FALSE;
}

// A sensor only counts as moved when it changes often enough
static BOOL FilterNoise(WPADControlBlock* wpd, u8 filter, BOOL changed) {
    if (changed) {
        wpd->changeCounts[filter]++;
        if (wpd->changeCounts[filter] > sChangeLimits[filter]) {
            wpd->changeCounts[filter] = 0;
            wpd->steadyCounts[filter] = 0;
            return TRUE;
        }
    } else {
        wpd->steadyCounts[filter] = (wpd->steadyCounts[filter] + 1) % sSteadyLimits[filter];
        if (wpd->steadyCounts[filter] == sSteadyLimits[filter] - 1 && wpd->changeCounts[filter]) {
            wpd->changeCounts[filter]--;
        }
    }

    return FALSE;
}

#define CHANGED(field, limit) ValueChanged(now->field, before->field, limit)

static BOOL IsStatusChanged(WPADControlBlock* wpd, void* nowData, void* beforeData) {
    WPADStatus* now = nowData;
    WPADStatus* before = beforeData;
    u8 changed = FALSE;

    if (wpd->dataFormat != WPAD_FMT_VSM_EXTENDED && (now->err == WPAD_ERR_NONE || now->err == WPAD_ERR_CORRUPTED) &&
        (before->err == WPAD_ERR_NONE || before->err == WPAD_ERR_CORRUPTED)) {
        changed |= ButtonsChanged(now->button, before->button);
        changed |= FilterNoise(wpd, FILTER_ACC, CHANGED(accX, 12) | CHANGED(accY, 12) | CHANGED(accZ, 12));
        changed |= FilterNoise(wpd, FILTER_DPD,
                               CHANGED(obj[0].x, 2) | CHANGED(obj[0].y, 2) | CHANGED(obj[1].x, 2) |
                                   CHANGED(obj[1].y, 2) | CHANGED(obj[2].x, 2) | CHANGED(obj[2].y, 2) |
                                   CHANGED(obj[3].x, 2) | CHANGED(obj[3].y, 2));
    }

    if (now->err == WPAD_ERR_NONE && before->err == WPAD_ERR_NONE) {
        switch (wpd->dataFormat) {
            case WPAD_FMT_FREESTYLE:
            case WPAD_FMT_FREESTYLE_ACC:
            case WPAD_FMT_FREESTYLE_ACC_DPD: {
                WPADFSStatus* now = nowData;
                WPADFSStatus* before = beforeData;

                changed |= FilterNoise(wpd, FILTER_EXTENSION,
                                       CHANGED(fsAccX, 12) | CHANGED(fsAccY, 12) | CHANGED(fsAccZ, 12));
                changed |= CHANGED(fsStickX, 1);
                changed |= CHANGED(fsStickY, 1);
                break;
            }
            case WPAD_FMT_CLASSIC:
            case WPAD_FMT_CLASSIC_ACC:
            case WPAD_FMT_CLASSIC_ACC_DPD:
            case WPAD_FMT_GUITAR:
            case WPAD_FMT_DRUM: {
                WPADCLStatus* now = nowData;
                WPADCLStatus* before = beforeData;
                s32 leftUnit;
                s32 rightUnit;
                s32 triggerUnit;

                // Smallest step that each mode can report
                switch (wpd->devMode) {
                    case WPAD_DEV_MODE_CLASSIC_REDUCED:
                        leftUnit = 16;
                        rightUnit = 32;
                        triggerUnit = 8;
                        break;
                    case WPAD_DEV_MODE_CLASSIC_STANDARD:
                        leftUnit = 4;
                        rightUnit = 4;
                        triggerUnit = 1;
                        break;
                    default:
                        leftUnit = 1;
                        rightUnit = 1;
                        triggerUnit = 1;
                        break;
                }

                changed |= ButtonsChanged(now->clButton, before->clButton);
                changed |= ValueChanged(now->clLStickX / leftUnit, before->clLStickX / leftUnit, 1);
                changed |= ValueChanged(now->clLStickY / leftUnit, before->clLStickY / leftUnit, 1);
                changed |= ValueChanged(now->clRStickX / rightUnit, before->clRStickX / rightUnit, 1);
                changed |= ValueChanged(now->clRStickY / rightUnit, before->clRStickY / rightUnit, 1);
                changed |= ValueChanged(now->clTriggerL / triggerUnit, before->clTriggerL / triggerUnit, 1);
                changed |= ValueChanged(now->clTriggerR / triggerUnit, before->clTriggerR / triggerUnit, 1);
                break;
            }
            case WPAD_FMT_TRAIN: {
                WPADTRStatus* now = nowData;
                WPADTRStatus* before = beforeData;

                changed |= ButtonsChanged(now->trButton, before->trButton);
                changed |= CHANGED(brake, 1);
                changed |= CHANGED(mascon, 1);
                break;
            }
            case WPAD_FMT_BALANCE_CHECKER: {
                WPADBLStatus* now = nowData;
                WPADBLStatus* before = beforeData;

                changed |= FilterNoise(wpd, FILTER_EXTENSION,
                                       CHANGED(press[0], 50) | CHANGED(press[1], 50) | CHANGED(press[2], 50) |
                                           CHANGED(press[3], 50));
                break;
            }
            case WPAD_FMT_VSM:
            case WPAD_FMT_VSM_EXTENDED: {
                WPADVSStatus* now = nowData;
                WPADVSStatus* before = beforeData;
                int i;

                changed |= ButtonsChanged(now->state, before->state);
                changed |= CHANGED(level, 32);
                for (i = 0; i < 5; i++) {
                    changed |= ValueChanged(now->samples[i], now->lastSamples[i], 32);
                }
                break;
            }
        }
    }

    return changed;
}

// Holding plus, minus, A and B sets the center of the sticks again
static void CheckRecalibration(s32 chan, void* data) {
    WPADControlBlock* wpd = _wpdcb[chan];
    WPADCLStatus* status = data;
    s8 held = 0;

    if ((wpd->dataFormat == WPAD_FMT_FREESTYLE || wpd->dataFormat == WPAD_FMT_FREESTYLE_ACC ||
         wpd->dataFormat == WPAD_FMT_FREESTYLE_ACC_DPD) &&
        status->button == RECALIBRATION_BUTTONS) {
        held = 1;
    }

    if ((wpd->dataFormat == WPAD_FMT_CLASSIC || wpd->dataFormat == WPAD_FMT_CLASSIC_ACC ||
         wpd->dataFormat == WPAD_FMT_CLASSIC_ACC_DPD) &&
        (status->button == RECALIBRATION_BUTTONS ||
         (status->clButton == RECALIBRATION_CL_BUTTONS && status->err == WPAD_ERR_NONE))) {
        held = 1;
    }

    wpd->recalibrationCount += held;
    if (wpd->recalibrationCount > RECALIBRATION_COUNT) {
        WPADRecalibrate(chan);
    }
}

// Turns off the remotes that nobody uses and keeps the screen saver away while one is in use
static void UpdateController(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL active = FALSE;
    BOOL enabled;
    u8 index;
    WPADStatus* status;
    BOOL changed;

    if (sStatusCounter != STATUS_PERIOD) {
        return;
    }

    enabled = OSDisableInterrupts();
    index = wpd->rxIndex != 0 ? 0 : 1;
    status = (WPADStatus*)wpd->rxBuffers[index];
    OSRestoreInterrupts(enabled);

    changed = IsStatusChanged(wpd, status, wpd->lastStatus);
    CheckRecalibration(chan, status);

    if (changed) {
        active = TRUE;
        wpd->lastChangeTime = __OSGetSystemTime();
        memcpy(wpd->lastStatus, status, WPAD_RX_BUFFER_SIZE);
    } else if (sSleepMinutes) {
        s32 idle = OSTicksToSeconds(__OSGetSystemTime() - wpd->lastChangeTime);

        if (idle > sSleepMinutes * 60) {
            Disconnect(chan, FALSE);
        }
    }

    if (((WPADStatus*)wpd->lastStatus)->err != WPAD_ERR_NONE &&
        ((WPADStatus*)wpd->lastStatus)->err != WPAD_ERR_CORRUPTED) {
        memcpy(wpd->lastStatus, status, WPAD_RX_BUFFER_SIZE);
    }

    ResetScreenSaver(active);
}

static BOOL ProcessExtensionQueue(s32 chan, BOOL sent) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL result = FALSE;
    WPADCommand command;

    if (sent) {
        return TRUE;
    }

    if (sExtensionCounters[chan] == RETRY_PERIOD && PeekCommand(&wpd->extensionQueue, &command) &&
        (command.report == REPORT_DATA_FORMAT || wpd->info.attach) && SendCommand(chan, command) == WPAD_ERR_NONE) {
        PopCommand(&wpd->extensionQueue);
        result = TRUE;
        sExtensionCounters[chan] = 0;
    }

    sExtensionCounters[chan] =
        sExtensionCounters[chan] == RETRY_PERIOD ? sExtensionCounters[chan] : sExtensionCounters[chan] + 1;
    return result;
}

static BOOL ProcessQueue(s32 chan, BOOL sent) {
    WPADControlBlock* wpd = _wpdcb[chan];
    WPADCommand command;

    if (sent) {
        return TRUE;
    }

    if (PeekCommand(&wpd->queue, &command) && SendCommand(chan, command) == WPAD_ERR_NONE) {
        PopCommand(&wpd->queue);
        return TRUE;
    }

    return FALSE;
}

// Every report carries the state of the motor, so it only needs a report of its own when nothing else is sent
static void ProcessMotor(s32 chan, BOOL sent) {
    WPADCommand command;

    if (sent == TRUE || GetQueueLength(&_wpdcb[chan]->queue) > 0) {
        _wpdcb[chan]->rumbleChanged = FALSE;
    } else if (sRumbleCounters[chan] == RETRY_PERIOD) {
        _wpdcb[chan]->rumbleChanged = FALSE;
        command.report = REPORT_RUMBLE;
        command.length = 1;
        command.data[0] = 0;
        command.callback = NULL;
        SendReport(chan, command);
    }

    sRumbleCounters[chan] = _wpdcb[chan]->rumbleChanged ? sRumbleCounters[chan] + 1 : 0;
}

static void UpdateSettings(void) {
    if (SCCheckStatus() != SC_STATUS_OK) {
        return;
    }

    WUDUpdateSCSetting();

    if (sReadSettings) {
        sDpdSensitivity = ReadDpdSensitivity();
        sSensorBarPosition = ReadSensorBarPosition();
        sMotorEnabled = ReadMotorMode();
        sSpeakerVolume = ReadSpeakerVolume();
        sReadSettings = FALSE;
    }
}

static void AvoidWifiChannel(void) {
    u8* channel;
    BOOL enabled;

    if (sWifiCounter != WIFI_PERIOD) {
        return;
    }

    channel = OSPhysicalToCached(WIFI_CHANNEL_ADDR);
    DCInvalidateRange(channel, sizeof(*channel));
    DEBUGPrint("Check the update of WiFi using channel\n");
    DEBUGPrint("WiFi uses channel = %d\n", *channel);

    if (sWifiChannel == *channel) {
        return;
    }

    enabled = OSDisableInterrupts();
    sWifiChannel = *channel;
    OSRestoreInterrupts(enabled);

    WUDSetDisableChannel(sWifiChannel);
}

static void ResetModule(BOOL saveSimpleDevices) {
    BTA_DmSendHciReset();
    Shutdown(saveSimpleDevices);
}

static BOOL ProcessReconnect(s32 mode) {
    if (mode >= 0) {
        if (--sReconnectWait <= 0) {
            DEBUGPrint("Reconnect Start!!\n");
            ResetModule(mode);
        }
        return TRUE;
    }

    return FALSE;
}

static void ConnectionCallback(WUDDevInfo* info, u8 opened);
static void ReceiveCallback(u8 handle, u8* report, u16 length);

static void ManageHandler(OSAlarm* alarm, OSContext* context) {
    s32 status = WPADGetStatus();
    s32 chan;
    BOOL sent;

    if (status != WPAD_STATE_SETUP) {
        if (status == WPAD_STATE_ENABLED && !sInitialized) {
            sInitialized = TRUE;
            sReconnectWait = RECONNECT_WAIT;
            WUDSetHidConnCallback(ConnectionCallback);
            WUDSetHidRecvCallback(ReceiveCallback);
        }
        return;
    }

    if (ProcessReconnect(sReconnectMode)) {
        return;
    }

    AvoidWifiChannel();
    UpdateSettings();

    for (chan = 0; chan < WPAD_MAX_CONTROLLERS; chan++) {
        sent = FALSE;

        if (_wpdcb[chan]->used) {
            sent |= ProcessExtensionQueue(chan, sent);
            sent |= ProcessQueue(chan, sent);
            ProcessMotor(chan, sent);
            UpdateController(chan);
            UpdateRadioQuality(chan);
        }

        if (_wpdcb[chan]->extensionRemoved && _wpdcb[chan]->extensionRemovedWait-- < 0) {
            _wpdcb[chan]->extensionRemoved = FALSE;
        }
    }

    sRadioCounter = sRadioCounter == RADIO_PERIOD ? 0 : sRadioCounter + 1;
    sStatusCounter = sStatusCounter == STATUS_PERIOD ? 0 : sStatusCounter + 1;
    sWifiCounter = sWifiCounter == WIFI_PERIOD ? 0 : sWifiCounter + 1;

    BTA_HhGetAclQueueInfo();
}

static void ManageAlarmHandler(OSAlarm* alarm, OSContext* context) {
    OSSwitchFiberEx((u32)alarm, (u32)context, 0, 0, (u32)ManageHandler, (u32)&sManageStack[sizeof(sManageStack)]);
}

static void ClearControlBlock(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    int i;

    wpd->infoDest = NULL;
    wpd->motor = FALSE;
    wpd->resultCallback = NULL;
    wpd->extensionCallback = NULL;
    wpd->samplingCallback = NULL;
    wpd->samplingBuffer = NULL;
    wpd->samplingIndex = 0;
    wpd->samplingLength = 0;
    wpd->dataFormat = WPAD_FMT_CORE;
    wpd->status = WPAD_ERR_NO_CONTROLLER;
    wpd->devType = WPAD_DEV_NOT_FOUND;
    wpd->devMode = WPAD_DEV_MODE_NORMAL;
    wpd->stickOriginSet = FALSE;
    wpd->recalibrationCount = 0;
    wpd->waitingStatus = FALSE;
    wpd->dummySpotSize = 12;
    wpd->dpdFormat = 0;
    wpd->dpdRequest = 0;

    for (i = 0; i < WPAD_FILTERS; i++) {
        wpd->changeCounts[i] = 0;
        wpd->steadyCounts[i] = 0;
    }

    wpd->lastChangeTime = __OSGetSystemTime();
    wpd->commandTime = __OSGetSystemTime();
    wpd->timeoutAction = 0;
    wpd->volumeRequest = 0;
    wpd->volumeCallback = NULL;
    wpd->readBuffer = NULL;
    wpd->readAddress = 0;
    wpd->readLength = 0;
    wpd->readError = 0;
    wpd->handle = INVALID_HANDLE;
    wpd->used = FALSE;
    wpd->setup = FALSE;
    wpd->oldFirmware = FALSE;
    wpd->streamStopped = TRUE;
    wpd->streamCounter = 0;
    wpd->streamFrames = 0;
    wpd->keyIndex = 0;
    wpd->radioQuality = 0;
    wpd->packetCount = 0;
    wpd->disconnecting = TRUE;
    wpd->infoLocked = FALSE;
    wpd->infoCallback = NULL;
    wpd->continuous = FALSE;
    wpd->boardBattery = WPAD_BATTERY_LEVEL_MAX;
    wpd->lastDevType = WPAD_DEV_NOT_FOUND;
    wpd->extensionRemoved = FALSE;
    wpd->extensionRemovedWait = 0;

    memset(&wpd->info, 0, sizeof(wpd->info));
    memset(wpd->readData, 0, sizeof(wpd->readData));
    memset(&wpd->calibration, 0, sizeof(wpd->calibration));
    memset(&wpd->extensionCalibration, 0, sizeof(wpd->extensionCalibration));
    memset(wpd->key, 0, sizeof(wpd->key));
    memset(wpd->cipherAdd, 0, sizeof(wpd->cipherAdd));
    memset(wpd->cipherXor, 0, sizeof(wpd->cipherXor));
    memset(&wpd->gameInfo, 0, sizeof(wpd->gameInfo));

    wpd->rxIndex = 0;
    memset(wpd->rxBuffers, 0, sizeof(wpd->rxBuffers));
    ((WPADStatus*)wpd->rxBuffers[0])->err = WPAD_ERR_NO_CONTROLLER;
    ((WPADStatus*)wpd->rxBuffers[1])->err = WPAD_ERR_NO_CONTROLLER;
    memcpy(wpd->lastStatus, wpd->rxBuffers[0], sizeof(wpd->lastStatus));

    wpd->gameInfoResults[0] = WPAD_ERR_NO_CONTROLLER;
    wpd->gameInfoResults[1] = WPAD_ERR_NO_CONTROLLER;

    wpd->queue.commands = wpd->commands;
    wpd->queue.capacity = WPAD_COMMANDS;
    wpd->extensionQueue.commands = wpd->extensionCommands;
    wpd->extensionQueue.capacity = WPAD_EXTENSION_COMMANDS;

    WPADiClearQueue(&wpd->queue);
    WPADiClearQueue(&wpd->extensionQueue);
    WPADiClearMemBlock(chan);

    sExtensionCounters[chan] = 0;
    sRumbleCounters[chan] = 0;
}

static void InitLibrary(void) {
    s32 chan;
    int i;

    SetSensorBarPower(TRUE);

    for (i = 0; i < WUD_MAX_DEVICES; i++) {
        sHandleChannels[i] = INVALID_HANDLE;
    }

    DEBUGPrint("WPADInit()\n");

    for (chan = 0; chan < WPAD_MAX_CONTROLLERS; chan++) {
        _wpdcb[chan] = &sControlBlocks[chan];
        sChannelUsed[chan] = FALSE;
        _wpdcb[chan]->connectCallback = NULL;
        ClearControlBlock(chan);
        OSInitThreadQueue(&sControlBlocks[chan].threadQueue);
        sExtensionCounters[chan] = 0;
        sRumbleCounters[chan] = 0;
    }

    sSleepMinutes = DEFAULT_SLEEP_MINUTES;
    sGameCode = OSGetAppGamename();
    sGameType = OSGetAppType();
    sDpdSensitivity = ReadDpdSensitivity();
    sSensorBarPosition = ReadSensorBarPosition();
    sMotorEnabled = ReadMotorMode();
    sSpeakerVolume = ReadSpeakerVolume();
    sRadioCounter = 0;
    sStatusCounter = 0;
    sWifiCounter = 0;
    sShutdown = FALSE;
    sReadSettings = TRUE;
    sWifiChannel = -1;
    sUsedByKPAD = FALSE;

    OSRegisterVersion(__WPADVersion);

    if (_wpadVSMInit) {
        _wpadVSMInit();
    }
    if (_wpadTRNInit) {
        _wpadTRNInit();
    }
    if (_wpadGTRInit) {
        _wpadGTRInit();
    }
    if (_wpadDRMInit) {
        _wpadDRMInit();
    }

    OSCreateAlarm(&sManageAlarm);
    OSSetPeriodicAlarm(&sManageAlarm, OSGetTime(), OSMillisecondsToTicks(1), ManageAlarmHandler);
}

void WPADInit(void) {
    sStarted = TRUE;

    if (!sShutdownRegistered) {
        OSRegisterShutdownFunction(&sShutdownInfo);
        sShutdownRegistered = TRUE;
    }

    if (WUDInit()) {
        sInitialized = FALSE;
        sReconnectMode = -1;
        sReconnectWait = RECONNECT_WAIT;
        InitLibrary();
    }
}

BOOL WPADStartFastSimpleSync(void) {
    return WUDStartFastSyncSimple();
}

BOOL WPADStopSimpleSync(void) {
    return WUDStopSyncSimple();
}

BOOL WPADCancelSyncDevice(void) {
    return WUDCancelSyncDevice();
}

WPADSyncDeviceCallback WPADSetSimpleSyncCallback(WPADSyncDeviceCallback callback) {
    return WUDSetSyncSimpleCallback(callback);
}

void WPADRegisterAllocator(WPADAlloc alloc, WPADFree free) {
    WUDRegisterAllocator(alloc, free);
}

s32 WPADGetStatus(void) {
    return WUDGetStatus();
}

u8 WPADGetRadioSensitivity(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    u8 quality = wpd->radioQuality;

    OSRestoreInterrupts(enabled);
    return quality;
}

void WPADGetAddress(s32 chan, u8* address) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    s8 handle = wpd->handle;
    u8* source;

    OSRestoreInterrupts(enabled);

    source = _WUDGetDevAddr(handle);
    if (source) {
        memcpy(address, source, BD_ADDR_LEN);
    } else {
        memset(address, 0, BD_ADDR_LEN);
    }
}

u8 WPADGetSensorBarPosition(void) {
    BOOL enabled = OSDisableInterrupts();
    u8 position = sSensorBarPosition;

    OSRestoreInterrupts(enabled);
    return position;
}

static void SetupDoneCallback(s32 chan, s32 result) {
    WPADControlBlock* wpd = _wpdcb[chan];

    if (result == WPAD_ERR_NONE) {
        wpd->setup = TRUE;
        if (wpd->connectCallback) {
            wpd->connectCallback(chan, result);
        }
    } else {
        Disconnect(chan, FALSE);
    }
}

static void SetupStepCallback(s32 chan, s32 result) {
    WPADControlBlock* wpd = _wpdcb[chan];

    if (result != WPAD_ERR_NONE) {
        WPADiClearQueue(&wpd->queue);
        Disconnect(chan, FALSE);
    }
}

// Only the first firmware lets the host read the address that was asked for
static void FirmwareCheckCallback(s32 chan, s32 result) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled;
    u16 size;
    u32 address;
    u8 leds;

    if (result == WPAD_ERR_NO_CONTROLLER) {
        return;
    }

    enabled = OSDisableInterrupts();
    wpd->oldFirmware = result == WPAD_ERR_NONE ? TRUE : FALSE;
    wpd->status = WPAD_ERR_NONE;
    OSRestoreInterrupts(enabled);

    size = result == WPAD_ERR_NONE ? CALIBRATION_SIZE_OLD : CALIBRATION_SIZE;
    address = result == WPAD_ERR_NONE ? MEMORY_CALIBRATION_OLD : MEMORY_CALIBRATION;

    DEBUGPrint(" ==>this error means that the firmware is for NDEV %s\n", wpd->oldFirmware ? "2.0" : "2.1 or later");

    leds = wpd->devType == WPAD_DEV_BALANCE_CHECKER ? 1 : 1 << chan;

    WPADiSendSetReportType(&wpd->queue, WPAD_FMT_CORE, wpd->continuous, SetupStepCallback);
    WPADiSendDPDCSB(&wpd->queue, FALSE, SetupStepCallback);
    WPADiSendSetPort(&wpd->queue, leds, SetupStepCallback);
    WPADiSendReadData(&wpd->queue, wpd->readData, sizeof(WPADGameInfo), MEMORY_GAME_INFO, SetupStepCallback);
    WPADiSendReadData(&wpd->queue, wpd->readData, sizeof(WPADGameInfo), MEMORY_GAME_INFO_COPY, SetupStepCallback);
    WPADiSendReadData(&wpd->queue, wpd->readData, size, address, SetupDoneCallback);
    WPADiSendGetContStat(&wpd->queue, NULL, NULL);
}

// A remote gets the channel that it had last, or else the first free one
static s32 AssignChannel(WUDDevInfo* info) {
    u8* address;
    int i;
    s32 chan = WPAD_CHAN_INVALID;

    address = _WUDGetDevAddr(info->handle);

    if (!memcmp(info->config.name, "Nintendo RVL-WBC", 16)) {
        chan = WPAD_CHAN3;
        if (_wpdcb[chan]->used) {
            btm_remove_acl(address);
            return WPAD_CHAN_INVALID;
        }
    } else {
        for (i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
            if (WUDIsLatestDevice(i, address) && !sChannelUsed[i]) {
                chan = i;
                break;
            }

            if (!sChannelUsed[i] && chan < WPAD_CHAN0) {
                chan = i;
            }
        }
    }

    if (!WUDIsLatestDevice(chan, address)) {
        WUDSetDeviceHistory(chan, address);
    }

    sChannelUsed[chan] = TRUE;
    return chan;
}

static void ConnectionCallback(WUDDevInfo* info, u8 opened) {
    u8 handle = info->handle;
    s32 chan;
    WPADControlBlock* wpd;
    WPADCommand command;

    DEBUGPrint("connection is %s\n", opened ? "opened" : "closed");

    if (opened) {
        chan = AssignChannel(info);
        if (chan < 0) {
            return;
        }

        sHandleChannels[handle] = chan;
        ClearControlBlock(chan);
        wpd = _wpdcb[chan];

        if (!memcmp(info->config.name, "Nintendo RVL-CNT", 16)) {
            wpd->devType = WPAD_DEV_CORE;
            wpd->dataFormat = WPAD_FMT_CORE;
        } else if (!memcmp(info->config.name, "Nintendo RVL-WBC", 16) && WUDIsLinkedWBC()) {
            wpd->devType = WPAD_DEV_BALANCE_CHECKER;
            wpd->dataFormat = WPAD_FMT_BALANCE_CHECKER;
        } else {
            wpd->devType = WPAD_DEV_FUTURE;
            wpd->dataFormat = WPAD_FMT_CORE;
        }

        wpd->handle = handle;
        wpd->used = TRUE;
        wpd->status = WPAD_ERR_NONE;
        wpd->radioQuality = 100;
        wpd->disconnecting = FALSE;
        wpd->cipher = WPAD_CIPHER_NONE;
        wpd->lastDevType = wpd->devType;

        WPADiSendReadData(&wpd->queue, wpd->readData, 1, MEMORY_FIRMWARE_CHECK, FirmwareCheckCallback);
        ResetScreenSaver(TRUE);
    } else {
        chan = sHandleChannels[handle];
        sHandleChannels[handle] = INVALID_HANDLE;

        if (chan != WPAD_CHAN_INVALID) {
            wpd = _wpdcb[chan];
            wpd->status = WPAD_ERR_NO_CONTROLLER;

            if (wpd->resultCallback) {
                wpd->resultCallback(chan, WPAD_ERR_NO_CONTROLLER);
            } else if (wpd->transfer.callback) {
                wpd->transfer.callback(chan, WPAD_ERR_NO_CONTROLLER);
            }

            while (PeekCommand(&wpd->queue, &command)) {
                if (command.callback) {
                    command.callback(chan, WPAD_ERR_NO_CONTROLLER);
                }
                PopCommand(&wpd->queue);
            }

            DEBUGPrint("clean up command queue\n");

            if (wpd->samplingBuffer) {
                WPADSetAutoSamplingBuf(chan, wpd->samplingBuffer, wpd->samplingLength);
            }

            ClearControlBlock(chan);
            sChannelUsed[chan] = FALSE;

            if (wpd->connectCallback) {
                wpd->connectCallback(chan, WPAD_ERR_NO_CONTROLLER);
            }
        } else {
            DEBUGPrint("WARNING: disconnection for device handle not assigned to channel.\n");
        }
    }
}

static void ReceiveCallback(u8 handle, u8* report, u16 length) {
    u8 chan = sHandleChannels[handle];
    s32 result;

    if (chan < WPAD_MAX_CONTROLLERS) {
        result = WPADiHIDParser(chan, report);
        if (result) {
            DEBUGPrint("HID Parser reports: %d\n", result);
        }
    }
}

void WPADGetAccGravityUnit(s32 chan, u32 type, WPADAcc* acc) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();

    if (acc) {
        switch (type) {
            case WPAD_DEV_CORE:
                acc->x = wpd->calibration.acc1G.x - wpd->calibration.acc0G.x;
                acc->y = wpd->calibration.acc1G.y - wpd->calibration.acc0G.y;
                acc->z = wpd->calibration.acc1G.z - wpd->calibration.acc0G.z;
                break;
            case WPAD_DEV_FREESTYLE:
                acc->x = wpd->extensionCalibration.fs.acc1G.x - wpd->extensionCalibration.fs.acc0G.x;
                acc->y = wpd->extensionCalibration.fs.acc1G.y - wpd->extensionCalibration.fs.acc0G.y;
                acc->z = wpd->extensionCalibration.fs.acc1G.z - wpd->extensionCalibration.fs.acc0G.z;
                break;
        }
    }

    OSRestoreInterrupts(enabled);
}

static s32 GetConnectionStatus(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    s32 status = wpd->status;

    OSRestoreInterrupts(enabled);
    return status;
}

static void LedsOffCallback(s32 chan, s32 result) {
    WPADControlBlock* wpd = _wpdcb[chan];

    if (result != WPAD_ERR_NO_CONTROLLER) {
        BTA_HhClose(wpd->handle);
    }
}

static void Disconnect(s32 chan, BOOL ledsOff) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled;
    BD_ADDR address;

    if (GetConnectionStatus(chan) == WPAD_ERR_NO_CONTROLLER) {
        return;
    }

    if (ledsOff) {
        enabled = OSDisableInterrupts();
        if (wpd->disconnecting) {
            OSRestoreInterrupts(enabled);
            return;
        }
        wpd->disconnecting = TRUE;
        OSRestoreInterrupts(enabled);
        WPADControlLed(chan, 0, LedsOffCallback);
    } else {
        WPADGetAddress(chan, address);
        btm_remove_acl(address);
    }
}

void WPADDisconnect(s32 chan) {
    if (GetConnectionStatus(chan) == WPAD_ERR_NO_CONTROLLER) {
        return;
    }

    WUDSetDeviceHistory(chan, NULL);
    Disconnect(chan, TRUE);
}

s32 WPADProbe(s32 chan, u32* type) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    s32 status;

    if (type) {
        *type = wpd->devType;
    }

    status = wpd->status;
    if (status != WPAD_ERR_NO_CONTROLLER) {
        if (wpd->devType == WPAD_DEV_NOT_FOUND) {
            status = WPAD_ERR_NO_CONTROLLER;
        } else if (!wpd->setup) {
            status = WPAD_ERR_BUSY;
        }
    }

    OSRestoreInterrupts(enabled);
    return status;
}

WPADSamplingCallback WPADSetSamplingCallback(s32 chan, WPADSamplingCallback callback) {
    WPADControlBlock* wpd = _wpdcb[chan];
    WPADSamplingCallback old;
    BOOL enabled;

    if (WPADIsUsedCallbackByKPAD()) {
        OSReport("WARNING: Overwritten the callback needed by KPAD.\n");
        OSReport("         Please call KPADSetSamplingCallback instead of WPADSetSamplingCallback.\n");
    }

    enabled = OSDisableInterrupts();
    old = wpd->samplingCallback;
    wpd->samplingCallback = callback;
    OSRestoreInterrupts(enabled);
    return old;
}

WPADConnectCallback WPADSetConnectCallback(s32 chan, WPADConnectCallback callback) {
    WPADControlBlock* wpd = _wpdcb[chan];
    WPADConnectCallback old;
    BOOL enabled;

    if (WPADIsUsedCallbackByKPAD()) {
        OSReport("WARNING: Overwritten the callback needed by KPAD.\n");
        OSReport("         Please call KPADSetConnectCallback instead of WPADSetConnectCallback.\n");
    }

    enabled = OSDisableInterrupts();
    old = wpd->connectCallback;
    wpd->connectCallback = callback;
    OSRestoreInterrupts(enabled);
    return old;
}

WPADExtensionCallback WPADSetExtensionCallback(s32 chan, WPADExtensionCallback callback) {
    WPADControlBlock* wpd = _wpdcb[chan];
    WPADExtensionCallback old;
    BOOL enabled = OSDisableInterrupts();

    old = wpd->extensionCallback;
    wpd->extensionCallback = callback;
    OSRestoreInterrupts(enabled);
    return old;
}

u32 WPADGetDataFormat(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    u32 format = wpd->dataFormat;

    OSRestoreInterrupts(enabled);
    return format;
}

s32 WPADSetDataFormat(s32 chan, u32 format) {
    WPADControlBlock* wpd = _wpdcb[chan];
    s32 status;
    BOOL enabled = OSDisableInterrupts();
    BOOL setup = wpd->setup;
    u32 current;

    status = wpd->status;
    current = wpd->dataFormat;
    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        return WPAD_ERR_NO_CONTROLLER;
    }

    if (!setup) {
        return WPAD_ERR_BUSY;
    }

    if (current == format) {
        return WPAD_ERR_NONE;
    }

    if (WPADiSendSetReportType(&wpd->queue, format, wpd->continuous, NULL)) {
        enabled = OSDisableInterrupts();
        wpd->dataFormat = format;
        OSRestoreInterrupts(enabled);
        return WPAD_ERR_NONE;
    }

    return WPAD_ERR_BUSY;
}

s32 WPADGetInfo(s32 chan, WPADInfo* info) {
    s32 result = WPADGetInfoAsync(chan, info, SyncCallback);

    if (result == WPAD_ERR_BUSY) {
        return result;
    }

    return WaitForResult(chan);
}

static void InfoCallback(s32 chan, s32 result) {
    WPADControlBlock* wpd = _wpdcb[chan];

    if (wpd->infoCallback) {
        wpd->infoCallback(chan, result);
    }

    wpd->infoCallback = NULL;
    wpd->infoLocked = FALSE;
}

s32 WPADGetInfoAsync(s32 chan, WPADInfo* info, WPADCallback callback) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled;
    BOOL setup;
    s32 status;
    u8 locked;

    enabled = OSDisableInterrupts();
    setup = wpd->setup;
    status = wpd->status;
    locked = wpd->infoLocked;
    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        goto end;
    }

    if (!setup || locked) {
        status = WPAD_ERR_BUSY;
        goto end;
    }

    enabled = OSDisableInterrupts();
    wpd->infoLocked = TRUE;
    wpd->infoCallback = callback;
    OSRestoreInterrupts(enabled);

    if (WPADiSendGetContStat(&wpd->queue, info, InfoCallback)) {
        status = WPAD_ERR_NONE;
        goto end;
    }

    status = WPAD_ERR_BUSY;

    enabled = OSDisableInterrupts();
    wpd->infoLocked = FALSE;
    wpd->infoCallback = NULL;
    OSRestoreInterrupts(enabled);

end:
    if (status != WPAD_ERR_NONE && callback) {
        callback(chan, status);
    }

    return status;
}

void WPADControlMotor(s32 chan, u32 command) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();

    if (wpd->status == WPAD_ERR_NO_CONTROLLER) {
        OSRestoreInterrupts(enabled);
        return;
    }

    // A running motor can be stopped even when the settings turn the rumble off
    if (!sMotorEnabled && (command != WPAD_MOTOR_STOP || wpd->motor != TRUE)) {
        OSRestoreInterrupts(enabled);
        return;
    }

    if ((command == WPAD_MOTOR_STOP && wpd->motor == FALSE) || (command == WPAD_MOTOR_RUMBLE && wpd->motor == TRUE)) {
        OSRestoreInterrupts(enabled);
        return;
    }

    wpd->motor = command != WPAD_MOTOR_STOP ? TRUE : FALSE;
    wpd->rumbleChanged = TRUE;
    OSRestoreInterrupts(enabled);
}

void WPADEnableMotor(BOOL enable) {
    BOOL enabled = OSDisableInterrupts();

    sMotorEnabled = enable;
    OSRestoreInterrupts(enabled);
}

BOOL WPADIsMotorEnabled(void) {
    BOOL enabled = OSDisableInterrupts();
    BOOL motor = sMotorEnabled;

    OSRestoreInterrupts(enabled);
    return motor;
}

s32 WPADControlLed(s32 chan, u8 pattern, WPADCallback callback) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL sent;
    BOOL enabled;
    BOOL setup;
    s32 status;

    status = WPAD_ERR_NONE;
    enabled = OSDisableInterrupts();
    status = wpd->status;
    setup = wpd->setup;
    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        goto end;
    }

    if (!setup) {
        status = WPAD_ERR_BUSY;
        goto end;
    }

    sent = WPADiSendSetPort(&wpd->queue, pattern, callback);
    status = sent ? WPAD_ERR_NONE : WPAD_ERR_BUSY;

end:
    if (status != WPAD_ERR_NONE && callback) {
        callback(chan, status);
    }

    return status;
}

BOOL WPADSaveConfig(SCFlushCallback callback) {
    BOOL success = TRUE;
    BOOL enabled;
    u8 volume;
    u8 motor;

    if (SCCheckStatus() != SC_STATUS_OK) {
        return FALSE;
    }

    enabled = OSDisableInterrupts();
    volume = sSpeakerVolume;
    motor = sMotorEnabled ? TRUE : FALSE;
    OSRestoreInterrupts(enabled);

    success &= SCSetWpadSpeakerVolume(volume);
    success &= SCSetWpadMotorMode(motor);

    if (success) {
        SCFlushAsync(callback);
    } else if (callback) {
        callback(SC_STATUS_ERROR);
    }

    return success;
}

static u32 GetStatusSize(u32 format) {
    switch (format) {
        case WPAD_FMT_FREESTYLE:
        case WPAD_FMT_FREESTYLE_ACC:
        case WPAD_FMT_FREESTYLE_ACC_DPD:
            return sizeof(WPADFSStatus);
        case WPAD_FMT_CLASSIC:
        case WPAD_FMT_CLASSIC_ACC:
        case WPAD_FMT_CLASSIC_ACC_DPD:
        case WPAD_FMT_GUITAR:
        case WPAD_FMT_DRUM:
            return sizeof(WPADCLStatus);
        case WPAD_FMT_TRAIN:
            return sizeof(WPADTRStatus);
        case WPAD_FMT_BALANCE_CHECKER:
            return sizeof(WPADBLStatus);
        case WPAD_FMT_VSM:
        case WPAD_FMT_VSM_EXTENDED:
            return sizeof(WPADVSStatus);
        case WPAD_FMT_CORE_ACC_DPD_FULL:
            return sizeof(WPADStatusEx);
        default:
            return sizeof(WPADStatus);
    }
}

void WPADRead(s32 chan, void* status) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    u8 index = wpd->rxIndex != 0 ? 0 : 1;
    WPADStatus* source = (WPADStatus*)wpd->rxBuffers[index];
    u32 size = GetStatusSize(wpd->dataFormat);

    if (source->err != WPAD_ERR_NONE) {
        size = sizeof(WPADStatus);
    }

    memcpy(status, source, size);
    OSRestoreInterrupts(enabled);
}

void WPADSetAutoSamplingBuf(s32 chan, void* buffer, u32 length) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    s8 err = wpd->status == WPAD_ERR_NO_CONTROLLER ? WPAD_ERR_NO_CONTROLLER : WPAD_ERR_INVALID;
    u32 size = GetStatusSize(wpd->dataFormat);
    int i;

    if (buffer) {
        memset(buffer, 0, size * length);

        for (i = 0; i < length; i++) {
            ((WPADStatus*)((u32)buffer + i * size))->err = err;
        }

        wpd->samplingIndex = -1;
        wpd->samplingLength = length;
    }

    wpd->samplingBuffer = buffer;
    OSRestoreInterrupts(enabled);
}

// Opposite directions cannot be pressed together
void WPADiExcludeButton(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    u8 index = wpd->rxIndex != 0 ? 0 : 1;
    void* data = wpd->rxBuffers[index];
    WPADStatus* status = data;
    WPADCLStatus* classic;
    WPADTRStatus* train;

    if ((status->button & HORIZONTAL) == HORIZONTAL) {
        status->button &= ~WPAD_BUTTON_RIGHT;
    }

    if ((status->button & VERTICAL) == VERTICAL) {
        status->button &= ~WPAD_BUTTON_DOWN;
    }

    if (wpd->dataFormat == WPAD_FMT_CLASSIC || wpd->dataFormat == WPAD_FMT_CLASSIC_ACC ||
        wpd->dataFormat == WPAD_FMT_CLASSIC_ACC_DPD || wpd->dataFormat == WPAD_FMT_GUITAR ||
        wpd->dataFormat == WPAD_FMT_DRUM) {
        classic = data;

        if ((classic->clButton & CL_HORIZONTAL) == CL_HORIZONTAL) {
            classic->clButton &= ~WPAD_CL_BUTTON_RIGHT;
        }

        if ((classic->clButton & CL_VERTICAL) == CL_VERTICAL) {
            classic->clButton &= ~WPAD_CL_BUTTON_DOWN;
        }
    }

    if (wpd->dataFormat == WPAD_FMT_TRAIN) {
        train = data;

        if ((train->trButton & CL_HORIZONTAL) == CL_HORIZONTAL) {
            train->trButton &= ~WPAD_CL_BUTTON_RIGHT;
        }

        if ((train->trButton & CL_VERTICAL) == CL_VERTICAL) {
            train->trButton &= ~WPAD_CL_BUTTON_DOWN;
        }
    }

    OSRestoreInterrupts(enabled);
}

// Hands the new status to the sampling buffer and callback of the game
void WPADiCopyOut(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    u32 size;
    u8 index = wpd->rxIndex != 0 ? 0 : 1;
    WPADStatus* status = (WPADStatus*)wpd->rxBuffers[index];
    WPADStatus* dest;

    size = GetStatusSize(wpd->dataFormat);

    if (wpd->samplingBuffer) {
        wpd->samplingIndex++;
        if (wpd->samplingIndex >= wpd->samplingLength) {
            wpd->samplingIndex = 0;
        }

        dest = (WPADStatus*)((u8*)wpd->samplingBuffer + wpd->samplingIndex * size);

        if (status->err != WPAD_ERR_NONE) {
            size = sizeof(WPADStatus);
        }

        memcpy(dest, status, size);
    }

    if (wpd->samplingCallback) {
        wpd->samplingCallback(chan);
    }

    wpd->packetCount++;
    OSRestoreInterrupts(enabled);
}

BOOL WPADIsSpeakerEnabled(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    BOOL speaker = wpd->info.speaker;

    OSRestoreInterrupts(enabled);
    return speaker;
}

s32 WPADControlSpeaker(s32 chan, u32 command, WPADCallback callback) {
    // Format, sample rate, volume and two unknown bytes
    u8 config[7] = {0x00, 0x00, 0xD0, 0x07, 0x40, 0x0C, 0x0E};
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    BOOL speaker = wpd->info.speaker;
    BOOL setup;
    s32 status = wpd->status;

    setup = wpd->setup;
    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        goto end;
    }

    if (!setup) {
        status = WPAD_ERR_BUSY;
        goto end;
    }

    if (command == WPAD_SPEAKER_OFF) {
        if (!speaker) {
            status = WPAD_ERR_NONE;
            goto end;
        }

        enabled = OSDisableInterrupts();

        if (WPADiIsAvailableCmdQueue(&wpd->queue, 5)) {
            WPADiSendMuteSpeaker(&wpd->queue, TRUE, NULL);
            WPADiSendWriteDataCmd(&wpd->queue, 0x01, SPEAKER_CONFIG, NULL);
            WPADiSendWriteDataCmd(&wpd->queue, 0x00, SPEAKER_POWER, NULL);
            WPADiSendEnableSpeaker(&wpd->queue, FALSE, NULL);
            WPADiSendGetContStat(&wpd->queue, NULL, callback);
            OSRestoreInterrupts(enabled);
            return WPAD_ERR_NONE;
        }

        status = WPAD_ERR_BUSY;
        OSRestoreInterrupts(enabled);
    } else {
        switch (command) {
            case WPAD_SPEAKER_ON:
            case WPAD_SPEAKER_REINIT:
                enabled = OSDisableInterrupts();

                if (WPADiIsAvailableCmdQueue(&wpd->queue, 7)) {
                    WPADiSendEnableSpeaker(&wpd->queue, TRUE, NULL);
                    WPADiSendMuteSpeaker(&wpd->queue, TRUE, NULL);
                    WPADiSendWriteDataCmd(&wpd->queue, 0x01, SPEAKER_POWER, NULL);
                    WPADiSendWriteDataCmd(&wpd->queue, 0x80, SPEAKER_CONFIG, NULL);
                    config[4] = sSpeakerVolume;
                    WPADiSendWriteData(&wpd->queue, config, sizeof(config), SPEAKER_CONFIG, NULL);
                    WPADiSendMuteSpeaker(&wpd->queue, FALSE, NULL);
                    WPADiSendGetContStat(&wpd->queue, NULL, callback);
                    OSRestoreInterrupts(enabled);
                    return WPAD_ERR_NONE;
                }

                status = WPAD_ERR_BUSY;
                OSRestoreInterrupts(enabled);
                break;
            case WPAD_SPEAKER_MUTE:
                if (!WPADiSendMuteSpeaker(&wpd->queue, TRUE, callback)) {
                    status = WPAD_ERR_BUSY;
                    goto end;
                }
                return WPAD_ERR_NONE;
            case WPAD_SPEAKER_UNMUTE:
                if (!WPADiSendMuteSpeaker(&wpd->queue, FALSE, callback)) {
                    status = WPAD_ERR_BUSY;
                    goto end;
                }
                return WPAD_ERR_NONE;
            case WPAD_SPEAKER_PLAY:
                if (!WPADiSendWriteDataCmd(&wpd->queue, 0x01, SPEAKER_PLAY, callback)) {
                    status = WPAD_ERR_BUSY;
                    goto end;
                }
                return WPAD_ERR_NONE;
        }
    }

end:
    if (callback) {
        callback(chan, status);
    }

    return status;
}

u8 WPADGetSpeakerVolume(void) {
    BOOL enabled = OSDisableInterrupts();
    u8 volume = sSpeakerVolume;

    OSRestoreInterrupts(enabled);
    return volume;
}

void WPADSetSpeakerVolume(u8 volume) {
    BOOL enabled = OSDisableInterrupts();

    sSpeakerVolume = ClampSpeakerVolume(volume);
    OSRestoreInterrupts(enabled);
}

static BOOL IsStreamBusy(s32 chan) {
    BOOL enabled;
    WPADControlBlock* wpd = _wpdcb[chan];
    u8 stopped;
    u8 devType;
    u8 usedBuffers;
    u16 queuedSize;
    u16 notAckedSize;
    u8 frames;
    s8 queueLength;
    u8 links;

    enabled = OSDisableInterrupts();
    stopped = wpd->streamStopped;
    devType = wpd->devType;
    usedBuffers = WUDGetBufferStatus();
    queueLength = GetQueueLength(&wpd->queue);
    queuedSize = GetQueuedSize(chan);
    notAckedSize = GetNotAckedSize(chan);
    frames = wpd->streamFrames;
    links = _WUDGetLinkNumber();
    OSRestoreInterrupts(enabled);

    if (stopped || notAckedSize > 3 || usedBuffers == 10 || usedBuffers >= links * 2 + 2 ||
        devType == WPAD_DEV_INITIALIZING || queueLength >= WPAD_COMMANDS - 3 || frames >= 1) {
        return TRUE;
    }

    return FALSE;
}

BOOL WPADCanSendStreamData(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    BOOL setup;
    s32 status = wpd->status;

    setup = wpd->setup;
    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER || !setup || IsStreamBusy(chan)) {
        return FALSE;
    }

    return TRUE;
}

s32 WPADSendStreamData(s32 chan, void* data, u16 length) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    BOOL setup;
    s32 status = wpd->status;

    setup = wpd->setup;
    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        return WPAD_ERR_NO_CONTROLLER;
    }

    if (!setup) {
        return WPAD_ERR_BUSY;
    }

    if (IsStreamBusy(chan)) {
        return WPAD_ERR_BUSY;
    }

    if (!WPADiSendStreamData(&wpd->queue, data, length)) {
        return WPAD_ERR_BUSY;
    }

    enabled = OSDisableInterrupts();
    wpd->streamFrames++;
    OSRestoreInterrupts(enabled);
    return WPAD_ERR_NONE;
}

u8 WPADGetDpdSensitivity(void) {
    BOOL enabled = OSDisableInterrupts();
    u8 sensitivity = sDpdSensitivity;

    OSRestoreInterrupts(enabled);
    return sensitivity;
}

BOOL WPADIsDpdEnabled(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    BOOL dpd = wpd->info.dpd;

    OSRestoreInterrupts(enabled);
    return dpd;
}

u32 WPADGetDpdFormat(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    u8 format;

    if (wpd->info.dpd) {
        format = wpd->dpdFormat;
    } else {
        format = WPAD_DPD_DISABLE;
    }

    OSRestoreInterrupts(enabled);
    return format;
}

static void DpdCallback(s32 chan, s32 result) {
    WPADControlBlock* wpd = _wpdcb[chan];

    wpd->dpdFormat = wpd->dpdRequest;
    wpd->dpdBusy = FALSE;
    wpd->info.dpd = wpd->dpdRequest != WPAD_DPD_DISABLE ? TRUE : FALSE;
}

s32 WPADControlDpd(s32 chan, u32 command, WPADCallback callback) {
    // Camera settings of each sensitivity level
    static const u8 settings1[MAX_DPD_SENSITIVITY][9] = {
        {0x02, 0x00, 0x00, 0x71, 0x01, 0x00, 0x64, 0x00, 0xFE},
        {0x02, 0x00, 0x00, 0x71, 0x01, 0x00, 0x96, 0x00, 0xB4},
        {0x02, 0x00, 0x00, 0x71, 0x01, 0x00, 0xAA, 0x00, 0x64},
        {0x02, 0x00, 0x00, 0x71, 0x01, 0x00, 0xC8, 0x00, 0x36},
        {0x07, 0x00, 0x00, 0x71, 0x01, 0x00, 0x72, 0x00, 0x20},
    };
    static const u8 settings2[MAX_DPD_SENSITIVITY][2] = {
        {0xFD, 0x05}, {0xB3, 0x04}, {0x63, 0x03}, {0x35, 0x03}, {0x1F, 0x03},
    };

    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    BOOL dpd = wpd->info.dpd;
    BOOL setup;
    u8 request = wpd->dpdRequest;
    s32 status = wpd->status;

    setup = wpd->setup;
    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        goto end;
    }

    if (!setup) {
        status = WPAD_ERR_BUSY;
        goto end;
    }

    if (command == WPAD_DPD_DISABLE) {
        if (!dpd) {
            status = WPAD_ERR_NONE;
            goto end;
        }

        enabled = OSDisableInterrupts();

        if (WPADiIsAvailableCmdQueue(&wpd->queue, 3)) {
            wpd->dpdRequest = command;
            WPADiSendEnableDPD(&wpd->queue, FALSE, NULL);
            WPADiSendDPDCSB(&wpd->queue, FALSE, DpdCallback);
            WPADiSendGetContStat(&wpd->queue, NULL, callback);
            OSRestoreInterrupts(enabled);
            return WPAD_ERR_NONE;
        }

        status = WPAD_ERR_BUSY;
        OSRestoreInterrupts(enabled);
    } else {
        if (command == request) {
            goto end;
        }

        enabled = OSDisableInterrupts();

        if (WPADiIsAvailableCmdQueue(&wpd->queue, 8)) {
            wpd->dpdRequest = command;
            wpd->dpdBusy = TRUE;
            WPADiSendEnableDPD(&wpd->queue, TRUE, NULL);
            WPADiSendDPDCSB(&wpd->queue, TRUE, NULL);
            WPADiSendWriteDataCmd(&wpd->queue, 0x01, DPD_CONTROL, NULL);
            WPADiSendWriteData(&wpd->queue, (void*)settings1[sDpdSensitivity - 1], sizeof(settings1[0]),
                               DPD_SENSITIVITY1, NULL);
            WPADiSendWriteData(&wpd->queue, (void*)settings2[sDpdSensitivity - 1], sizeof(settings2[0]),
                               DPD_SENSITIVITY2, NULL);
            WPADiSendWriteDataCmd(&wpd->queue, command, DPD_MODE, NULL);
            WPADiSendWriteDataCmd(&wpd->queue, 0x08, DPD_CONTROL, DpdCallback);
            WPADiSendGetContStat(&wpd->queue, NULL, callback);
            OSRestoreInterrupts(enabled);
            return WPAD_ERR_NONE;
        }

        status = WPAD_ERR_BUSY;
        OSRestoreInterrupts(enabled);
    }

end:
    if (callback) {
        callback(chan, status);
    }

    return status;
}

s32 WPADControlBLC(s32 chan, u8 command, WPADCallback callback) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    s32 status = wpd->status;
    BOOL setup = wpd->setup;
    u8 data[7];

    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        goto end;
    }

    if (!setup || !WUDIsLinkedWBC()) {
        status = WPAD_ERR_BUSY;
        goto end;
    }

    data[0] = data[1] = data[2] = 0xAA;
    data[3] = 0x55;
    data[4] = data[5] = data[6] = command;

    enabled = OSDisableInterrupts();

    switch (command) {
        case WPAD_BLC_ENABLE:
            if (WPADiIsAvailableCmdQueue(&wpd->queue, 4)) {
                WPADWriteExtReg(chan, data, sizeof(data), BOARD_POWER_OFFSET, NULL);
                WPADWriteExtReg(chan, data, 1, BOARD_POWER_OFFSET, NULL);
                WPADWriteExtReg(chan, data, 1, BOARD_POWER_OFFSET, NULL);
                WPADWriteExtReg(chan, data, 1, BOARD_POWER_OFFSET, callback);
                OSRestoreInterrupts(enabled);
                return WPAD_ERR_NONE;
            }

            status = WPAD_ERR_BUSY;
            break;
        case WPAD_BLC_UPDATE:
            status = WPADWriteExtReg(chan, data, sizeof(data), BOARD_POWER_OFFSET, callback);
            if (status == WPAD_ERR_NONE) {
                OSRestoreInterrupts(enabled);
                return WPAD_ERR_NONE;
            }
            break;
        case WPAD_BLC_DISABLE:
            status = WPADWriteExtReg(chan, data, 1, BOARD_POWER_OFFSET, callback);
            if (status == WPAD_ERR_NONE) {
                OSRestoreInterrupts(enabled);
                return WPAD_ERR_NONE;
            }
            break;
        default:
            status = WPAD_ERR_BUSY;
            break;
    }

    OSRestoreInterrupts(enabled);

end:
    if (callback) {
        callback(chan, status);
    }

    return status;
}

BOOL WPADiSendSetPort(WPADCommandQueue* queue, u8 pattern, WPADCallback callback) {
    WPADCommand command;

    command.report = REPORT_LEDS;
    command.length = 1;
    command.data[0] = pattern << 4;
    command.callback = callback;
    return PushCommand(queue, command);
}

BOOL WPADiSendSetReportType(WPADCommandQueue* queue, u32 format, BOOL continuous, WPADCallback callback) {
    WPADCommand command;

    command.report = REPORT_DATA_FORMAT;
    command.length = 2;
    command.data[0] = continuous ? 0 : OUTPUT_ENABLE;
    command.callback = callback;

    switch (format) {
        case WPAD_FMT_CORE:
            command.data[1] = INPUT_BUTTONS;
            break;
        case WPAD_FMT_CORE_ACC:
            command.data[1] = INPUT_BUTTONS_ACC;
            break;
        case WPAD_FMT_CORE_ACC_DPD:
            command.data[1] = INPUT_BUTTONS_ACC_DPD;
            break;
        case WPAD_FMT_FREESTYLE:
            command.data[1] = INPUT_BUTTONS_EXT8;
            break;
        case WPAD_FMT_FREESTYLE_ACC:
            command.data[1] = INPUT_BUTTONS_ACC_EXT16;
            break;
        case WPAD_FMT_FREESTYLE_ACC_DPD:
            command.data[1] = INPUT_BUTTONS_ACC_DPD_EXT6;
            break;
        case WPAD_FMT_CLASSIC:
            command.data[1] = INPUT_BUTTONS_EXT8;
            break;
        case WPAD_FMT_CLASSIC_ACC:
            command.data[1] = INPUT_BUTTONS_ACC_EXT16;
            break;
        case WPAD_FMT_CLASSIC_ACC_DPD:
            command.data[1] = INPUT_BUTTONS_ACC_DPD_EXT6;
            break;
        case WPAD_FMT_CORE_ACC_DPD_FULL:
            command.data[1] = INPUT_INTERLEAVED;
            break;
        case WPAD_FMT_TRAIN:
            command.data[1] = INPUT_BUTTONS_EXT8;
            break;
        case WPAD_FMT_GUITAR:
            command.data[1] = INPUT_BUTTONS_ACC_DPD_EXT6;
            break;
        case WPAD_FMT_DRUM:
            command.data[1] = INPUT_BUTTONS_ACC_DPD_EXT6;
            break;
        case WPAD_FMT_BALANCE_CHECKER:
            command.data[1] = INPUT_BUTTONS_EXT19;
            break;
        case WPAD_FMT_VSM:
            command.data[1] = INPUT_BUTTONS_ACC_EXT16;
            break;
        case WPAD_FMT_VSM_EXTENDED:
            command.data[1] = INPUT_EXT21;
            break;
    }

    return PushCommand(queue, command);
}

BOOL WPADiSendStreamData(WPADCommandQueue* queue, void* data, u16 length) {
    WPADCommand command;
    u8 header = length << 3;

    command.report = REPORT_SPEAKER_DATA;
    command.length = LONG_REPORT_LENGTH;
    command.data[0] = header;
    command.callback = NULL;
    memcpy(&command.data[1], data, length);
    return PushCommand(queue, command);
}

#define SEND_SWITCH(id, enable) \
    WPADCommand command; \
    command.report = (id); \
    command.length = 1; \
    command.data[0] = (enable) ? OUTPUT_ENABLE : 0; \
    command.callback = callback; \
    return PushCommand(queue, command)

BOOL WPADiSendMuteSpeaker(WPADCommandQueue* queue, BOOL mute, WPADCallback callback) {
    SEND_SWITCH(REPORT_SPEAKER_MUTE, mute);
}

BOOL WPADiSendDPDCSB(WPADCommandQueue* queue, BOOL enable, WPADCallback callback) {
    SEND_SWITCH(REPORT_POINTER_ENABLE, enable);
}

BOOL WPADiSendEnableDPD(WPADCommandQueue* queue, BOOL enable, WPADCallback callback) {
    SEND_SWITCH(REPORT_POINTER_CLOCK, enable);
}

BOOL WPADiSendEnableSpeaker(WPADCommandQueue* queue, BOOL enable, WPADCallback callback) {
    SEND_SWITCH(REPORT_SPEAKER, enable);
}

BOOL WPADiSendGetContStat(WPADCommandQueue* queue, WPADInfo* info, WPADCallback callback) {
    WPADCommand command;

    command.report = REPORT_GET_STATUS;
    command.length = 1;
    command.data[0] = 0;
    command.callback = callback;
    command.info = info;
    return PushCommand(queue, command);
}

BOOL WPADiSendWriteDataCmd(WPADCommandQueue* queue, u8 value, u32 address, WPADCallback callback) {
    return WPADiSendWriteData(queue, &value, sizeof(value), address, callback);
}

BOOL WPADiSendWriteData(WPADCommandQueue* queue, void* data, u16 length, u32 address, WPADCallback callback) {
    WPADCommand command;
    u8 size = length & WRITE_LENGTH_MASK;

    command.report = REPORT_WRITE;
    command.length = LONG_REPORT_LENGTH;
    command.callback = callback;
    memcpy(&command.data[0], &address, sizeof(address));
    memcpy(&command.data[4], &size, sizeof(size));
    memcpy(&command.data[5], data, length);
    return PushCommand(queue, command);
}

BOOL WPADiSendReadData(WPADCommandQueue* queue, void* data, u16 length, u32 address, WPADCallback callback) {
    WPADCommand command;

    command.report = REPORT_READ;
    command.length = 6;
    command.callback = callback;
    memcpy(&command.data[0], &address, sizeof(address));
    memcpy(&command.data[4], &length, sizeof(length));
    command.readBuffer = data;
    command.readLength = length;
    command.readAddress = address;
    return PushCommand(queue, command);
}

BOOL WPADiIsAvailableCmdQueue(WPADCommandQueue* queue, s8 count) {
    s8 length = GetQueueLength(queue);

    if ((u32)(length + count) <= queue->capacity - 1) {
        return TRUE;
    }

    return FALSE;
}

static s8 GetQueueLength(WPADCommandQueue* queue) {
    BOOL enabled = OSDisableInterrupts();
    s8 length = queue->tail - queue->head;

    if (length < 0) {
        length += queue->capacity;
    }

    OSRestoreInterrupts(enabled);
    return length;
}

void WPADiClearQueue(WPADCommandQueue* queue) {
    BOOL enabled = OSDisableInterrupts();

    queue->head = 0;
    queue->tail = 0;
    memset(queue->commands, 0, sizeof(WPADCommand) * queue->capacity);
    OSRestoreInterrupts(enabled);
}

static BOOL PushCommand(WPADCommandQueue* queue, WPADCommand command) {
    BOOL enabled = OSDisableInterrupts();

    if (queue->capacity - 1 == GetQueueLength(queue)) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    memset(&queue->commands[queue->tail], 0, sizeof(WPADCommand));
    memcpy(&queue->commands[queue->tail], &command, sizeof(WPADCommand));
    queue->tail = (u32)queue->tail == queue->capacity - 1 ? 0 : queue->tail + 1;
    OSRestoreInterrupts(enabled);
    return TRUE;
}

static BOOL PeekCommand(WPADCommandQueue* queue, WPADCommand* command) {
    BOOL enabled;

    if (GetQueueLength(queue) == 0) {
        return FALSE;
    }

    enabled = OSDisableInterrupts();
    memcpy(command, &queue->commands[queue->head], sizeof(WPADCommand));
    OSRestoreInterrupts(enabled);
    return TRUE;
}

static BOOL PopCommand(WPADCommandQueue* queue) {
    BOOL enabled = OSDisableInterrupts();

    if (GetQueueLength(queue) == 0) {
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    memset(&queue->commands[queue->head], 0, sizeof(WPADCommand));
    queue->head = (u32)queue->head == queue->capacity - 1 ? 0 : queue->head + 1;
    OSRestoreInterrupts(enabled);
    return TRUE;
}

static BOOL SetSensorBarPower(BOOL enable) {
    BOOL enabled = OSDisableInterrupts();
    u32 old = SENSOR_BAR_REG;

    if (enable) {
        SENSOR_BAR_REG = old | SENSOR_BAR_POWER;
    } else {
        SENSOR_BAR_REG = old & ~SENSOR_BAR_POWER;
    }

    OSRestoreInterrupts(enabled);
    return (old & SENSOR_BAR_POWER) ? TRUE : FALSE;
}

static void ResetScreenSaver(BOOL active) {
    if (active) {
        __VIResetRFIdle();
    }
}

static u8 ReadDpdSensitivity(void) {
    u32 sensitivity = (u8)SCGetBtDpdSensibility();

    if (sensitivity < MIN_DPD_SENSITIVITY) {
        sensitivity = MIN_DPD_SENSITIVITY;
    }

    if (sensitivity > MAX_DPD_SENSITIVITY) {
        sensitivity = MAX_DPD_SENSITIVITY;
    }

    return sensitivity;
}

static u8 ReadSensorBarPosition(void) {
    return SCGetWpadSensorBarPosition() == WPAD_SENSOR_BAR_POS_TOP ? WPAD_SENSOR_BAR_POS_TOP
                                                                   : WPAD_SENSOR_BAR_POS_BOTTOM;
}

static u32 ReadMotorMode(void) {
    return SCGetWpadMotorMode() == 1 ? TRUE : FALSE;
}

static u8 ClampSpeakerVolume(u8 volume) {
    u8 result = volume;

    if (volume <= 0) {
        result = 0;
    }

    if (volume >= MAX_SPEAKER_VOLUME) {
        result = MAX_SPEAKER_VOLUME;
    }

    return result;
}

static u8 ReadSpeakerVolume(void) {
    u8 volume = SCGetWpadSpeakerVolume();

    volume = ClampSpeakerVolume(volume);
    return volume;
}

static u16 GetQueuedSize(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    s32 status = wpd->status;
    s8 handle = wpd->handle;

    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        return 0;
    }

    return _WUDGetQueuedSize(handle);
}

static u16 GetNotAckedSize(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();
    s32 status = wpd->status;
    s8 handle = wpd->handle;

    OSRestoreInterrupts(enabled);

    if (status == WPAD_ERR_NO_CONTROLLER) {
        return 0;
    }

    return _WUDGetNotAckedSize(handle);
}

void WPADRecalibrate(s32 chan) {
    WPADControlBlock* wpd = _wpdcb[chan];
    BOOL enabled = OSDisableInterrupts();

    wpd->stickOriginSet = FALSE;
    wpd->recalibrationCount = 0;
    OSRestoreInterrupts(enabled);
}

BOOL WPADIsUsedCallbackByKPAD(void) {
    return sUsedByKPAD;
}

void WPADSetCallbackByKPAD(BOOL used) {
    sUsedByKPAD = used;
}

u8 WPADiGetGameType(void) {
    return sGameType;
}

const char* WPADiGetGameCode(void) {
    return sGameCode;
}
