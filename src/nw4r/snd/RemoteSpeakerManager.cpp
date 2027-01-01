#include "nw4r/snd.h"

namespace nw4r {
namespace snd {
namespace detail {

RemoteSpeakerManager& RemoteSpeakerManager::GetInstance() {
    static RemoteSpeakerManager instance;
    return instance;
}

RemoteSpeakerManager::RemoteSpeakerManager() : isSetUp_(false) {
    for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        speakers_[i].SetChannelIndex(i);
    }
}

RemoteSpeaker& RemoteSpeakerManager::GetRemoteSpeaker(int channel) {
    return speakers_[channel];
}

void RemoteSpeakerManager::Setup() {
    if (isSetUp_) {
        return;
    }
    OSCreateAlarm(&alarm_);
    OSSetPeriodicAlarm(&alarm_, OSGetTime(), OSNanosecondsToTicks(ALARM_PERIOD_NS), RemoteSpeakerAlarmProc);
    isSetUp_ = true;
}

void RemoteSpeakerManager::Shutdown() {
    if (!isSetUp_) {
        return;
    }
    OSCancelAlarm(&alarm_);
    isSetUp_ = false;
}

void RemoteSpeakerManager::RemoteSpeakerAlarmProc(OSAlarm*, OSContext*) {
    RemoteSpeakerManager& manager = GetInstance();
    s16 samples[RemoteSpeaker::SAMPLES_PER_PACKET];
    if (AXRmtGetSamplesLeft() < RemoteSpeaker::SAMPLES_PER_PACKET) {
        return;
    }
    for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        if (manager.speakers_[i].IsAvailable()) {
            AXRmtGetSamples(i, samples, RemoteSpeaker::SAMPLES_PER_PACKET);
            manager.speakers_[i].UpdateStreamData(samples);
        }
        manager.speakers_[i].Update();
    }
    AXRmtAdvancePtr(RemoteSpeaker::SAMPLES_PER_PACKET);
}

} // namespace detail
} // namespace snd
} // namespace nw4r
