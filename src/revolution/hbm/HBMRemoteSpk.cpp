#include "revolution/hbm/HBMRemoteSpk.h"

#include "revolution/os/OSInterrupt.h"

namespace homebutton {

// What goes to the controller each time: 40 samples of 16 bits, with 4 bits each after the encoder
static const int SAMPLE_COUNT = 40;
static const int ENCODED_SIZE = 20;

RemoteSpk* RemoteSpk::sInstance;

void RemoteSpk::SetInstance(RemoteSpk* instance) {
    sInstance = instance;
}

RemoteSpk* RemoteSpk::GetInstance() {
    return sInstance;
}

void RemoteSpk::GetPCMFromSeID(int sound, s16*& samples, int& size) {
    ARCFileInfo file;
    ARCFastOpen(&archive_, sound, &file);
    samples = static_cast<s16*>(ARCGetStartAddrInMem(&file));
    size = ARCGetLength(&file);
    ARCClose(&file);
}

// Silence after the end. True if this is the last part.
static bool MakeVolumeData(const s16* source, s16* target, int volume, u32 count) {
    u32 used = count <= SAMPLE_COUNT ? count : SAMPLE_COUNT;
    for (int i = 0; static_cast<u32>(i) < used; i++) {
        *target++ = static_cast<s16>(*source++ * volume / 10);
    }
    if (count > SAMPLE_COUNT) {
        return false;
    }
    u32 rest = SAMPLE_COUNT - count;
    for (int i = 0; static_cast<u32>(i) < rest; i++) {
        *target++ = 0;
    }
    return true;
}

void RemoteSpk::UpdateSpeaker(OSAlarm*, OSContext*) {
    s16 samples[SAMPLE_COUNT];
    u8 encoded[ENCODED_SIZE];
    if (GetInstance() == NULL) {
        return;
    }

    Speaker* speaker = GetInstance()->speakers_;
    for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++, speaker++) {
        if (speaker->samples != NULL && WPADIsSpeakerEnabled(i)) {
            BOOL isEnabled = OSDisableInterrupts();
            if (WPADCanSendStreamData(i)) {
                MakeVolumeData(speaker->samples, samples, speaker->volume,
                               static_cast<u32>(speaker->size) / sizeof(s16));
                WENCGetEncodeData(&speaker->encoder, speaker->isFirst ? 0 : WENC_FLAG_CONTINUE, samples, SAMPLE_COUNT,
                                  encoded);
                WPADSendStreamData(i, encoded, ENCODED_SIZE);
                speaker->isFirst = false;
                speaker->failures = 0;
                speaker->samples += SAMPLE_COUNT;
                speaker->size -= SAMPLE_COUNT * sizeof(s16);
                if (speaker->size <= 0) {
                    speaker->sound = -1;
                    speaker->samples = NULL;
                }
            } else {
                speaker->failures++;
                if (speaker->failures > 60) {
                    speaker->samples = NULL;
                }
            }
            OSRestoreInterrupts(isEnabled);
        }
    }
}

void RemoteSpk::ClearPcm() {
    for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        speakers_[i].samples = NULL;
        speakers_[i].sound = -1;
    }
}

RemoteSpk::RemoteSpk(void* archive) {
    SetInstance(this);
    if (archive != NULL) {
        isAvailable_ = ARCInitHandle(archive, &archive_) ? true : false;
    } else {
        isAvailable_ = false;
    }
    OSCreateAlarm(&alarm_);
    for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        OSCreateAlarm(&speakers_[i].alarm);
        speakers_[i].samples = NULL;
        speakers_[i].sound = -1;
        speakers_[i].isFirst = true;
        speakers_[i].isReady = true;
    }
}

RemoteSpk::~RemoteSpk() {
    SetInstance(NULL);
    isAvailable_ = false;
    OSCancelAlarm(&alarm_);
    for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        OSCancelAlarm(&speakers_[i].alarm);
    }
}

void RemoteSpk::Start() {
    if (!isAvailable_) {
        return;
    }
    OSCreateAlarm(&alarm_);
    OSSetPeriodicAlarm(&alarm_, OSGetTime(), OSNanosecondsToTicks(6666667), UpdateSpeaker);
    for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        OSCreateAlarm(&speakers_[i].alarm);
        speakers_[i].samples = NULL;
        speakers_[i].sound = -1;
        speakers_[i].isFirst = true;
        speakers_[i].isReady = true;
    }
}

