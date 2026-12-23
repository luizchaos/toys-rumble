#ifndef REVOLUTION_WPAD_H
#define REVOLUTION_WPAD_H

#include "revolution/os/OSTime.h"
#include "revolution/sc.h"
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// Wii Remotes and their extensions. A channel is one of the four player numbers

#define WPAD_MAX_CONTROLLERS 4

#define WPAD_CHAN0 0
#define WPAD_CHAN1 1
#define WPAD_CHAN2 2
#define WPAD_CHAN3 3
#define WPAD_CHAN_INVALID -1

// Results
#define WPAD_ERR_NONE 0
#define WPAD_ERR_NO_CONTROLLER -1
#define WPAD_ERR_BUSY -2
#define WPAD_ERR_TRANSFER -3
#define WPAD_ERR_INVALID -4
#define WPAD_ERR_NOPERM -5
#define WPAD_ERR_BROKEN -6
#define WPAD_ERR_CORRUPTED -7

// Library status
#define WPAD_STATE_DISABLED 0
#define WPAD_STATE_ENABLING 1
#define WPAD_STATE_ENABLED 2
#define WPAD_STATE_SETUP 3
#define WPAD_STATE_DISABLING 4

// Device types
#define WPAD_DEV_CORE 0
#define WPAD_DEV_FREESTYLE 1
#define WPAD_DEV_CLASSIC 2
#define WPAD_DEV_BALANCE_CHECKER 3
#define WPAD_DEV_VSM 4
#define WPAD_DEV_TRAIN 16
#define WPAD_DEV_GUITAR 17
#define WPAD_DEV_DRUM 18
#define WPAD_DEV_FUTURE 251
#define WPAD_DEV_NOT_SUPPORTED 252
#define WPAD_DEV_NOT_FOUND 253
#define WPAD_DEV_INITIALIZING 255

// Report formats of the classic controller
#define WPAD_DEV_MODE_NORMAL 0
#define WPAD_DEV_MODE_CLASSIC_REDUCED 1
#define WPAD_DEV_MODE_CLASSIC_EXTENDED 2
#define WPAD_DEV_MODE_CLASSIC_STANDARD 3

// Data formats
#define WPAD_FMT_CORE 0
#define WPAD_FMT_CORE_ACC 1
#define WPAD_FMT_CORE_ACC_DPD 2
#define WPAD_FMT_FREESTYLE 3
#define WPAD_FMT_FREESTYLE_ACC 4
#define WPAD_FMT_FREESTYLE_ACC_DPD 5
#define WPAD_FMT_CLASSIC 6
#define WPAD_FMT_CLASSIC_ACC 7
#define WPAD_FMT_CLASSIC_ACC_DPD 8
#define WPAD_FMT_CORE_ACC_DPD_FULL 9
#define WPAD_FMT_TRAIN 10
#define WPAD_FMT_GUITAR 11
#define WPAD_FMT_BALANCE_CHECKER 12
#define WPAD_FMT_VSM 13
#define WPAD_FMT_VSM_EXTENDED 14
#define WPAD_FMT_DRUM 15

#define WPAD_BUTTON_LEFT 0x0001
#define WPAD_BUTTON_RIGHT 0x0002
#define WPAD_BUTTON_DOWN 0x0004
#define WPAD_BUTTON_UP 0x0008
#define WPAD_BUTTON_PLUS 0x0010
#define WPAD_BUTTON_2 0x0100
#define WPAD_BUTTON_1 0x0200
#define WPAD_BUTTON_B 0x0400
#define WPAD_BUTTON_A 0x0800
#define WPAD_BUTTON_MINUS 0x1000
#define WPAD_BUTTON_Z 0x2000
#define WPAD_BUTTON_C 0x4000
#define WPAD_BUTTON_HOME 0x8000

#define WPAD_CL_BUTTON_UP 0x0001
#define WPAD_CL_BUTTON_LEFT 0x0002
#define WPAD_CL_TRIGGER_ZR 0x0004
#define WPAD_CL_BUTTON_X 0x0008
#define WPAD_CL_BUTTON_A 0x0010
#define WPAD_CL_BUTTON_Y 0x0020
#define WPAD_CL_BUTTON_B 0x0040
#define WPAD_CL_TRIGGER_ZL 0x0080
#define WPAD_CL_TRIGGER_R 0x0200
#define WPAD_CL_BUTTON_PLUS 0x0400
#define WPAD_CL_BUTTON_HOME 0x0800
#define WPAD_CL_BUTTON_MINUS 0x1000
#define WPAD_CL_TRIGGER_L 0x2000
#define WPAD_CL_BUTTON_DOWN 0x4000
#define WPAD_CL_BUTTON_RIGHT 0x8000

