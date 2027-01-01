#ifndef REVOLUTION_HBM_HBMBASE_H
#define REVOLUTION_HBM_HBMBASE_H

#include "nw4hbm/lyt.h"
#include "nw4hbm/ut.h"
#include "revolution/ax.h"
#include "revolution/axfx.h"
#include "revolution/gx.h"
#include "revolution/hbm.h"
#include "revolution/hbm/HBMGUIManager.h"
#include "revolution/os.h"
#include "revolution/os/OSAlarm.h"
#include "revolution/os/OSMutex.h"
#include "revolution/wpad.h"
#include "types.h"

namespace homebutton {

class Controller;
class GroupAnmController;
class HomeButton;
class RemoteSpk;

class HomeButtonEventHandler : public gui::EventHandler {
public:
    HomeButtonEventHandler(HomeButton* menu) : menu_(menu) {}

    virtual void onEvent(u32 id, u32 event, void* data);

    HomeButton* getMenu() { return menu_; }

private:
    HomeButton* menu_;
};

// The HOME menu: the bar that goes back to the game, the buttons in the middle (Wii Menu, reset and the operations
// guide), and the bar with the settings of the controllers
class HomeButton {
private:
    enum Sequence {
        SEQUENCE_MENU,
        SEQUENCE_SETTINGS,
        SEQUENCE_DIALOG,
        SEQUENCE_GUIDE,
        SEQUENCE_GUIDE_DIALOG,
    };

    enum State {
        STATE_START,
        STATE_OPENING,
        STATE_READY,
        STATE_STOP_MOTORS, // The first step to connect the controllers again
        STATE_DISCONNECT,
        STATE_CONNECT,
        STATE_CONNECTED_ALL,
        STATE_CONNECT_END,
        STATE_WINDOW,
        STATE_VIBRATION,
        STATE_BAR,
        STATE_BUTTON,
        STATE_DIALOG,
        STATE_ANSWER,
        STATE_RETURN,
        STATE_SELECTED,
        STATE_CLOSING,
        STATE_CLOSED,
        STATE_END, // The game can read the button
        STATE_BLACK_OUT,
        STATE_GUIDE_START,
        STATE_GUIDE_READY,
        STATE_GUIDE_OPENING,
        STATE_GUIDE_RETURN,
    };

    enum {
        BUTTON_MAX = 4,
        ANIMATION_MAX = BUTTON_MAX * 3, // In, out and push
        GROUP_ANIMATION_COUNT = 74,
        PAIR_ANIMATION_COUNT = 15,
        GUIDE_ANIMATION_COUNT = 7,
        TOUCH_PANE_COUNT = 10,
        GUIDE_TOUCH_PANE_COUNT = 2,
        TEXT_PANE_COUNT = 3,
        BATTERY_LEVELS = 4,
        REGION_COUNT = 10, // Languages
        TEXT_COUNT = 6,
        VOLUME_MAX = 10,
    };

    class BlackFader {
    public:
        BlackFader(int length) {
            init(length);
            setColor(0, 0, 0);
            hasColor_ = true;
        }

        int getFrame() const { return frame_; }
        int getLength() const { return length_; }
        int hasColor() const { return hasColor_; }
        void setHasColor(bool hasColor) { hasColor_ = hasColor; }
        void setColor(u8 red, u8 green, u8 blue) {
            red_ = red;
            green_ = green;
            blue_ = blue;
        }

        bool isDone();
        void init(int length);
        void calc();
        void draw();
        void start() { state_ = FADE_OUT; }

    private:
        enum {
            FADE_NONE,
            FADE_OUT,
            FADE_IN,
        };

        int frame_;
        int length_;
        int state_;
        bool hasColor_;
        u8 red_;
        u8 green_;
        u8 blue_;
    };

public:
    HomeButton(const HBMDataInfo* info);
    ~HomeButton();

    static void createInstance(const HBMDataInfo* info);
    static HomeButton* getInstance();
    static void deleteInstance();

    void create();
    void createGuide(const HBMDataInfoEx* info);
    void destroyGuide();
    void init();
    void calc(const HBMControllerData* controllers); // Without controllers, only moves the animations
    void draw();
    void startBlackOut();
    void updateSound();

