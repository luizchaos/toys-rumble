#include <string.h>

#include "nw4r/snd.h"

#define CONTINUOUS_PLAY_MINUTES 8

namespace nw4r {
namespace snd {

RemoteSpeaker::RemoteSpeaker()
    : isSetUp_(false), isPlaying_(false), isEnabled_(false), isFirstEncode_(false), isCallbackValid_(false),
      isCommandBusy_(false), state_(STATE_INVALID), userCommand_(COMMAND_NONE), internalCommand_(COMMAND_NONE),
      callback_(NULL) {
    OSCreateAlarm(&continueAlarm_);
    OSSetAlarmUserData(&continueAlarm_, this);
    OSCreateAlarm(&intervalAlarm_);
    OSSetAlarmUserData(&intervalAlarm_, this);
}

void RemoteSpeaker::InitParam() {
    ClearParam();
    isContinuous_ = false;
    isPlaying_ = false;
    isEnabled_ = true;
    isInterval_ = false;
}

void RemoteSpeaker::ClearParam() {
    isPlaying_ = false;
    isEnabled_ = false;
    OSCancelAlarm(&continueAlarm_);
    isContinuous_ = false;
    OSCancelAlarm(&intervalAlarm_);
    isInterval_ = false;
}

bool RemoteSpeaker::Setup(WPADCallback callback) {
    ut::AutoInterruptLock lock;
    InitParam();
    if (callback_ != NULL) {
        callback_(channel_, WPAD_ERR_NONE);
        isCallbackValid_ = false;
    }
    userCommand_ = COMMAND_ON;
    callback_ = callback;
    isSetUp_ = true;
    return true;
}

void RemoteSpeaker::Shutdown(WPADCallback callback) {
    ut::AutoInterruptLock lock;
    ClearParam();
    if (callback_ != NULL) {
        callback_(channel_, WPAD_ERR_NONE);
        isCallbackValid_ = false;
    }
    userCommand_ = COMMAND_OFF;
    callback_ = callback;
    isSetUp_ = false;
}

bool RemoteSpeaker::EnableOutput(bool enable) {
    if (!isSetUp_) {
        return false;
    }
    isEnabled_ = enable;
    return true;
}

bool RemoteSpeaker::IsEnabledOutput() const {
    if (!isSetUp_) {
        return false;
    }
    return isEnabled_;
}

void RemoteSpeaker::Update() {
    if (isCommandBusy_) {
        return;
    }
    Command command = userCommand_ != COMMAND_NONE ? userCommand_ : internalCommand_;
    userCommand_ = COMMAND_NONE;
    internalCommand_ = COMMAND_NONE;
    ExecCommand(command);
}

void RemoteSpeaker::ExecCommand(Command command) {
    switch (command) {
    case COMMAND_NONE:
        break;
    case COMMAND_ON:
        isCallbackValid_ = true;
        isCommandBusy_ = true;
        state_ = STATE_EXEC_ON;
        WPADControlSpeaker(channel_, WPAD_SPEAKER_ON, SpeakerOnCallback);
        break;
    case COMMAND_PLAY:
        isCallbackValid_ = true;
        isCommandBusy_ = true;
        state_ = STATE_EXEC_PLAY;
        WPADControlSpeaker(channel_, WPAD_SPEAKER_PLAY, SpeakerPlayCallback);
        break;
    case COMMAND_OFF:
        isCallbackValid_ = true;
        isCommandBusy_ = true;
        state_ = STATE_EXEC_OFF;
        WPADControlSpeaker(channel_, WPAD_SPEAKER_OFF, SpeakerOffCallback);
        break;
    }
}

// Sends nothing during the silence
void RemoteSpeaker::UpdateStreamData(const s16* samples) {
    if (!IsAvailable()) {
        return;
    }

    bool isPlaying = true;
    bool isSilent = isEnabled_ ? IsAllSampleZero(samples) : true;
    if (isSilent) {
        isPlaying = false;
    }
    bool isFirst = !isPlaying_ && isPlaying;
    bool isLast = isPlaying_ && !isPlaying;

    if (isPlaying) {
        ut::AutoInterruptLock lock;
        if (!WPADCanSendStreamData(channel_)) {
            return;
        }
        u32 flags = !isFirstEncode_ ? WENC_FLAG_CONTINUE : 0;
        isFirstEncode_ = false;
        u8 packet[ENCODED_PACKET_SIZE];
        WENCGetEncodeData(&encoder_, flags, samples, SAMPLES_PER_PACKET, packet);
        s32 result = WPADSendStreamData(channel_, packet, ENCODED_PACKET_SIZE);
        if (result != WPAD_ERR_NONE) {
            internalCommand_ = COMMAND_ON;
            state_ = STATE_INVALID;
            InitParam();
            return;
        }
    }

    if (isFirst) {
        ut::AutoInterruptLock lock;
        if (!isContinuous_) {
            OSSetAlarm(&continueAlarm_, OSSecondsToTicks(CONTINUOUS_PLAY_MINUTES * 60LL), ContinueAlarmHandler);
            continueStartTime_ = OSGetTime();
            isContinuous_ = true;
        }
        OSCancelAlarm(&intervalAlarm_);
        isInterval_ = false;
    }

    if (isLast) {
        ut::AutoInterruptLock lock;
        isInterval_ = true;
        OSCancelAlarm(&intervalAlarm_);
        OSSetAlarm(&intervalAlarm_, OSSecondsToTicks(1LL), IntervalAlarmHandler);
    }
    isPlaying_ = isPlaying;
}

bool RemoteSpeaker::IsAllSampleZero(const s16* samples) {
    const u32* pairs = reinterpret_cast<const u32*>(samples);
    bool isZero = true;
    for (int i = 0; i < SAMPLES_PER_PACKET / 2; i++) {
        if (pairs[i] != 0) {
            isZero = false;
            break;
        }
    }
    return isZero;
}

void RemoteSpeaker::SpeakerOnCallback(s32 chan, s32 result) {
    RemoteSpeaker& speaker = detail::RemoteSpeakerManager::GetInstance().GetRemoteSpeaker(chan);
    switch (result) {
    case WPAD_ERR_NONE:
        speaker.isFirstEncode_ = true;
        memset(&speaker.encoder_, 0, sizeof(speaker.encoder_));
        speaker.state_ = STATE_ON;
        speaker.internalCommand_ = COMMAND_PLAY;
        break;
    case WPAD_ERR_BUSY:
        speaker.internalCommand_ = COMMAND_ON;
        break;
    case WPAD_ERR_TRANSFER:
        speaker.state_ = STATE_INVALID;
        break;
    case WPAD_ERR_NO_CONTROLLER:
        speaker.state_ = STATE_INVALID;
        break;
    default:
        speaker.state_ = STATE_INVALID;
        break;
    }
    if (result != WPAD_ERR_NONE && result != WPAD_ERR_BUSY) {
        speaker.NotifyCallback(chan, result);
    }
    speaker.isCommandBusy_ = false;
}

void RemoteSpeaker::SpeakerPlayCallback(s32 chan, s32 result) {
    RemoteSpeaker& speaker = detail::RemoteSpeakerManager::GetInstance().GetRemoteSpeaker(chan);
    switch (result) {
    case WPAD_ERR_NONE:
        speaker.state_ = STATE_PLAY;
        break;
    case WPAD_ERR_BUSY:
        speaker.internalCommand_ = COMMAND_PLAY;
        break;
    case WPAD_ERR_TRANSFER:
        speaker.state_ = STATE_INVALID;
        break;
    case WPAD_ERR_NO_CONTROLLER:
        speaker.state_ = STATE_INVALID;
        break;
    default:
        speaker.state_ = STATE_INVALID;
        break;
    }
    if (result != WPAD_ERR_BUSY) {
        speaker.NotifyCallback(chan, result);
    }
    speaker.isCommandBusy_ = false;
}

void RemoteSpeaker::SpeakerOffCallback(s32 chan, s32 result) {
    RemoteSpeaker& speaker = detail::RemoteSpeakerManager::GetInstance().GetRemoteSpeaker(chan);
    switch (result) {
    case WPAD_ERR_NONE:
        speaker.state_ = STATE_OFF;
        break;
    case WPAD_ERR_BUSY:
        speaker.internalCommand_ = COMMAND_OFF;
        break;
    case WPAD_ERR_TRANSFER:
        speaker.state_ = STATE_INVALID;
        break;
    case WPAD_ERR_NO_CONTROLLER:
        speaker.state_ = STATE_INVALID;
        break;
    default:
        speaker.state_ = STATE_INVALID;
        break;
    }
    if (result != WPAD_ERR_BUSY) {
        speaker.NotifyCallback(chan, result);
    }
    speaker.isCommandBusy_ = false;
}

void RemoteSpeaker::NotifyCallback(s32 chan, s32 result) {
    if (isCallbackValid_ && callback_ != NULL) {
        callback_(chan, result);
        callback_ = NULL;
    }
}

void RemoteSpeaker::ContinueAlarmHandler(OSAlarm* alarm, OSContext*) {
    ut::AutoInterruptLock lock;
    RemoteSpeaker* speaker = static_cast<RemoteSpeaker*>(OSGetAlarmUserData(alarm));
}

void RemoteSpeaker::IntervalAlarmHandler(OSAlarm* alarm, OSContext*) {
    ut::AutoInterruptLock lock;
    RemoteSpeaker* speaker = static_cast<RemoteSpeaker*>(OSGetAlarmUserData(alarm));
    if (speaker->isInterval_) {
        OSCancelAlarm(&speaker->continueAlarm_);
        speaker->isContinuous_ = false;
    }
    speaker->isInterval_ = false;
}

} // namespace snd
} // namespace nw4r
