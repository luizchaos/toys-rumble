#ifndef REVOLUTION_WPAD_WPADINTERNAL_H
#define REVOLUTION_WPAD_WPADINTERNAL_H

#include "revolution/os/OSThread.h"
#include "revolution/wpad.h"

#ifdef __cplusplus
extern "C" {
#endif

// Output reports of the remote
#define REPORT_RUMBLE 0x10
#define REPORT_LEDS 0x11
#define REPORT_DATA_FORMAT 0x12
#define REPORT_POINTER_CLOCK 0x13
#define REPORT_SPEAKER 0x14
#define REPORT_GET_STATUS 0x15
#define REPORT_WRITE 0x16
#define REPORT_READ 0x17
#define REPORT_SPEAKER_DATA 0x18
#define REPORT_SPEAKER_MUTE 0x19
#define REPORT_POINTER_ENABLE 0x1A

// Memory of the remote
#define MEMORY_CALIBRATION 0x0000
#define MEMORY_GAME_INFO 0x002A
#define MEMORY_GAME_INFO_COPY 0x0062
#define MEMORY_GAME_DATA 0x009A
#define MEMORY_CALIBRATION_OLD 0x176C
#define MEMORY_FIRMWARE_CHECK 0x1770

// Registers of the extension
#define EXTENSION_BASE 0x04A40000
#define EXTENSION_CALIBRATION 0x04A40020
#define EXTENSION_KEY 0x04A40040
#define EXTENSION_INIT 0x04A400F0
#define EXTENSION_BOARD_POWER 0x04A400F1
#define EXTENSION_TYPE 0x04A400FA
#define EXTENSION_INIT2 0x04A400FB

#define WPAD_RX_BUFFER_SIZE 96
#define WPAD_COMMANDS 24
#define WPAD_EXTENSION_COMMANDS 12
#define WPAD_FILTERS 3

// Encryption of the extension data
#define WPAD_CIPHER_NONE 0
#define WPAD_CIPHER_INIT 1
#define WPAD_CIPHER_FIRST_PARTY 2
#define WPAD_CIPHER_THIRD_PARTY 3

// Last game that wrote to the remote
typedef struct WPADGameInfo {
    OSTime time;
    u16 title[17];
    char code[4];
    u8 type;
    u8 checksum;
    u8 reserved[8];
} WPADGameInfo;

#define WPAD_GAME_INFO_CHECKED_SIZE 47

typedef struct WPADCommand {
    u32 report;
    u8 data[22];
    u16 length;
    void* readBuffer;
    u16 readLength;
    u32 readAddress;
    WPADInfo* info;
    WPADCallback callback;
} WPADCommand;

typedef struct WPADCommandQueue {
    s8 head;
    s8 tail;
    WPADCommand* commands;
    u32 capacity;
} WPADCommandQueue;

typedef struct WPADCalibration {
    DPDObject obj[WPAD_DPD_MAX_OBJECTS];
    WPADAcc acc0G;
    WPADAcc acc1G;
    u8 motor;
    u8 volume;
} WPADCalibration;

typedef struct WPADStickCalibration {
    s16 x;
    s16 xMin;
    s16 xMax;
    s16 y;
    s16 yMin;
    s16 yMax;
} WPADStickCalibration;

typedef union WPADExtensionCalibration {
    struct {
        WPADStickCalibration stick;
        WPADAcc acc0G;
        WPADAcc acc1G;
    } fs;
    struct {
        WPADStickCalibration left;
        WPADStickCalibration right;
        u8 triggerL;
        u8 triggerR;
    } cl;
} WPADExtensionCalibration;

typedef struct WPADMemoryTransfer {
    BOOL active;
    u8* data;
    u16 length;
    u32 address;
    WPADCallback callback;
} WPADMemoryTransfer;

typedef struct WPADControlBlock {
    WPADGameInfo gameInfo;
    s32 gameInfoResults[2];
    u8 lastStatus[WPAD_RX_BUFFER_SIZE] __attribute__((aligned(32)));
    u8 rxBuffers[2][WPAD_RX_BUFFER_SIZE] __attribute__((aligned(32)));
    WPADCommandQueue queue;
    WPADCommand commands[WPAD_COMMANDS];
    WPADCommandQueue extensionQueue;
    WPADCommand extensionCommands[WPAD_EXTENSION_COMMANDS];
    WPADInfo info;
    WPADInfo* infoDest;
    WPADCalibration calibration;
    WPADExtensionCalibration extensionCalibration;
    WPADCallback resultCallback;
    WPADExtensionCallback extensionCallback;
    WPADConnectCallback connectCallback;
    WPADSamplingCallback samplingCallback;
    void* samplingBuffer;
    u32 samplingIndex;
    u32 samplingLength;
    u32 dataFormat;
    s32 status;
    u8 waitingStatus;
    u8 devType;
    u8 devMode;
    s8 handle;
    WPADCallback volumeCallback;
    u8 rxIndex;
    u8 volumeRequest;
    u8 dummySpotSize;
    u8 dpdFormat;
    u8 dpdRequest;
    u8 streamStopped;
    u8 streamCounter;
    u8 streamFrames;
    BOOL rumbleChanged;
    BOOL motor;
    BOOL used;
    BOOL setup;
    BOOL oldFirmware;
    OSThreadQueue threadQueue;
    OSTime lastChangeTime;
    u16 changeCounts[WPAD_FILTERS];
    u16 steadyCounts[WPAD_FILTERS];
    OSTime commandTime;
    u8 timeoutAction;
    u8 stickOriginSet;
    u16 recalibrationCount;
    u8 key[16];
    u8 cipherAdd[8];
    u8 cipherXor[8];
    u8 readData[64];
    void* readBuffer;
    u32 readAddress;
    s32 readError;
    u16 readLength;
    u8 keyIndex;
    u8 radioQuality;
    u16 packetCount;
    u8 disconnecting;
    u8 lastReport;
    WPADCallback infoCallback;
    u8 infoLocked;
    u8 cipher;
    u8 continuous;
    u8 boardBattery;
    u8 lastDevType;
    u8 extensionRemoved;
    s16 extensionRemovedWait;
    u8 dpdBusy;
    WPADMemoryTransfer transfer;
} WPADControlBlock;

extern WPADControlBlock* _wpdcb[WPAD_MAX_CONTROLLERS];

void DEBUGPrint(const char* msg, ...);

s32 WPADiHIDParser(u8 chan, u8* report);
void WPADiExcludeButton(s32 chan);
void WPADiCopyOut(s32 chan);

void WPADiCreateKey(s32 chan);
void WPADiCreateKeyFor3rd(s32 chan);
void WPADiDecode(s32 chan, void* data, u16 length, u16 offset);

void WPADiClearMemBlock(s32 chan);
u8 WPADiGetGameType(void);
const char* WPADiGetGameCode(void);

BOOL WPADiIsAvailableCmdQueue(WPADCommandQueue* queue, s8 count);
void WPADiClearQueue(WPADCommandQueue* queue);
BOOL WPADiSendSetPort(WPADCommandQueue* queue, u8 pattern, WPADCallback callback);
BOOL WPADiSendSetReportType(WPADCommandQueue* queue, u32 format, BOOL continuous, WPADCallback callback);
BOOL WPADiSendStreamData(WPADCommandQueue* queue, void* data, u16 length);
BOOL WPADiSendMuteSpeaker(WPADCommandQueue* queue, BOOL mute, WPADCallback callback);
BOOL WPADiSendDPDCSB(WPADCommandQueue* queue, BOOL enable, WPADCallback callback);
BOOL WPADiSendEnableDPD(WPADCommandQueue* queue, BOOL enable, WPADCallback callback);
BOOL WPADiSendEnableSpeaker(WPADCommandQueue* queue, BOOL enable, WPADCallback callback);
BOOL WPADiSendGetContStat(WPADCommandQueue* queue, WPADInfo* info, WPADCallback callback);
BOOL WPADiSendWriteDataCmd(WPADCommandQueue* queue, u8 value, u32 address, WPADCallback callback);
BOOL WPADiSendWriteData(WPADCommandQueue* queue, void* data, u16 length, u32 address, WPADCallback callback);
BOOL WPADiSendReadData(WPADCommandQueue* queue, void* data, u16 length, u32 address, WPADCallback callback);

#ifdef __cplusplus
}
#endif

#endif
