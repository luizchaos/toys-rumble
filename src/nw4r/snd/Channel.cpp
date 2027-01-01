#include "nw4r/snd_voice.h"

namespace nw4r {
namespace snd {
namespace detail {

ChannelManager& ChannelManager::GetInstance() {
    static ChannelManager instance;
    return instance;
}

ChannelManager::ChannelManager() : isInitialized_(false), channelCount_(0) {}

u32 ChannelManager::GetRequiredMemSize(int channelCount) {
    return sizeof(Channel) * (channelCount + 1);
}

void ChannelManager::Setup(void* memory, u32 size) {
    ut::AutoInterruptLock lock;
    if (isInitialized_) {
        return;
    }
    channelCount_ = pool_.Create(memory, size);
    memory_ = memory;
    memorySize_ = size;
    isInitialized_ = true;
}

void ChannelManager::Shutdown() {
    ut::AutoInterruptLock lock;
    if (!isInitialized_) {
        return;
    }
    for (ChannelList::Iterator it = channels_.GetBeginIter(); it != channels_.GetEndIter();) {
        ChannelList::Iterator current = it++;
        current->Stop();
    }
    pool_.Destroy(memory_, memorySize_);
    isInitialized_ = false;
}

Channel* ChannelManager::Alloc() {
    Channel* channel = pool_.Alloc();
    channels_.PushBack(channel);
    return channel;
}

void ChannelManager::Free(Channel* channel) {
    channels_.Erase(channel);
    pool_.Free(channel);
}

void ChannelManager::UpdateAllChannel() {
    for (ChannelList::Iterator it = channels_.GetBeginIter(); it != channels_.GetEndIter();) {
        ChannelList::Iterator current = it++;
        current->Update(true);
    }
}

Channel::Channel() : isPaused_(false), isActive_(false), isAllocated_(false), voice_(NULL) {}

Channel::~Channel() {}

void Channel::InitParam(ChannelCallback callback, u32 callbackArg) {
    nextTrackChannel_ = NULL;
    callback_ = callback;
    callbackArg_ = callbackArg;
    waveCallback_ = NULL;
    wave_ = NULL;
    isPaused_ = false;
    isSweepAuto_ = true;
    isReleasePriorityFixed_ = false;
    ignoresRelease_ = false;
    length_ = 0;
    key_ = KEY_INIT;
    originalKey_ = KEY_INIT;
    startVolume_ = 1.0f;
    startPan_ = 0.0f;
    startSurroundPan_ = 0.0f;
    tune_ = 1.0f;
    userVolume_ = 1.0f;
    userPitch_ = 0.0f;
    userPitchRatio_ = 1.0f;
    userPan_ = 0.0f;
    userSurroundPan_ = 0.0f;
    userLpfFrequency_ = 0.0f;
    biquadType_ = 0;
    biquadValue_ = 0.0f;
    remoteFilter_ = 0;
    outputLines_ = OUTPUT_LINE_MAIN;
    mainOutVolume_ = 1.0f;
    mainSend_ = 0.0f;
    for (int i = 0; i < AUX_BUS_NUM; i++) {
        fxSends_[i] = 0.0f;
    }
    for (int i = 0; i < REMOTE_MAX; i++) {
        remoteOutVolumes_[i] = 1.0f;
    }
    silenceVolume_.InitValue(SILENCE_VOLUME_MAX);
    sweepPitch_ = 0.0f;
    sweepLength_ = 0;
    sweepCounter_ = 0;
    envelope_.Init();
    lfo_.GetParam().Init();
    lfoTarget_ = LFO_TARGET_PITCH;
    panMode_ = PAN_MODE_DUAL;
    panCurve_ = PAN_CURVE_SQRT;
    alternateAssign_ = 0;
}

void Channel::Update(bool isPeriodic) {
    if (!isActive_) {
        return;
    }
    if (isPaused_) {
        isPeriodic = false;
    }

    float wave = lfo_.GetValue();
    silenceVolume_.Update();
    float volume = 1.0f;
    volume *= startVolume_;
    volume *= userVolume_;
    volume *= silenceVolume_.GetValue() / static_cast<float>(SILENCE_VOLUME_MAX);
    float start = 1.0f;
    start *= Util::CalcVolumeRatio(envelope_.GetValue());
    if (lfoTarget_ == LFO_TARGET_VOLUME) {
        start *= Util::CalcVolumeRatio(wave * 6.0f);
    }
    if (envelope_.GetStatus() == EnvGenerator::STATUS_RELEASE) {
        if (callback_ != NULL) {
            if (start == 0.0f) {
                Stop();
                return;
            }
        } else {
            if (volume * start == 0.0f) {
                Stop();
                return;
            }
        }
    }

    float semitones = 0.0f;
    semitones += key_ - originalKey_;
    semitones += GetSweepValue();
    semitones += userPitch_;
    if (lfoTarget_ == LFO_TARGET_PITCH) {
        semitones += wave;
    }
    float pitchRatio = 1.0f;
    pitchRatio *= tune_;
    pitchRatio *= userPitchRatio_;
    float pitch = Util::CalcPitchRatio(semitones * 256.0f);
    pitch *= pitchRatio;

    float pan = 0.0f;
    pan += startPan_;
    pan += userPan_;
    if (lfoTarget_ == LFO_TARGET_PAN) {
        pan += wave;
    }
    float surroundPan = 0.0f;
    surroundPan += startSurroundPan_;
    surroundPan += userSurroundPan_;
    float lpfFrequency = 1.0f;
    lpfFrequency += userLpfFrequency_;
    int remoteFilter = 0;
    remoteFilter += remoteFilter_;
    float mainOutVolume = 1.0f;
    mainOutVolume *= mainOutVolume_;
    float mainSend = 0.0f;
    mainSend += mainSend_;
    float fxSends[AUX_BUS_NUM];
    for (int i = 0; i < AUX_BUS_NUM; i++) {
        fxSends[i] = 0.0f;
        fxSends[i] += fxSends_[i];
    }
    float remoteOutVolumes[REMOTE_MAX];
    for (int i = 0; i < REMOTE_MAX; i++) {
        remoteOutVolumes[i] = 1.0f;
        remoteOutVolumes[i] *= remoteOutVolumes_[i];
    }

    if (isPeriodic) {
        if (isSweepAuto_) {
            UpdateSweep(3);
        }
        lfo_.Update(3);
        envelope_.Update(3);
    }

    float nextWave = lfo_.GetValue();
    float target = 1.0f;
    target *= Util::CalcVolumeRatio(envelope_.GetValue());
    if (lfoTarget_ == LFO_TARGET_VOLUME) {
        target *= Util::CalcVolumeRatio(nextWave * 6.0f);
    }

    if (voice_ != NULL) {
        voice_->SetPanMode(panMode_);
        voice_->SetPanCurve(panCurve_);
        voice_->SetVolume(volume);
        voice_->SetVeVolume(target, start);
        voice_->SetPitch(pitch);
        voice_->SetPan(pan);
        voice_->SetSurroundPan(surroundPan);
        voice_->SetLpfFreq(lpfFrequency);
        voice_->SetBiquadFilter(biquadType_, biquadValue_);
        voice_->SetRemoteFilter(remoteFilter);
        voice_->SetOutputLine(outputLines_);
        voice_->SetMainOutVolume(mainOutVolume);
        voice_->SetMainSend(mainSend);
        for (int i = 0; i < AUX_BUS_NUM; i++) {
            voice_->SetFxSend(static_cast<AuxBus>(i), fxSends[i]);
        }
        for (int i = 0; i < REMOTE_MAX; i++) {
            voice_->SetRemoteOutVolume(i, remoteOutVolumes[i]);
        }
    }
}

void Channel::Start(const WaveInfo& wave, int length, u32 offset) {
    length_ = length;
    lfo_.Reset();
    envelope_.Reset();
    sweepCounter_ = 0;
    voice_->Setup(wave, offset);
    voice_->Start();
    isActive_ = true;
}

void Channel::Release() {
    if (envelope_.GetStatus() != EnvGenerator::STATUS_RELEASE) {
        if (voice_ != NULL && !isReleasePriorityFixed_) {
            voice_->SetPriority(PRIORITY_RELEASE);
        }
        envelope_.SetStatus(EnvGenerator::STATUS_RELEASE);
    }
    isPaused_ = false;
}

void Channel::NoteOff() {
    if (!ignoresRelease_) {
        Release();
    }
}

void Channel::Stop() {
    if (voice_ == NULL) {
        return;
    }
    voice_->Stop();
    voice_->Free();
    voice_ = NULL;
    isPaused_ = false;
    isActive_ = false;
    if (callback_ != NULL) {
        callback_(this, CALLBACK_STATUS_STOPPED, callbackArg_);
    }
    if (waveCallback_ != NULL) {
        waveCallback_->ReleaseWaveInfo(wave_);
    }
    if (isAllocated_) {
        isAllocated_ = false;
        ChannelManager::GetInstance().Free(this);
    }
}

void Channel::UpdateSweep(int count) {
    sweepCounter_ += count;
    if (sweepCounter_ > sweepLength_) {
        sweepCounter_ = sweepLength_;
    }
}

void Channel::SetSweepParam(float pitch, int time, bool isAuto) {
    sweepPitch_ = pitch;
    sweepLength_ = time;
    isSweepAuto_ = isAuto;
    sweepCounter_ = 0;
}

float Channel::GetSweepValue() const {
    if (sweepPitch_ == 0.0f) {
        return 0.0f;
    }
    if (sweepCounter_ >= sweepLength_) {
        return 0.0f;
    }
    float pitch = sweepPitch_ * (sweepLength_ - sweepCounter_);
    pitch /= sweepLength_;
    return pitch;
}

void Channel::SetBiquadFilter(int type, float value) {
    biquadType_ = type;
    biquadValue_ = value;
}

void Channel::VoiceCallbackFunc(Voice* voice, Voice::VoiceCallbackStatus voiceStatus, void* arg) {
    ChannelCallbackStatus status;
    switch (voiceStatus) {
    case Voice::CALLBACK_STATUS_FINISH_WAVE:
        status = CALLBACK_STATUS_FINISH;
        voice->Free();
        break;
    case Voice::CALLBACK_STATUS_CANCEL:
        status = CALLBACK_STATUS_CANCEL;
        voice->Free();
        break;
    case Voice::CALLBACK_STATUS_DROP_VOICE:
        status = CALLBACK_STATUS_DROP;
        break;
    case Voice::CALLBACK_STATUS_DROP_DSP:
        status = CALLBACK_STATUS_DROP;
        break;
    }

    Channel* channel = static_cast<Channel*>(arg);
    if (channel->callback_ != NULL) {
        channel->callback_(channel, status, channel->callbackArg_);
    }
    if (channel->waveCallback_ != NULL) {
        channel->waveCallback_->ReleaseWaveInfo(channel->wave_);
    }
    channel->voice_ = NULL;
    channel->isPaused_ = false;
    channel->isActive_ = false;
    channel->isAllocated_ = false;
    ChannelManager::GetInstance().Free(channel);
}

Channel* Channel::AllocChannel(int channelCount, int outCount, int priority, ChannelCallback callback,
                               u32 callbackArg) {
    Channel* channel = ChannelManager::GetInstance().Alloc();
    if (channel == NULL) {
        return NULL;
    }
    channel->isAllocated_ = true;
    Voice* voice =
        VoiceManager::GetInstance().AllocVoice(channelCount, outCount, priority, VoiceCallbackFunc, channel);
    if (voice == NULL) {
        ChannelManager::GetInstance().Free(channel);
        return NULL;
    }
    channel->voice_ = voice;
    channel->InitParam(callback, callbackArg);
    return channel;
}

void Channel::FreeChannel(Channel* channel) {
    if (channel == NULL) {
        return;
    }
    channel->callback_ = NULL;
    channel->callbackArg_ = 0;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
