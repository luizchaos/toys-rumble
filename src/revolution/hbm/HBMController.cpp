#include "revolution/hbm/HBMController.h"

namespace homebutton {

bool Controller::sHasInfo[WPAD_MAX_CONTROLLERS];
OSAlarm Controller::sAlarms[WPAD_MAX_CONTROLLERS];
OSAlarm Controller::sSoundOffAlarms[WPAD_MAX_CONTROLLERS];
Controller* Controller::sInstances[WPAD_MAX_CONTROLLERS];

void Controller::wpadConnectCallback(s32 channel, s32 result) {
    switch (result) {
    case WPAD_ERR_NONE:
        if (!sInstances[channel]->hasCallback_) {
            WPADSetExtensionCallback(channel, wpadExtensionCallback);
            sInstances[channel]->hasCallback_ = true;
        }
        WPADControlSpeaker(channel, WPAD_SPEAKER_OFF, NULL);
        break;
    case WPAD_ERR_NO_CONTROLLER:
        WPADSetExtensionCallback(channel, sInstances[channel]->oldExtensionCallback_);
        sInstances[channel]->hasCallback_ = false;
        sInstances[channel]->isPlayTimeValid_ = false;
        sInstances[channel]->isStopTimeValid_ = false;
        break;
    }
    if (sInstances[channel]->oldConnectCallback_ != NULL &&
        sInstances[channel]->oldConnectCallback_ != wpadConnectCallback) {
        sInstances[channel]->oldConnectCallback_(channel, result);
    }
}

void Controller::wpadExtensionCallback(s32 channel, s32 result) {
    switch (result) {
    case WPAD_DEV_INITIALIZING:
        sInstances[channel]->soundOff(1000);
        break;
    }
    if (sInstances[channel]->oldExtensionCallback_ != NULL) {
        sInstances[channel]->oldExtensionCallback_(channel, result);
    }
}

void Controller::soundOnCallback(OSAlarm* alarm, OSContext*) {
    int channel = reinterpret_cast<int>(OSGetAlarmUserData(alarm));
    sInstances[channel]->soundOn();
}

Controller::Controller(int channel, RemoteSpk* speaker) {
    controller_.channel = channel;
    controller_.isRumbling = false;
    controller_.speakerVolume = 1.0f;
    speaker_ = speaker;
    oldConnectCallback_ = NULL;
    oldExtensionCallback_ = NULL;
    hasCallback_ = false;
    isSoundOff_ = false;
    isRumbleEnabled_ = true;
    if (channel < WPAD_MAX_CONTROLLERS) {
        sHasInfo[channel] = false;
        OSCreateAlarm(&sAlarms[channel]);
        OSCreateAlarm(&sSoundOffAlarms[channel]);
        sInstances[channel] = this;
    }
}

Controller::~Controller() {
    OSCancelAlarm(&sAlarms[controller_.channel]);
    OSCancelAlarm(&sSoundOffAlarms[controller_.channel]);
}

void Controller::initCallback() {
    u32 type;
    WPADSetCallbackByKPAD(FALSE);
    oldConnectCallback_ = WPADSetConnectCallback(controller_.channel, wpadConnectCallback);
    WPADSetCallbackByKPAD(TRUE);
    oldExtensionCallback_ = WPADSetExtensionCallback(controller_.channel, wpadExtensionCallback);
    isRumbleEnabled_ = true;
    switch (WPADProbe(controller_.channel, &type)) {
    case WPAD_ERR_NONE:
        hasCallback_ = true;
        break;
    case WPAD_ERR_NO_CONTROLLER:
        hasCallback_ = false;
        break;
    }
}

void Controller::clearCallback() {
    WPADControlSpeaker(controller_.channel, WPAD_SPEAKER_ON, NULL);
    WPADSetCallbackByKPAD(FALSE);
    WPADSetConnectCallback(controller_.channel, oldConnectCallback_);
    WPADSetCallbackByKPAD(TRUE);
    oldConnectCallback_ = NULL;
    WPADSetExtensionCallback(controller_.channel, oldExtensionCallback_);
    oldExtensionCallback_ = NULL;
}

void Controller::setKpad(const HBMKPadData* data, bool isPositionUpdated) {
    if (data->kpad == NULL) {
        return;
    }
    if (isPositionUpdated) {
        if (data->kpad->dev_type == WPAD_DEV_CLASSIC && data->use_devtype == WPAD_DEV_CLASSIC) {
            controller_.x = data->pos.x;
            controller_.y = data->pos.y;
        } else {
            controller_.x = data->kpad->pos.x;
            controller_.y = data->kpad->pos.y;
        }
    }
    controller_.trigger = data->kpad->trig;
    controller_.hold = data->kpad->hold;
    controller_.release = data->kpad->release;
    if (data->kpad->dev_type == WPAD_DEV_CLASSIC && data->use_devtype == WPAD_DEV_CLASSIC) {
        u32 hold = data->kpad->ex_status.cl.hold;
        u32 trigger = data->kpad->ex_status.cl.trig;
        u32 release = data->kpad->ex_status.cl.release;
        if (hold & WPAD_CL_BUTTON_A) {
            controller_.hold |= WPAD_BUTTON_A;
        }
        if (trigger & WPAD_CL_BUTTON_A) {
            controller_.trigger |= WPAD_BUTTON_A;
        }
        if (release & WPAD_CL_BUTTON_A) {
            controller_.release |= WPAD_BUTTON_A;
        }
        if (hold & WPAD_CL_BUTTON_PLUS) {
            controller_.hold |= WPAD_BUTTON_PLUS;
        }
        if (trigger & WPAD_CL_BUTTON_PLUS) {
            controller_.trigger |= WPAD_BUTTON_PLUS;
        }
        if (release & WPAD_CL_BUTTON_PLUS) {
            controller_.release |= WPAD_BUTTON_PLUS;
        }
        if (hold & WPAD_CL_BUTTON_MINUS) {
            controller_.hold |= WPAD_BUTTON_MINUS;
        }
        if (trigger & WPAD_CL_BUTTON_MINUS) {
            controller_.trigger |= WPAD_BUTTON_MINUS;
        }
        if (release & WPAD_CL_BUTTON_MINUS) {
            controller_.release |= WPAD_BUTTON_MINUS;
        }
        if (hold & WPAD_CL_BUTTON_HOME) {
            controller_.hold |= WPAD_BUTTON_HOME;
        }
        if (trigger & WPAD_CL_BUTTON_HOME) {
            controller_.trigger |= WPAD_BUTTON_HOME;
        }
        if (release & WPAD_CL_BUTTON_HOME) {
            controller_.release |= WPAD_BUTTON_HOME;
        }
    }
}

void Controller::clrKpadButton() {
    controller_.trigger = 0;
    controller_.hold = 0;
    controller_.release = 0;
}

void Controller::setInValidPos() {
    controller_.x = -10000.0f;
    controller_.y = -15000.0f;
}

int Controller::getChan() const {
    return controller_.channel;
}

void Controller::connect() {
    getRemoteSpk()->Connect(getChan());
}

void Controller::disconnect() {}

void Controller::setSpeakerVol(f32 volume) {
    controller_.speakerVolume = volume;
}

f32 Controller::getSpeakerVol() const {
    return controller_.speakerVolume;
}

void Controller::playSound(int sound) {
    if (isSoundOff_) {
        return;
    }
    getRemoteSpk()->Play(getChan(), sound, getSpeakerVol() * 10.0f);
    if (WPADIsSpeakerEnabled(getChan())) {
        if (!isPlayTimeValid_) {
            playTime_ = OSGetTime();
        }
        isPlayTimeValid_ = true;
        isStopTimeValid_ = false;
    }
}

bool Controller::isPlayingSound() const {
    return getRemoteSpk()->isPlaying(getChan());
}

bool Controller::isPlayingSoundId(int sound) const {
    if (!isPlayingSound()) {
        return false;
    }
    if (!getRemoteSpk()->isPlayingId(getChan(), sound)) {
        return false;
    }
    return true;
}

void Controller::initSound() {
    isPlayTimeValid_ = false;
    isStopTimeValid_ = false;
}

void Controller::updateSound() {
    int channel = getChan();
    if (!isPlayingSound()) {
        // A second of silence starts the count again
        if (isPlayTimeValid_) {
            if (!isStopTimeValid_) {
                stopTime_ = OSGetTime();
                isStopTimeValid_ = true;
            } else {
                OSTime time = OSGetTime();
                if (OSTicksToMilliseconds(OSDiffTick(time, stopTime_)) >= 1000) {
                    isPlayTimeValid_ = false;
                    isStopTimeValid_ = false;
                }
            }
        }
        return;
    }
    if (isPlayTimeValid_) {
        isStopTimeValid_ = false;
        OSTime time = OSGetTime();
        if (OSTicksToMilliseconds(OSDiffTick(time, playTime_)) >= 480000) { // 8 minutes
            isPlayTimeValid_ = false;
            isStopTimeValid_ = false;
            soundOff(1000);
            return;
        }
    }
    if (!isSoundOff_ && WPADGetRadioSensitivity(channel) <= 85) {
        soundOff(1000);
    }
}

void Controller::soundOff(int milliseconds) {
    int channel = getChan();
    if (!WPADIsSpeakerEnabled(channel)) {
        return;
    }
    WPADControlSpeaker(channel, WPAD_SPEAKER_MUTE, NULL);
    OSSetAlarmUserData(&sSoundOffAlarms[channel], reinterpret_cast<void*>(channel));
    OSCancelAlarm(&sSoundOffAlarms[channel]);
    OSSetAlarm(&sSoundOffAlarms[channel], OSMillisecondsToTicks(milliseconds), soundOnCallback);
    isSoundOff_ = true;
}

void Controller::soundOn() {
    int channel = getChan();
    if (WPADIsSpeakerEnabled(channel)) {
        WPADControlSpeaker(channel, WPAD_SPEAKER_UNMUTE, NULL);
    }
    isSoundOff_ = false;
}

bool Controller::isPlayReady() const {
    return getRemoteSpk()->isPlayReady(getChan());
}

HBController* Controller::getController() {
    return &controller_;
}

// The motor and the speaker do not work at the same time
void Controller::startMotor() {
    if (getChan() < WPAD_MAX_CONTROLLERS && isRumbleEnabled_ && !isPlayingSound()) {
        setRumble();
        WPADControlMotor(getChan(), WPAD_MOTOR_RUMBLE);
    }
}

void Controller::stopMotor() {
    if (getChan() < WPAD_MAX_CONTROLLERS && isRumbling()) {
        clrRumble();
        WPADControlMotor(getChan(), WPAD_MOTOR_STOP);
    }
}

s32 Controller::getInfoAsync(WPADInfo* info) {
    if (getChan() >= WPAD_MAX_CONTROLLERS) {
        return WPAD_ERR_BUSY;
    }
    if (isPlayingSound() || isRumbling()) {
        return WPAD_ERR_BUSY;
    }
    return WPADGetInfoAsync(getChan(), info, ControllerCallback);
}

void Controller::ControllerCallback(s32 channel, s32 result) {
    if (result == WPAD_ERR_NONE && channel < WPAD_MAX_CONTROLLERS) {
        sHasInfo[channel] = true;
    }
}

bool Controller::getBatteryFlag() const {
    if (getChan() >= WPAD_MAX_CONTROLLERS) {
        return false;
    }
    return sHasInfo[getChan()];
}

void Controller::clrBatteryFlag() {
    if (getChan() >= WPAD_MAX_CONTROLLERS) {
        return;
    }
    sHasInfo[getChan()] = false;
}

} // namespace homebutton