    const HBMDataInfo* getInfo() { return info_; }
    Controller* getController(int channel) { return controllers_[channel]; }
    HBMSelectBtnNum getSelectedButton(); // HBM_SELECT_NULL until the menu closes
    bool isReassigned() const { return isReassigned_; }
    void setReassigned(bool isReassigned) { isReassigned_ = isReassigned; }
    void setAdjustFlag(int adjust); // For a wide screen

    void startPointEvent(const nw4hbm::lyt::Pane* pane, void* data);
    void startLeftEvent(const nw4hbm::lyt::Pane* pane);
    void startTriggerEvent(const nw4hbm::lyt::Pane* pane);

    void setSpeakerAlarm(int channel, int milliseconds);
    void setSimpleSyncAlarm(int type); // 0 to start, 1 to stop
    void setConnecting(bool isConnecting) { isConnecting_ = isConnecting; }
    void setConnectEnded(bool isEnded) { isConnectEnded_ = isEnded; }
    void callSimpleSyncCallback(s32 result, s32 count);

private:
    const char* getTouchPaneName(int index) { return sTouchPaneNames[index]; }
    const char* getButtonPaneName(int index) { return sButtonPaneNames[index]; }
    const char* getGuidePaneName(int index) { return sGuidePaneNames[index]; }

    void update(const HBMControllerData* controllers);
    void updateController(int channel);
    void updateCursor(int channel);
    void updateTriggerTargets();

    bool isActive() const;
    bool isMenuBarActive() const;
    bool isSettingsBarActive();
    bool isGuideBarActive() const;
    int getPaneNumber(const nw4hbm::lyt::Pane* pane);
    int findAnimator(int button, int animation);
    int findGroupAnimator(int group, int animation);

    void readConfig();
    void readText();
    void readGuideText();
    void initText();
    void initVolume();
    void initVibration();
    void initSound();
    void initBattery(const HBMControllerData* controllers);
    void calcBattery(int channel);
    void startReturn();

    void resetButtons();
    void resetSettings();
    void resetWindow();
    void resetBattery();
    void resetPointer(int pointer); // Negative for all of them

    void playSound(int sound);
    void playFocusSound();
    void fadeSound(f32 gain);

    void setVolume(int volume);
    int getVolume();
    void setVibration(bool isEnabled);
    bool getVibration();

    static HomeButton* sInstance;
    static OSMutex sMutex;

    static const int CONNECT_TIME; // In frames at 60 Hz, like the other times
    static const int CONNECTED_ALL_TIME;
    static const int DRAW_WAIT_TIME;
    static const int INFO_TIME;
    static const int FOCUS_SOUND_TIME;
    static const f32 POINT_RUMBLE_TIME;
    static const f32 POINT_RUMBLE_WAIT_TIME;
    static const int STOP_MOTORS_TIME;
    static const int DISCONNECT_TIME;

    static const char* sCursorLayoutNames[WPAD_MAX_CONTROLLERS];
    static const char* sCursorPaneName;
    static const char* sCursorRotationPaneName;
    static const char* sCursorShadowPaneName;
    static const char* sButtonPaneNames[BUTTON_MAX];
    static const char* sButtonTextPaneNames[BUTTON_MAX];
    static const char* sButtonGroupNames[BUTTON_MAX * 2];
    static const char* sButtonAnimationNames[3];
    static const char* sPairAnimationNames[PAIR_ANIMATION_COUNT];
    static const char* sPairGroupNames[PAIR_ANIMATION_COUNT];
    static const char* sGroupAnimationNames[22];
    static const char* sGroupNames[35];
    static const char* sPlayerPaneNames[5]; // After the icon of a letter
    static const char* sTouchPaneNames[TOUCH_PANE_COUNT];
    static const char* sTextPaneNames[TEXT_PANE_COUNT];
    static const char* sBatteryPaneNames[WPAD_MAX_CONTROLLERS][BATTERY_LEVELS];
    static const char* sGuidePaneNames[GUIDE_TOUCH_PANE_COUNT];
    static const char* sGuideAnimationNames[GUIDE_ANIMATION_COUNT];
    static const char* sGuideGroupNames[GUIDE_ANIMATION_COUNT];