#define WPAD_MOTOR_STOP 0
#define WPAD_MOTOR_RUMBLE 1

// Speaker commands
#define WPAD_SPEAKER_OFF 0
#define WPAD_SPEAKER_ON 1
#define WPAD_SPEAKER_MUTE 2
#define WPAD_SPEAKER_UNMUTE 3
#define WPAD_SPEAKER_PLAY 4
#define WPAD_SPEAKER_REINIT 5

// Pointer formats
#define WPAD_DPD_DISABLE 0
#define WPAD_DPD_BASIC 1
#define WPAD_DPD_STANDARD 3
#define WPAD_DPD_FULL 5

#define WPAD_DPD_MAX_OBJECTS 4
#define WPAD_DPD_WIDTH 1024
#define WPAD_DPD_HEIGHT 768

#define WPAD_BATTERY_LEVEL_CRITICAL 0
#define WPAD_BATTERY_LEVEL_LOW 1
#define WPAD_BATTERY_LEVEL_MEDIUM 2
#define WPAD_BATTERY_LEVEL_HIGH 3
#define WPAD_BATTERY_LEVEL_MAX 4

#define WPAD_SENSOR_BAR_POS_BOTTOM 0
#define WPAD_SENSOR_BAR_POS_TOP 1

// Balance board commands
#define WPAD_BLC_DISABLE 0x00
#define WPAD_BLC_UPDATE 0x55
#define WPAD_BLC_ENABLE 0xAA

typedef void (*WPADCallback)(s32 chan, s32 result);
typedef void (*WPADConnectCallback)(s32 chan, s32 result);
typedef void (*WPADExtensionCallback)(s32 chan, s32 type);
typedef void (*WPADSamplingCallback)(s32 chan);
typedef void (*WPADSyncDeviceCallback)(s32 result, s32 count);
typedef void* (*WPADAlloc)(u32 size);
typedef u8 (*WPADFree)(void* block);

// An infrared spot
typedef struct DPDObject {
    s16 x;
    s16 y;
    u16 size;
    u8 traceId;
} DPDObject;

typedef struct DPDObjectEx {
    s16 rangeX1;
    s16 rangeY1;
    s16 rangeX2;
    s16 rangeY2;
    u16 pixel;
    s8 radius;
} DPDObjectEx;

typedef struct WPADAcc {
    s16 x;
    s16 y;
    s16 z;
} WPADAcc;

typedef struct WPADInfo {
    BOOL dpd;
    BOOL speaker;
    BOOL attach;
    BOOL lowBat;
    BOOL nearEmpty;
    u8 battery;
    u8 led;
    u8 protocol;
    u8 firmware;
} WPADInfo;

// Every status starts like the one of a remote without extension
#define WPAD_STATUS_BASE \
    u16 button; \
    s16 accX; \
    s16 accY; \
    s16 accZ; \
    DPDObject obj[WPAD_DPD_MAX_OBJECTS]; \
    u8 dev; \
    s8 err

typedef struct WPADStatus {
    WPAD_STATUS_BASE;
} WPADStatus;

typedef struct WPADStatusEx {
    WPAD_STATUS_BASE;
    DPDObjectEx exp[WPAD_DPD_MAX_OBJECTS];
} WPADStatusEx;

typedef struct WPADFSStatus {
    WPAD_STATUS_BASE;
    s16 fsAccX;
    s16 fsAccY;
    s16 fsAccZ;
    s8 fsStickX;
    s8 fsStickY;
} WPADFSStatus;

typedef struct WPADCLStatus {
    WPAD_STATUS_BASE;
    u16 clButton;
    s16 clLStickX;
    s16 clLStickY;
    s16 clRStickX;
    s16 clRStickY;
    u8 clTriggerL;
    u8 clTriggerR;
} WPADCLStatus;

typedef struct WPADTRStatus {
    WPAD_STATUS_BASE;
    u16 trButton;
    u8 brake;
    u8 mascon;
} WPADTRStatus;

typedef struct WPADBLStatus {
    WPAD_STATUS_BASE;
    u16 press[4];
    s8 temp;
    u8 battery;
} WPADBLStatus;