void RemoteSpk::Stop() {
    OSCancelAlarm(&alarm_);
    for (int i = 0; i < WPAD_MAX_CONTROLLERS; i++) {
        OSCancelAlarm(&speakers_[i].alarm);
    }
}

void RemoteSpk::DelaySpeakerOnCallback(OSAlarm* alarm, OSContext*) {
    s32 channel = reinterpret_cast<s32>(OSGetAlarmUserData(alarm));
    WPADControlSpeaker(channel, WPAD_SPEAKER_ON, SpeakerOnCallback);
}

void RemoteSpk::SpeakerOnCallback(s32 channel, s32 result) {
    RemoteSpk* instance = GetInstance();
    if (instance == NULL) {
        return;
    }
    switch (result) {
    case WPAD_ERR_NONE:
        instance->speakers_[channel].isFirst = true;
        WPADControlSpeaker(channel, WPAD_SPEAKER_PLAY, SpeakerPlayCallback);
        break;
    case WPAD_ERR_TRANSFER:
        instance->speakers_[channel].isReady = false;
        break;
    case WPAD_ERR_BUSY:
        OSSetAlarmUserData(&instance->speakers_[channel].alarm, reinterpret_cast<void*>(channel));
        OSCancelAlarm(&instance->speakers_[channel].alarm);
        OSSetAlarm(&instance->speakers_[channel].alarm, OSMillisecondsToTicks(50), DelaySpeakerOnCallback);
        break;
    }
}

void RemoteSpk::DelaySpeakerPlayCallback(OSAlarm* alarm, OSContext*) {
    s32 channel = reinterpret_cast<s32>(OSGetAlarmUserData(alarm));
    WPADControlSpeaker(channel, WPAD_SPEAKER_PLAY, SpeakerPlayCallback);
}

void RemoteSpk::SpeakerPlayCallback(s32 channel, s32 result) {
    RemoteSpk* instance = GetInstance();
    if (instance == NULL) {
        return;
    }
    switch (result) {
    case WPAD_ERR_NONE:
        instance->speakers_[channel].isReady = true;
        break;
    case WPAD_ERR_TRANSFER:
        instance->speakers_[channel].isReady = false;
        break;
    case WPAD_ERR_NO_CONTROLLER:
        instance->speakers_[channel].isReady = false;
        break;
    case WPAD_ERR_BUSY:
        OSSetAlarmUserData(&instance->speakers_[channel].alarm, reinterpret_cast<void*>(channel));
        OSCancelAlarm(&instance->speakers_[channel].alarm);
        OSSetAlarm(&instance->speakers_[channel].alarm, OSMillisecondsToTicks(50), DelaySpeakerPlayCallback);
        break;
    }
}

void RemoteSpk::Connect(s32 channel) {
    if (!isAvailable_) {
        return;
    }
    WPADControlSpeaker(channel, WPAD_SPEAKER_ON, SpeakerOnCallback);
    u32* encoder = reinterpret_cast<u32*>(&speakers_[channel].encoder);
    for (u32 i = 0; i < sizeof(WENCState) / sizeof(u32); i++) {
        encoder[i] = 0;
    }
    speakers_[channel].isFirst = true;
    speakers_[channel].isReady = false;
}

void RemoteSpk::Play(s32 channel, int sound, s8 volume) {
    if (!isAvailable_) {
        return;
    }
    s16* samples;
    int size;
    GetPCMFromSeID(sound, samples, size);
    speakers_[channel].failures = 0;
    speakers_[channel].sound = sound;
    speakers_[channel].size = size;
    speakers_[channel].volume = volume;
    speakers_[channel].samples = samples;
}

bool RemoteSpk::isPlaying(s32 channel) const {
    return speakers_[channel].samples != NULL;
}

bool RemoteSpk::isPlayingId(s32 channel, int sound) const {
    if (isPlaying(channel) && speakers_[channel].sound == sound) {
        return true;
    }
    return false;
}

bool RemoteSpk::isPlayReady(s32 channel) const {
    return speakers_[channel].isReady != false;
}

} // namespace homebutton