    static const int SOUND_HEAP_SIZE_2_BUTTONS;
    static const int SOUND_HEAP_SIZE_3_BUTTONS;
    static const int SOUND_THREAD_PRIORITY;
    static const int DVD_THREAD_PRIORITY;

    Sequence sequence_;
    const HBMDataInfo* info_;
    const HBMDataInfoEx* guideInfo_;
    int buttonCount_;
    int animationCount_;
    int state_;
    int current_; // The animation that the state waits for
    int connectFrame_;
    int pointerCounts_[14]; // On each pane: the buttons, and then the others
    int guidePointerCounts_[2];
    int drawWait_[WPAD_MAX_CONTROLLERS];
    int focusSoundWait_;
    int nextMenuBar_; // The animation that waits for the one of now
    int nextSettingsBar_;
    int lastMenuBar_;
    int lastSettingsBar_;
    int infoFrame_;
    bool isConnected_[WPAD_MAX_CONTROLLERS];
    int volume_;
    int lastConnected_;
    bool isVibrationEnabled_;
    bool isControlOpen_;
    bool hasLetter_;
    bool isAdjusted_;
    bool isReassigned_;
    bool isConnecting_;
    bool isConnectEnded_;
    bool areAllConnected_;
    bool isInitialized_;
    bool mustInitBattery_;
    bool mustInitSettings_;
    bool isSoundInitialized_;
    bool mustStopConnect_;
    bool mustEndMessage_;
    bool isBlackOutStarted_;
    int soundRetries_;
    int hasDialog_[BUTTON_MAX];
    char* layoutName_;
    char* animationName_;
    HBMSelectBtnNum selected_;
    wchar_t* texts_[REGION_COUNT][TEXT_COUNT];
    WPADInfo controllerInfo_[WPAD_MAX_CONTROLLERS];
    WPADSyncDeviceCallback oldSyncCallback_;
    f32 rumbleFrames_[WPAD_MAX_CONTROLLERS];
    f32 rumbleWaitFrames_[WPAD_MAX_CONTROLLERS];
    int stopMotorsFrames_;
    int disconnectFrames_;
    nw4hbm::lyt::Layout* layout_;
    nw4hbm::lyt::Layout* guideLayout_;
    nw4hbm::lyt::Layout* cursorLayouts_[WPAD_MAX_CONTROLLERS];
    nw4hbm::lyt::ArcResourceAccessor* accessor_;
    nw4hbm::lyt::MultiArcResourceAccessor* guideAccessor_;
    nw4hbm::lyt::ArcResourceLink* guideArchive_;
    nw4hbm::lyt::ArcResourceLink* menuArchive_;
    gui::PaneManager* paneManager_;
    nw4hbm::ut::ResFont* font_;
    HomeButtonEventHandler* eventHandler_;
    nw4hbm::lyt::DrawInfo drawInfo_;
    Controller* controllers_[WPAD_MAX_CONTROLLERS];
    RemoteSpk* speaker_;
    wchar_t* guideTexts_[REGION_COUNT][1];
    nw4hbm::ut::ResFont* guideFont_;
    GXTexObj guideTexture_;
    int nextGuideBar_;
    int lastGuideBar_;
    GroupAnmController* animations_[ANIMATION_MAX];
    GroupAnmController* groupAnimations_[GROUP_ANIMATION_COUNT];
    GroupAnmController* pairAnimations_[PAIR_ANIMATION_COUNT];
    GroupAnmController* guideAnimations_[GUIDE_ANIMATION_COUNT];
    BlackFader fader_;
    OSAlarm motorAlarms_[WPAD_MAX_CONTROLLERS];
    OSAlarm speakerAlarms_[WPAD_MAX_CONTROLLERS];
    OSAlarm syncAlarm_;
    int blackAtEnd_;
    int connectTime_;
    int connectedAllTime_;
    u16 auxVolumes_[3]; // Of the game
    u16 batteryCheck_;
    AXFXAllocHook auxAlloc_;
    AXFXFreeHook auxFree_;
    AXFX_REVERBHI reverb_;
    AXAuxCallback auxCallback_;
    void* auxContext_;
    f32 fadeLength_;
};

} // namespace homebutton

#endif
