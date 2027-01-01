#include "nw4r/snd_wavesound.h"

namespace nw4r {
namespace snd {
namespace detail {

WsdPlayer::WsdPlayer() : isActive_(false) {}

void WsdPlayer::InitParam(int outCount, const WsdCallback* callback, u32 callbackArg) {
    BasicPlayer::InitParam();
    isStarted_ = false;
    isPaused_ = false;
    isReleasePriorityFixed_ = false;
    panRange_ = 1.0f;
    outCount_ = outCount;
    priority_ = PRIORITY_DEFAULT;
    callback_ = callback;
    callbackArg_ = callbackArg;
    file_ = NULL;
    index_ = -1;
    info_.pitch = 1.0f;
    info_.pan = 64;
    info_.surroundPan = 0;
    info_.fxSendA = 0;
    info_.fxSendB = 0;
    info_.fxSendC = 0;
    info_.mainSend = 127;
    lfo_.Init();
    isWavePlaying_ = false;
    channel_ = NULL;
}

bool WsdPlayer::Prepare(const void* file, int index, StartOffsetType startType, int startOffset, int outCount,
                        const WsdCallback* callback, u32 callbackArg) {
    SoundThread::AutoLock lock;
    if (isActive_) {
        FinishPlayer();
    }
    InitParam(outCount, callback, callbackArg);
    file_ = file;
    index_ = index;
    startType_ = startType;
    startOffset_ = startOffset;
    DisposeCallbackManager::GetInstance().RegisterDisposeCallback(this);
    isActive_ = true;
    return true;
}

bool WsdPlayer::Start() {
    SoundThread::AutoLock lock;
    SoundThread::GetInstance().RegisterPlayerCallback(this);
    isStarted_ = true;
    return true;
}

void WsdPlayer::Stop() {
    SoundThread::AutoLock lock;
    FinishPlayer();
}

void WsdPlayer::Pause(bool pause) {
    SoundThread::AutoLock lock;
    isPaused_ = static_cast<u8>(pause);
    if (IsChannelActive() && pause != channel_->IsPause()) {
        channel_->Pause(pause);
    }
}

void WsdPlayer::SetChannelPriority(int priority) {
    priority_ = priority;
}

void WsdPlayer::SetReleasePriorityFix(bool fix) {
    isReleasePriorityFixed_ = fix;
}

void WsdPlayer::InvalidateData(const void* start, const void* end) {
    SoundThread::AutoLock lock;
    if (isActive_) {
        const void* file = GetWsdDataAddress();
        if (start <= file && file <= end) {
            FinishPlayer();
        }
    }
}

bool WsdPlayer::ReadWsdDataInfo(WsdDataInfo* info) const {
    SoundThread::AutoLock lock;
    WaveSoundInfo soundInfo;
    WaveSoundNoteInfo noteInfo;
    WaveInfo wave;
    bool isOk = callback_->GetWaveSoundData(&soundInfo, &noteInfo, &wave, file_, index_, 0, callbackArg_);
    if (isOk) {
        info->isLoop = wave.isLoop != false;
        info->sampleRate = wave.sampleRate;
        info->loopStart = wave.loopStart;
        info->loopEnd = wave.loopEnd;
    }
    return isOk;
}

void WsdPlayer::FinishPlayer() {
    SoundThread::AutoLock lock;
    if (isStarted_) {
        SoundThread::GetInstance().UnregisterPlayerCallback(this);
        isStarted_ = false;
    }
    if (isActive_) {
        DisposeCallbackManager::GetInstance().UnregisterDisposeCallback(this);
        isActive_ = false;
    }
    CloseChannel();
}

u32 WsdPlayer::GetPlaySamplePosition() const {
    SoundThread::AutoLock lock;
    if (channel_ == NULL) {
        return -1;
    }
    return channel_->GetVoice()->GetCurrentPlayingSample();
}

void WsdPlayer::Update() {
    SoundThread::AutoLock lock;
    if (!isActive_) {
        return;
    }
    if (!isStarted_) {
        return;
    }
    if (!isPaused_) {
        if (isWavePlaying_ && channel_ == NULL) {
            FinishPlayer();
            return;
        }
        if (!isWavePlaying_ && !StartChannel(callback_, callbackArg_)) {
            FinishPlayer();
            return;
        }
    }
    UpdateChannel();
}

bool WsdPlayer::StartChannel(const WsdCallback* callback, u32 callbackArg) {
    SoundThread::AutoLock lock;
    int priority = PRIORITY_DEFAULT + GetChannelPriority();
    WaveInfo wave;
    WaveSoundNoteInfo noteInfo;
    bool isOk = callback->GetWaveSoundData(&info_, &noteInfo, &wave, file_, index_, 0, callbackArg);
    if (!isOk) {
        return false;
    }

    u32 startSample;
    if (startType_ == START_OFFSET_TYPE_SAMPLE) {
        startSample = startOffset_;
    } else if (startType_ == START_OFFSET_TYPE_MILLISEC) {
        startSample = static_cast<s64>(startOffset_) * wave.sampleRate / 1000;
    }
    if (startSample > wave.loopEnd) {
        return false;
    }

    Channel* channel = Channel::AllocChannel(ut::Min<int>(wave.channelCount, CHANNEL_MAX), GetVoiceOutCount(),
                                             priority, ChannelCallbackFunc, reinterpret_cast<u32>(this));
    if (channel == NULL) {
        return false;
    }
    channel->SetAttack(noteInfo.attack);
    channel->SetHold(noteInfo.hold);
    channel->SetDecay(noteInfo.decay);
    channel->SetSustain(noteInfo.sustain);
    channel->SetRelease(noteInfo.release);
    channel->SetReleasePriorityFix(isReleasePriorityFixed_);
    channel->Start(wave, -1, startSample);
    channel_ = channel;
    isWavePlaying_ = true;
    return true;
}

void WsdPlayer::CloseChannel() {
    SoundThread::AutoLock lock;
    if (IsChannelActive()) {
        UpdateChannel();
        channel_->Release();
    }
    if (channel_ != NULL) {
        Channel::FreeChannel(channel_);
    }
    channel_ = NULL;
}

void WsdPlayer::UpdateChannel() {
    SoundThread::AutoLock lock;
    if (channel_ == NULL) {
        return;
    }

    float volume = 1.0f;
    volume *= GetVolume();
    float pitchRatio = 1.0f;
    pitchRatio *= GetPitch();
    pitchRatio *= info_.pitch;
    float pan = 0.0f;
    if (info_.pan <= 1) {
        pan += (info_.pan - 63) / 63.0f;
    } else {
        pan += (info_.pan - 64) / 63.0f;
    }
    pan *= GetPanRange();
    pan += GetPan();
    float surroundPan = 0.0f;
    if (info_.surroundPan <= 1) {
        surroundPan += (info_.surroundPan + 1) / 63.0f;
    } else {
        surroundPan += info_.surroundPan / 63.0f;
    }
    surroundPan += info_.surroundPan / 64.0f; // Again
    surroundPan += GetSurroundPan();
    float lpfFrequency = 0.0f;
    lpfFrequency += GetLpfFreq();
    int biquadType = GetBiquadType();
    float biquadValue = GetBiquadValue();
    int remoteFilter = 0;
    remoteFilter += GetRemoteFilter();
    float mainSend = 0.0f;
    mainSend += info_.mainSend / 127.0f - 1.0f;
    mainSend += GetMainSend();
    float fxSends[AUX_BUS_NUM];
    u8 infoSends[AUX_BUS_NUM];
    infoSends[AUX_A] = info_.fxSendA;
    infoSends[AUX_B] = info_.fxSendB;
    infoSends[AUX_C] = info_.fxSendC;
    for (int i = 0; i < AUX_BUS_NUM; i++) {
        fxSends[i] = 0.0f;
        fxSends[i] += infoSends[i] / 127.0f;
        fxSends[i] += GetFxSend(static_cast<AuxBus>(i));
    }

    channel_->SetPanMode(GetPanMode());
    channel_->SetPanCurve(GetPanCurve());
    channel_->SetUserVolume(volume);
    channel_->SetUserPitchRatio(pitchRatio);
    channel_->SetUserPan(pan);
    channel_->SetUserSurroundPan(surroundPan);
    channel_->SetUserLpfFreq(lpfFrequency);
    channel_->SetBiquadFilter(biquadType, biquadValue);
    channel_->SetRemoteFilter(remoteFilter);
    channel_->SetOutputLine(GetOutputLine());
    channel_->SetMainOutVolume(GetMainOutVolume());
    channel_->SetMainSend(mainSend);
    for (int i = 0; i < AUX_BUS_NUM; i++) {
        AuxBus bus = static_cast<AuxBus>(i);
        channel_->SetFxSend(bus, fxSends[i]);
    }
    for (int i = 0; i < REMOTE_MAX; i++) {
        channel_->SetRemoteOutVolume(i, GetRemoteOutVolume(i));
    }
    for (int i = 0; i < outCount_; i++) {
        channel_->SetVoiceOutParam(i, GetVoiceOutParam(i));
    }
    channel_->SetLfoParam(lfo_);
}

void WsdPlayer::ChannelCallbackFunc(Channel* channel, Channel::ChannelCallbackStatus status, u32 arg) {
    SoundThread::AutoLock lock;
    WsdPlayer* player = reinterpret_cast<WsdPlayer*>(arg);
    if (status == Channel::CALLBACK_STATUS_FINISH) {
        Channel::FreeChannel(channel);
    }
    player->channel_ = NULL;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
