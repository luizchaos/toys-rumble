#ifndef REVOLUTION_HBM_HBMCONTROLLER_H
#define REVOLUTION_HBM_HBMCONTROLLER_H

#include "revolution/hbm.h"
#include "revolution/hbm/HBMRemoteSpk.h"
#include "revolution/os.h"
#include "revolution/os/OSAlarm.h"
#include "revolution/os/OSTime.h"
#include "revolution/wpad.h"
#include "types.h"

// What the menu reads from a controller
struct HBController {
    int channel;
    f32 speakerVolume; // From 0 to 1
    f32 x;
    f32 y;
    u32 trigger;
    u32 hold;
    u32 release;
    bool isRumbling;
};

namespace homebutton {

class Controller {
public:
    Controller(int channel, RemoteSpk* speaker);
    ~Controller();

    HBController* getController();
    int getChan() const;
    RemoteSpk* getRemoteSpk() const { return speaker_; }

    // The buttons of the Classic Controller count as the ones of the remote
    void setKpad(const HBMKPadData* data, bool isPositionUpdated);
    void setInValidPos();
    void clrKpadButton();

    void connect();
    void disconnect();
    void initCallback();
    void clearCallback();

    f32 getSpeakerVol() const;
    void setSpeakerVol(f32 volume);
    void initSound();
    void updateSound(); // Turns the speaker off when it is too long on, or when the signal is weak
    void playSound(int sound);
    void soundOn();
    void soundOff(int milliseconds);
    bool isPlayReady() const;
    bool isPlayingSound() const;
    bool isPlayingSoundId(int sound) const;

    void startMotor();
    void stopMotor();
    bool isRumbling() { return controller_.isRumbling; }
    void setRumble() { controller_.isRumbling = true; }
    void clrRumble() { controller_.isRumbling = false; }
    void setEnableRumble(bool isEnabled) { isRumbleEnabled_ = isEnabled; }

    s32 getInfoAsync(WPADInfo* info);
    bool getBatteryFlag() const; // True when the information came
    void clrBatteryFlag();

private:
    static void wpadConnectCallback(s32 channel, s32 result);
    static void wpadExtensionCallback(s32 channel, s32 result);
    static void soundOnCallback(OSAlarm* alarm, OSContext* context);
    static void ControllerCallback(s32 channel, s32 result);

    static bool sHasInfo[WPAD_MAX_CONTROLLERS];
    static OSAlarm sAlarms[WPAD_MAX_CONTROLLERS];
    static OSAlarm sSoundOffAlarms[WPAD_MAX_CONTROLLERS];
    static Controller* sInstances[WPAD_MAX_CONTROLLERS];

    HBController controller_;
    RemoteSpk* speaker_;
    WPADConnectCallback oldConnectCallback_;
    WPADExtensionCallback oldExtensionCallback_;
    OSTime playTime_;
    OSTime stopTime_;
    bool hasCallback_;
    bool isSoundOff_;
    bool isPlayTimeValid_;
    bool isStopTimeValid_;
    bool isRumbleEnabled_;
};

} // namespace homebutton

#endif