typedef struct WPADVSStatus {
    WPAD_STATUS_BASE;
    u16 samples[5];
    u8 sampleCount;
    u16 lastSamples[5];
    u8 lastSampleCount;
    u16 baseline;
    u16 level;
    u8 state;
    u8 extra[3];
} WPADVSStatus;

void WPADInit(void);
s32 WPADGetStatus(void);
void WPADRegisterAllocator(WPADAlloc alloc, WPADFree free);

BOOL WPADStartFastSimpleSync(void);
BOOL WPADStopSimpleSync(void);
BOOL WPADCancelSyncDevice(void);
WPADSyncDeviceCallback WPADSetSimpleSyncCallback(WPADSyncDeviceCallback callback);

s32 WPADProbe(s32 chan, u32* type);
void WPADDisconnect(s32 chan);
void WPADRead(s32 chan, void* status);
void WPADSetAutoSamplingBuf(s32 chan, void* buffer, u32 length);
u32 WPADGetDataFormat(s32 chan);
s32 WPADSetDataFormat(s32 chan, u32 format);
s32 WPADGetInfo(s32 chan, WPADInfo* info);
s32 WPADGetInfoAsync(s32 chan, WPADInfo* info, WPADCallback callback);
void WPADGetAddress(s32 chan, u8* address);
void WPADGetAccGravityUnit(s32 chan, u32 type, WPADAcc* acc);
u8 WPADGetRadioSensitivity(s32 chan);
u8 WPADGetSensorBarPosition(void);
void WPADRecalibrate(s32 chan);
BOOL WPADSaveConfig(SCFlushCallback callback);

WPADSamplingCallback WPADSetSamplingCallback(s32 chan, WPADSamplingCallback callback);
WPADConnectCallback WPADSetConnectCallback(s32 chan, WPADConnectCallback callback);
WPADExtensionCallback WPADSetExtensionCallback(s32 chan, WPADExtensionCallback callback);
BOOL WPADIsUsedCallbackByKPAD(void);
void WPADSetCallbackByKPAD(BOOL used);

void WPADControlMotor(s32 chan, u32 command);
void WPADEnableMotor(BOOL enable);
BOOL WPADIsMotorEnabled(void);
s32 WPADControlLed(s32 chan, u8 pattern, WPADCallback callback);

BOOL WPADIsSpeakerEnabled(s32 chan);
s32 WPADControlSpeaker(s32 chan, u32 command, WPADCallback callback);
u8 WPADGetSpeakerVolume(void);
void WPADSetSpeakerVolume(u8 volume);
BOOL WPADCanSendStreamData(s32 chan);
s32 WPADSendStreamData(s32 chan, void* data, u16 length);

u8 WPADGetDpdSensitivity(void);
BOOL WPADIsDpdEnabled(s32 chan);
u32 WPADGetDpdFormat(s32 chan);
s32 WPADControlDpd(s32 chan, u32 command, WPADCallback callback);
s32 WPADControlBLC(s32 chan, u8 command, WPADCallback callback);

s32 WPADReadMemoryAsync(s32 chan, void* data, u16 length, u32 address, WPADCallback callback);
s32 WPADWriteMemoryAsync(s32 chan, void* data, u16 length, u32 address, WPADCallback callback);
s32 WPADWriteExtReg(s32 chan, void* data, u16 length, u16 address, WPADCallback callback);
s32 WPADReadGameData(s32 chan, void* data, u16 length, u16 offset, WPADCallback callback);
s32 WPADWriteGameData(s32 chan, void* data, u16 length, u16 offset, WPADCallback callback);
s32 WPADGetGameTitleUtf16(s32 chan, u16** title);
void WPADSetGameTitleUtf16(const u16* title);

// Extensions that a game has to link
BOOL WPADIsEnabledVSM(void);
BOOL WPADIsEnabledTRN(void);
BOOL WPADIsEnabledGTR(void);
BOOL WPADIsEnabledDRM(void);

s32 WBCSetupCalibration(void);
s32 WBCGetCalibrationStatus(void);
s32 WBCGetBatteryLevel(u8 battery);
s32 WBCRead(WPADBLStatus* status, f64* weights, s32 count);
s32 WBCSetZEROPoint(f64* zeros, s32 count);
s32 WBCGetTGCWeight(f64 weight, f64* result, WPADBLStatus* status);

#ifdef __cplusplus
}
#endif

#endif
