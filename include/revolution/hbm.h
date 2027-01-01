#ifndef REVOLUTION_HBM_H
#define REVOLUTION_HBM_H

#include "revolution/gx.h"
#include "revolution/kpad.h"
#include "revolution/mem.h"
#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// The menu that the HOME button opens. The library draws it over the frozen picture of the game.

// What the player chose
typedef enum HBMSelectBtnNum {
    HBM_SELECT_NULL = -1,
    HBM_SELECT_HOMEBTN,
    HBM_SELECT_BTN1, // Wii Menu
    HBM_SELECT_BTN2, // Reset
    HBM_SELECT_BTN3,
    HBM_SELECT_BTN4, // Operations guide
    HBM_SELECT_MAX,
} HBMSelectBtnNum;

// The questions that warn about losing the data that was not saved
#define HBM_MESSAGE_NOSAVE_MENU 0x1
#define HBM_MESSAGE_NOSAVE_RESET 0x2
#define HBM_MESSAGE_NOSAVE_ALL -1

// Whether the library plays the sound, or the game does it
#define HBM_SOUND_PLAY 0
#define HBM_SOUND_SKIP 1

typedef enum HBMEvent {
    HBM_EVENT_BEFORE_INIT_SOUND,
    HBM_EVENT_INIT_SOUND,
    HBM_EVENT_EXIT_ANIMATION, // With the number of frames
    HBM_EVENT_BLACK_OUT,      // With the number of frames
    HBM_EVENT_END,
    HBM_EVENT_PLAY_SOUND, // With the number of the sound
} HBMEvent;

typedef int (*HBMSoundCallback)(int event, int number);

typedef struct HBMKPadData {
    KPADStatus* kpad; // NULL without a controller
    Vec2 pos;
    u32 use_devtype;
} HBMKPadData;

typedef struct HBMControllerData {
    HBMKPadData wiiCon[WPAD_MAX_CONTROLLERS];
} HBMControllerData;

typedef struct HBMDataInfo {
    void* layoutBuf;
    void* spkSeBuf;
    void* msgBuf;
    void* configBuf;
    void* mem;
    HBMSoundCallback sound_callback;
    int backFlag;
    int region;
    int cursor;
    int messageFlag;
    u32 configBufSize;
    u32 memSize;
    f32 frameDelta;
    Vec2 adjust;
    MEMAllocator* pAllocator;
} HBMDataInfo;

// For the button of the operations guide
typedef struct HBMDataInfoEx {
    void* layoutBuf;
    void* msgBuf;
    void* imageBuf;
    void* imagePalette;
    u16 imageWidth;
    u16 imageHeight;
    GXTexFmt imageFormat;
} HBMDataInfoEx;

void HBMCreate(const HBMDataInfo* info);
void HBMCreateInfoEx(const HBMDataInfoEx* info);
void HBMDelete(void);
void HBMInit(void);
HBMSelectBtnNum HBMCalc(const HBMControllerData* controllers); // Negative while the menu is open
void HBMDraw(void);
HBMSelectBtnNum HBMGetSelectBtnNum(void);
void HBMSetAdjustFlag(BOOL adjust);
void HBMStartBlackOut(void);
BOOL HBMIsReassignedControllers(void);

void HBMCreateSound(void* soundData, void* memory, u32 memorySize);
void HBMDeleteSound(void);
void HBMUpdateSound(void);

#ifdef __cplusplus
}
#endif

#endif
