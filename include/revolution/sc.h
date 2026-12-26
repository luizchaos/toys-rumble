#ifndef REVOLUTION_SC_H
#define REVOLUTION_SC_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SC_STATUS_OK 0
#define SC_STATUS_BUSY 1
#define SC_STATUS_ERROR 2
#define SC_STATUS_PARSE 3

#define SC_ASPECT_RATIO_4_3 0
#define SC_ASPECT_RATIO_16_9 1

#define SC_LANG_JAPANESE 0
#define SC_LANG_ENGLISH 1
#define SC_LANG_GERMAN 2
#define SC_LANG_FRENCH 3
#define SC_LANG_SPANISH 4
#define SC_LANG_ITALIAN 5
#define SC_LANG_DUTCH 6
#define SC_LANG_SIMPLIFIED_CHINESE 7
#define SC_LANG_TRADITIONAL_CHINESE 8
#define SC_LANG_KOREAN 9

#define SC_SOUND_MODE_MONO 0
#define SC_SOUND_MODE_STEREO 1
#define SC_SOUND_MODE_SURROUND 2

#define SC_AREA_JPN 0

#define SC_BT_ADDRESS_SIZE 6
#define SC_BT_NAME_SIZE 64
#define SC_BT_LINK_KEY_SIZE 16
#define SC_MAX_BT_DEVICES 16
#define SC_MAX_BT_COMPACT_DEVICES 6

// Settings kept in SYSCONF
typedef enum SCItemID {
    SC_ITEM_IPL_COUNTER_BIAS,
    SC_ITEM_IPL_ASPECT_RATIO,
    SC_ITEM_IPL_AUTORUN_MODE,
    SC_ITEM_IPL_CONFIG_DONE,
    SC_ITEM_IPL_CONFIG_DONE2,
    SC_ITEM_IPL_DISPLAY_OFFSET_H,
    SC_ITEM_IPL_EURGB60_MODE,
    SC_ITEM_IPL_EULA,
    SC_ITEM_IPL_FREE_CHANNEL_COUNT,
    SC_ITEM_IPL_IDLE_MODE,
    SC_ITEM_IPL_INSTALLED_CHANNEL_COUNT,
    SC_ITEM_IPL_LANGUAGE,
    SC_ITEM_IPL_OWNER_NICKNAME,
    SC_ITEM_IPL_PARENTAL_CONTROL,
    SC_ITEM_IPL_PROGRESSIVE_MODE,
    SC_ITEM_IPL_SCREEN_SAVER_MODE,
    SC_ITEM_IPL_SIMPLE_ADDRESS,
    SC_ITEM_IPL_SOUND_MODE,
    SC_ITEM_IPL_UPDATE_TYPE,
    SC_ITEM_NET_CONFIG,
    SC_ITEM_NET_CONTENT_RESTRICTION,
    SC_ITEM_NET_PROFILE,
    SC_ITEM_NET_WC_RESTRICTION,
    SC_ITEM_NET_WC_FLAGS,
    SC_ITEM_DEV_BOOT_MODE,
    SC_ITEM_DEV_VIDEO_MODE,
    SC_ITEM_DEV_COUNTRY_CODE,
    SC_ITEM_DEV_DRIVE_SAVING_MODE,
    SC_ITEM_BT_DEVICE_INFO,
    SC_ITEM_BT_COMPACT_DEVICE_INFO,
    SC_ITEM_BT_DPD_SENSIBILITY,
    SC_ITEM_BT_SPEAKER_VOLUME,
    SC_ITEM_BT_MOTOR_MODE,
    SC_ITEM_BT_SENSOR_BAR_POSITION,
    SC_ITEM_DVD_CONFIG,
    SC_ITEM_WWW_RESTRICTION,
    SC_ITEM_IPL_TITLE_ID,
    SC_ITEM_COUNT
} SCItemID;

typedef void (*SCFlushCallback)(u32 result);

typedef struct SCIdleModeInfo {
    u8 mode;
    u8 led;
} SCIdleModeInfo;

typedef struct SCBtDeviceInfo {
    u8 address[SC_BT_ADDRESS_SIZE];
    u8 name[SC_BT_NAME_SIZE];
} SCBtDeviceInfo;

typedef struct SCBtDeviceInfoArray {
    u8 count;
    SCBtDeviceInfo devices[SC_MAX_BT_DEVICES];
} SCBtDeviceInfoArray;

typedef struct SCBtCmpDevInfo {
    u8 address[SC_BT_ADDRESS_SIZE];
    u8 name[SC_BT_NAME_SIZE];
    u8 linkKey[SC_BT_LINK_KEY_SIZE];
} SCBtCmpDevInfo;

typedef struct SCBtCmpDevInfoArray {
    u8 count;
    SCBtCmpDevInfo devices[SC_MAX_BT_COMPACT_DEVICES];
} SCBtCmpDevInfoArray;

void SCInit(void);
u32 SCCheckStatus(void);
void SCFlushAsync(SCFlushCallback callback);

BOOL SCFindByteArrayItem(void* data, u32 size, SCItemID id);
BOOL SCReplaceByteArrayItem(const void* data, u32 size, SCItemID id);
BOOL SCFindU8Item(u8* data, SCItemID id);
BOOL SCFindS8Item(s8* data, SCItemID id);
BOOL SCFindU32Item(u32* data, SCItemID id);
BOOL SCReplaceU8Item(u8 data, SCItemID id);

u8 SCGetAspectRatio(void);
s8 SCGetDisplayOffsetH(void);
u8 SCGetEuRgb60Mode(void);
BOOL SCGetIdleMode(SCIdleModeInfo* info);
u8 SCGetLanguage(void);
u8 SCGetScreenSaverMode(void);
u8 SCGetSoundMode(void);
u32 SCGetCounterBias(void);
BOOL SCGetBtDeviceInfoArray(SCBtDeviceInfoArray* array);
BOOL SCSetBtDeviceInfoArray(const SCBtDeviceInfoArray* array);
BOOL SCGetBtCmpDevInfoArray(SCBtCmpDevInfoArray* array);
BOOL SCSetBtCmpDevInfoArray(const SCBtCmpDevInfoArray* array);
u32 SCGetBtDpdSensibility(void);
u8 SCGetWpadMotorMode(void);
BOOL SCSetWpadMotorMode(u8 mode);
u8 SCGetWpadSensorBarPosition(void);
u8 SCGetWpadSpeakerVolume(void);
BOOL SCSetWpadSpeakerVolume(u8 volume);

BOOL __SCF1(const char* keyword, char* buffer, u32 size);
s8 SCGetProductArea(void);
s8 SCGetProductGameRegion(void);

#ifdef __cplusplus
}
#endif

#endif
