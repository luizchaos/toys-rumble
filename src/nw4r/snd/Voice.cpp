#include "nw4r/snd_voice.h"

namespace nw4r {
namespace snd {
namespace detail {

inline u16 CalcMixVolume(float volume) {
    if (volume <= 0.0f) {
        return 0;
    }
    return ut::Min<u32>(0xFFFF, AX_MAX_VOLUME * volume);
}

const float Voice::SEND_MAX = 1.0f;
const float Voice::SEND_MIN = 0.0f;
const float Voice::BIQUAD_VALUE_MAX = 1.0f;
const float Voice::BIQUAD_VALUE_MIN = 0.0f;
const float Voice::PAN_CENTER = 0.0f;
const float Voice::PAN_RIGHT = 1.0f;
const float Voice::PAN_LEFT = -1.0f;
const float Voice::VOLUME_MAX = 1.0f;
const float Voice::VOLUME_MIN = 0.0f;

Voice::Voice() : callback_(NULL), isActive_(false), isStarting_(false), isStarted_(false), isPaused_(false), sync_(0) {
    for (int channel = 0; channel < CHANNEL_MAX; channel++) {
        for (int out = 0; out < OUT_MAX; out++) {
            voices_[channel][out] = NULL;
        }
    }
}

Voice::~Voice() {
    for (int channel = 0; channel < CHANNEL_MAX; channel++) {
        for (int out = 0; out < OUT_MAX; out++) {
            if (AxVoice* voice = voices_[channel][out]) {
                AxVoiceManager::GetInstance().FreeAxVoice(voice);
            }
        }
    }
}

void Voice::InitParam(int channelCount, int outCount, VoiceCallback callback, void* callbackArg) {
    channelCount_ = channelCount;
    outCount_ = outCount;
    callback_ = callback;
    callbackArg_ = callbackArg;
    sync_ = 0;
    isPaused_ = false;
    isPausing_ = false;
    isStarted_ = false;
    isOutPitchDisabled_ = false;
    volume_ = 1.0f;
    startVolume_ = 0.0f;
    targetVolume_ = 1.0f;
    lpfFrequency_ = 1.0f;
    biquadType_ = 0;
    biquadValue_ = 0.0f;
    pan_ = 0.0f;
    surroundPan_ = 0.0f;
    outputLines_ = OUTPUT_LINE_MAIN;
    mainOutVolume_ = 1.0f;
    mainSend_ = 1.0f;
    for (int i = 0; i < AUX_BUS_NUM; i++) {
        fxSends_[i] = 0.0f;
    }
    for (int i = 0; i < REMOTE_MAX; i++) {
        remoteOutVolumes_[i] = 1.0f;
    }
    pitch_ = 1.0f;
    remoteFilter_ = 0;
    panMode_ = PAN_MODE_DUAL;
    panCurve_ = PAN_CURVE_SQRT;
}

void Voice::StopFinished() {
    if (isActive_ && isStarted_ && IsPlayFinished()) {
        if (callback_ != NULL) {
            callback_(this, CALLBACK_STATUS_FINISH_WAVE, callbackArg_);
        }
        isStarted_ = false;
        isStarting_ = false;
    }
}

void Voice::Calc() {
    if (!isStarting_) {
        return;
    }
    if (sync_ & SYNC_AX_SRC) {
        CalcAxSrc(false);
        sync_ &= ~SYNC_AX_SRC;
    }
    if (sync_ & SYNC_AX_VE) {
        CalcAxVe();
        sync_ &= ~SYNC_AX_VE;
    }
    if (sync_ & SYNC_AX_MIX) {
        bool needsUpdate = CalcAxMix();
        if (!needsUpdate) {
            sync_ &= ~SYNC_AX_MIX;
        }
    }
    if (sync_ & SYNC_AX_LPF) {
        CalcAxLpf();
        sync_ &= ~SYNC_AX_LPF;
    }
    if (sync_ & SYNC_AX_BIQUAD) {
        CalcAxBiquadFilter();
        sync_ &= ~SYNC_AX_BIQUAD;
    }
    if (sync_ & SYNC_AX_REMOTE) {
        CalcAxRemoteFilter();
        sync_ &= ~SYNC_AX_REMOTE;
    }
}

void Voice::Update() {
    ut::AutoInterruptLock lock;
    if (!isActive_) {
        return;
    }

    enum {
        CHANGE_NONE,
        CHANGE_RUN,
        CHANGE_STOP,
    } change = CHANGE_NONE;
    if (sync_ & SYNC_AX_SRC_INITIAL && isStarting_ && !isStarted_) {
        CalcAxSrc(true);
        change = CHANGE_RUN;
        isStarted_ = true;
        sync_ &= ~SYNC_AX_SRC_INITIAL;
        sync_ &= ~SYNC_AX_SRC;
    }
    if (isStarted_) {
        if (sync_ & SYNC_AX_VOICE && isStarting_) {
            if (isPaused_) {
                isPausing_ = true;
                change = CHANGE_STOP;
            } else {
                isPausing_ = false;
                change = CHANGE_RUN;
            }
            sync_ &= ~SYNC_AX_VOICE;
        }
        SyncAxVoice();
    }
    switch (change) {
    case CHANGE_RUN:
        RunAllAxVoice();
        break;
    case CHANGE_STOP:
        StopAllAxVoice();
        break;
    }
}

bool Voice::Acquire(int channelCount, int outCount, int priority, VoiceCallback callback, void* callbackArg) {
    channelCount = ut::Clamp(channelCount, 1, static_cast<int>(CHANNEL_MAX));
    outCount = ut::Clamp(outCount, 1, static_cast<int>(OUT_MAX));

    ut::AutoInterruptLock lock;
    u32 axPriority = priority == PRIORITY_MAX ? AX_PRIORITY_MAX : 16;
    int count = channelCount * outCount;
    AxVoice* voices[CHANNEL_MAX * OUT_MAX];
    for (int i = 0; i < count; i++) {
        AxVoice* voice = NULL;
        voice = AxVoiceManager::GetInstance().AcquireAxVoice(axPriority, AxVoiceCallbackFunc, this);
        if (voice == NULL) {
            // Only takes the place of other voices if that is enough
            int missing = count - i;
            const LinkList& others = VoiceManager::GetInstance().GetVoiceList();
            for (LinkList::ConstIterator it = others.GetBeginIter(); it != others.GetEndIter(); ++it) {
                if (priority < it->GetPriority()) {
                    break;
                }
                missing -= it->GetAxVoiceCount();
                if (missing <= 0) {
                    break;
                }
            }
            if (missing > 0) {
                for (int j = 0; j < i; j++) {
                    AxVoiceManager::GetInstance().FreeAxVoice(voices[j]);
                }
                return false;
            }
            u32 newPriority = axPriority == AX_PRIORITY_MAX ? AX_PRIORITY_MAX : 17;
            voice = AxVoiceManager::GetInstance().AcquireAxVoice(newPriority, AxVoiceCallbackFunc, this);
        }
        if (voice == NULL) {
            for (int j = 0; j < i; j++) {
                AxVoiceManager::GetInstance().FreeAxVoice(voices[j]);
            }
            return false;
        }
        voices[i] = voice;
    }

    int index = 0;
    for (int channel = 0; channel < channelCount; channel++) {
        for (int out = 0; out < outCount; out++) {
            voices[index]->SetPriority(axPriority);
            voices_[channel][out] = voices[index];
            index++;
        }
    }
    InitParam(channelCount, outCount, callback, callbackArg);
    isActive_ = true;
    return true;
}

void Voice::Free() {
    ut::AutoInterruptLock lock;
    if (!isActive_) {
        return;
    }
    for (int channel = 0; channel < channelCount_; channel++) {
        for (int out = 0; out < outCount_; out++) {
            if (AxVoice* voice = voices_[channel][out]) {
                AxVoiceManager::GetInstance().FreeAxVoice(voice);
                voices_[channel][out] = NULL;
            }
        }
    }
    channelCount_ = 0;
    VoiceManager::GetInstance().FreeVoice(this);
    isActive_ = false;
}

void Voice::Setup(const WaveInfo& wave, u32 offset) {
    int sampleRate = wave.sampleRate;
    for (int channel = 0; channel < channelCount_; channel++) {
        if (voices_[channel][0] == NULL) {
            continue;
        }
        void* data = wave.channels[channel].data;
        AdpcmParam adpcm;
        if (wave.format == SAMPLE_FORMAT_DSP_ADPCM) {
            adpcm = wave.channels[channel].adpcmParam;
            AxVoice::CalcOffsetAdpcmParam(&adpcm.predScale, &adpcm.yn1, &adpcm.yn2, offset, data, adpcm);
        }
        for (int out = 0; out < outCount_; out++) {
            AxVoice* voice = voices_[channel][out];
            if (voice == NULL) {
                continue;
            }
            voice->Setup(wave.channels[channel].data, wave.format, sampleRate);
            voice->SetAddr(wave.isLoop, data, offset, wave.loopStart, wave.loopEnd);
            if (wave.format == SAMPLE_FORMAT_DSP_ADPCM) {
                voice->SetAdpcm(&adpcm);
                voice->SetAdpcmLoop(&wave.channels[channel].adpcmLoopParam);
            }
            voice->SetSrcType(AxVoice::SRC_4TAP_AUTO, pitch_);
            voice->SetVoiceType(AxVoice::VOICE_TYPE_NORMAL);
        }
    }
    for (int out = 0; out < outCount_; out++) {
        outs_[out].volume = 1.0f;
        outs_[out].pitch = 1.0f;
        outs_[out].pan = 0.0f;
        outs_[out].surroundPan = 0.0f;
        outs_[out].fxSend = 0.0f;
        outs_[out].lpf = 0.0f;
    }
    isPaused_ = false;
    isPausing_ = false;
    isStarting_ = false;
    isStarted_ = false;
    sync_ |= SYNC_AX_MIX;
    sync_ |= SYNC_AX_VE;
    sync_ |= SYNC_AX_LPF;
}

void Voice::Start() {
    isStarting_ = true;
    isPaused_ = false;
    sync_ |= SYNC_AX_SRC_INITIAL;
}

void Voice::Stop() {
    if (isStarted_) {
        StopAllAxVoice();
        isStarted_ = false;
    }
    isPausing_ = false;
    isPaused_ = false;
    isStarting_ = false;
}

void Voice::Pause(bool pause) {
    if (isPaused_ != pause) {
        isPaused_ = pause;
        sync_ |= SYNC_AX_VOICE;
    }
}

SampleFormat Voice::GetFormat() const {
    if (IsActive()) {
        return voices_[0][0]->GetFormat();
    }
    return SAMPLE_FORMAT_PCM_S16;
}

void Voice::SetVolume(float volume) {
    if (volume < 0.0f) {
        volume = 0.0f;
    }
    if (volume != volume_) {
        volume_ = volume;
        sync_ |= SYNC_AX_VE;
    }
}

void Voice::SetVeVolume(float volume, float startVolume) {
    if (volume < 0.0f) {
        volume = 0.0f;
    }
    if (startVolume < 0.0f) {
        startVolume = 0.0f;
    }
    // Never happens
    if (startVolume < 0.0f) {
        if (volume == targetVolume_) {
            return;
        }
        targetVolume_ = volume;
        sync_ |= SYNC_AX_VE;
        return;
    }
    if (startVolume != startVolume_ || volume != targetVolume_) {
        startVolume_ = startVolume;
        targetVolume_ = volume;
        sync_ |= SYNC_AX_VE;
    }
}

void Voice::SetPitch(float pitch) {
    if (pitch != pitch_) {
        pitch_ = pitch;
        sync_ |= SYNC_AX_SRC;
    }
}

void Voice::SetPanMode(PanMode mode) {
    if (mode != panMode_) {
        panMode_ = mode;
        sync_ |= SYNC_AX_MIX;
    }
}

void Voice::SetPanCurve(PanCurve curve) {
    if (curve != panCurve_) {
        panCurve_ = curve;
        sync_ |= SYNC_AX_MIX;
    }
}

void Voice::SetPan(float pan) {
    if (pan != pan_) {
        pan_ = pan;
        sync_ |= SYNC_AX_MIX;
    }
}

void Voice::SetSurroundPan(float pan) {
    if (pan != surroundPan_) {
        surroundPan_ = pan;
        sync_ |= SYNC_AX_MIX;
    }
}

void Voice::SetLpfFreq(float frequency) {
    if (frequency != lpfFrequency_) {
        lpfFrequency_ = frequency;
        sync_ |= SYNC_AX_LPF;
    }
}

void Voice::SetBiquadFilter(int type, float value) {
    value = ut::Clamp(value, BIQUAD_VALUE_MIN, BIQUAD_VALUE_MAX);
    bool isChanged = false;
    if (type != biquadType_) {
        biquadType_ = type;
        isChanged = true;
    }
    if (value != biquadValue_) {
        biquadValue_ = value;
        isChanged = true;
    }
    if (isChanged) {
        sync_ |= SYNC_AX_BIQUAD;
    }
}

void Voice::SetRemoteFilter(int filter) {
    filter = ut::Clamp(filter, 0, static_cast<int>(REMOTE_FILTER_MAX));
    if (filter != remoteFilter_) {
        remoteFilter_ = filter;
        sync_ |= SYNC_AX_REMOTE;
    }
}

void Voice::SetOutputLine(int lines) {
    if (lines != outputLines_) {
        outputLines_ = lines;
        sync_ |= SYNC_AX_MIX;
    }
}

void Voice::SetMainOutVolume(float volume) {
    if (volume < 0.0f) {
        volume = 0.0f;
    }
    if (volume != mainOutVolume_) {
        mainOutVolume_ = volume;
        sync_ |= SYNC_AX_MIX;
    }
}

void Voice::SetMainSend(float send) {
    send += 1.0f;
    if (send < SEND_MIN) {
        send = SEND_MIN;
    }
    if (send != mainSend_) {
        mainSend_ = send;
        sync_ |= SYNC_AX_MIX;
    }
}

void Voice::SetFxSend(AuxBus bus, float send) {
    if (send < SEND_MIN) {
        send = SEND_MIN;
    }
    if (send != fxSends_[bus]) {
        fxSends_[bus] = send;
        sync_ |= SYNC_AX_MIX;
    }
}

void Voice::SetRemoteOutVolume(int remote, float volume) {
    if (volume < 0.0f) {
        volume = 0.0f;
    }
    if (remoteOutVolumes_[remote] == volume) {
        return;
    }
    remoteOutVolumes_[remote] = volume;
    sync_ |= SYNC_AX_MIX;
}

void Voice::SetVoiceOutParam(int out, const VoiceOutParam& param) {
    outs_[out] = param;
    sync_ |= SYNC_AX_SRC | SYNC_AX_VE | SYNC_AX_MIX | SYNC_AX_LPF;
}

void Voice::SetPriority(int priority) {
    priority_ = priority;
    VoiceManager::GetInstance().ChangeVoicePriority(this);
    if (priority_ != AX_PRIORITY_MIN) {
        return;
    }
    for (int channel = 0; channel < channelCount_; channel++) {
        for (int out = 0; out < outCount_; out++) {
            if (AxVoice* voice = voices_[channel][out]) {
                voice->SetPriority(15);
            }
        }
    }
}

void Voice::UpdateVoicesPriority() {
    if (priority_ == AX_PRIORITY_MIN) {
        return;
    }
    for (int channel = 0; channel < channelCount_; channel++) {
        for (int out = 0; out < outCount_; out++) {
            if (AxVoice* voice = voices_[channel][out]) {
                voice->SetPriority(16);
            }
        }
    }
}

void Voice::SetAdpcmLoop(int channel, const AdpcmLoopParam* param) {
    for (int out = 0; out < outCount_; out++) {
        if (AxVoice* voice = voices_[channel][out]) {
            voice->SetAdpcmLoop(param);
        }
    }
}

u32 Voice::GetCurrentPlayingSample() const {
    if (IsActive()) {
        return voices_[0][0]->GetCurrentPlayingSample();
    }
    return 0;
}

void Voice::SetLoopStart(int channel, const void* base, u32 samples) {
    for (int out = 0; out < outCount_; out++) {
        if (AxVoice* voice = voices_[channel][out]) {
            voice->SetLoopStart(base, samples);
        }
    }
}

void Voice::SetLoopEnd(int channel, const void* base, u32 samples) {
    for (int out = 0; out < outCount_; out++) {
        if (AxVoice* voice = voices_[channel][out]) {
            voice->SetLoopEnd(base, samples);
        }
    }
}

void Voice::SetLoopFlag(bool isLoop) {
    for (int channel = 0; channel < channelCount_; channel++) {
        for (int out = 0; out < outCount_; out++) {
            if (AxVoice* voice = voices_[channel][out]) {
                voice->SetLoopFlag(isLoop);
            }
        }
    }
}

void Voice::StopAtPoint(int channel, const void* base, u32 samples) {
    for (int out = 0; out < outCount_; out++) {
        if (AxVoice* voice = voices_[channel][out]) {
            voice->StopAtPoint(base, samples);
        }
    }
}

void Voice::SetVoiceType(AxVoice::VoiceType type) {
    for (int channel = 0; channel < channelCount_; channel++) {
        for (int out = 0; out < outCount_; out++) {
            if (AxVoice* voice = voices_[channel][out]) {
                voice->SetVoiceType(type);
            }
        }
    }
}

void Voice::CalcAxSrc(bool isFirst) {
    for (int out = 0; out < outCount_; out++) {
        float ratio = pitch_;
        if (!isOutPitchDisabled_) {
            ratio *= outs_[out].pitch;
        }
        for (int channel = 0; channel < channelCount_; channel++) {
            if (AxVoice* voice = voices_[channel][out]) {
                voice->SetSrc(ratio, isFirst);
            }
        }
    }
}

void Voice::CalcAxVe() {
    float baseVolume = 1.0f;
    baseVolume *= volume_;
    baseVolume *= AxManager::GetInstance().GetOutputVolume();
    for (int out = 0; out < outCount_; out++) {
        float volume = baseVolume * outs_[out].volume;
        float target = volume * targetVolume_;
        float start = volume * startVolume_;
        for (int channel = 0; channel < channelCount_; channel++) {
            if (AxVoice* voice = voices_[channel][out]) {
                voice->SetVe(target, start);
            }
        }
    }
}

bool Voice::CalcAxMix() {
    bool needsUpdate = false;
    AxVoice::MixParam mix;
    AxVoice::RemoteMixParam remoteMix;
    for (int channel = 0; channel < channelCount_; channel++) {
        for (int out = 0; out < outCount_; out++) {
            if (AxVoice* voice = voices_[channel][out]) {
                CalcMixParam(channel, out, &mix, &remoteMix);
                needsUpdate |= voice->SetMix(mix);
                if (outputLines_ == 0 || outputLines_ == OUTPUT_LINE_MAIN) {
                    voice->EnableRemote(false);
                } else {
                    voice->EnableRemote(true);
                    voice->SetRmtMix(remoteMix);
                }
            }
        }
    }
    return needsUpdate;
}

void Voice::CalcAxLpf() {
    for (int out = 0; out < outCount_; out++) {
        int frequency = Util::CalcLpfFreq(lpfFrequency_ + outs_[out].lpf);
        for (int channel = 0; channel < channelCount_; channel++) {
            if (AxVoice* voice = voices_[channel][out]) {
                voice->SetLpf(frequency);
            }
        }
    }
}

void Voice::CalcAxBiquadFilter() {
    for (int out = 0; out < outCount_; out++) {
        for (int channel = 0; channel < channelCount_; channel++) {
            if (AxVoice* voice = voices_[channel][out]) {
                voice->SetBiquad(biquadType_, biquadValue_);
            }
        }
    }
}

void Voice::CalcAxRemoteFilter() {
    for (int out = 0; out < outCount_; out++) {
        for (int channel = 0; channel < channelCount_; channel++) {
            if (AxVoice* voice = voices_[channel][out]) {
                voice->SetRemoteFilter(remoteFilter_);
            }
        }
    }
}

void Voice::SyncAxVoice() {
    for (int channel = 0; channel < channelCount_; channel++) {
        for (int out = 0; out < outCount_; out++) {
            if (voices_[channel][out] != NULL) {
                voices_[channel][out]->Sync();
            }
        }
    }
}

void Voice::ResetDelta() {
    for (int out = 0; out < outCount_; out++) {
        for (int channel = 0; channel < channelCount_; channel++) {
            if (AxVoice* voice = voices_[channel][out]) {
                voice->ResetDelta();
            }
        }
    }
}

void Voice::AxVoiceCallbackFunc(AxVoice* dropped, AxVoice::AxVoiceCallbackStatus axStatus, void* arg) {
    Voice* voice = static_cast<Voice*>(arg);
    VoiceCallbackStatus status;
    bool isDropped = false;
    switch (axStatus) {
    case AxVoice::CALLBACK_STATUS_CANCEL:
        status = CALLBACK_STATUS_CANCEL;
        break;
    case AxVoice::CALLBACK_STATUS_DROP_DSP:
        status = CALLBACK_STATUS_DROP_DSP;
        isDropped = true;
        break;
    }

    // Without one of its AxVoices, the whole voice ends
    for (int channel = 0; channel < voice->channelCount_; channel++) {
        for (int out = 0; out < voice->outCount_; out++) {
            AxVoice* axVoice = voice->voices_[channel][out];
            if (axVoice == NULL) {
                continue;
            }
            if (axVoice == dropped) {
                if (!isDropped) {
                    AxVoiceManager::GetInstance().FreeAxVoice(axVoice);
                }
            } else {
                axVoice->Stop();
                AxVoiceManager::GetInstance().FreeAxVoice(axVoice);
            }
            voice->voices_[channel][out] = NULL;
        }
    }
    voice->isPaused_ = false;
    voice->isStarting_ = false;
    voice->channelCount_ = 0;
    if (isDropped) {
        voice->Free();
    }
    if (voice->callback_ != NULL) {
        voice->callback_(voice, status, voice->callbackArg_);
    }
}

void Voice::TransformDpl2Pan(float* outPan, float* outSurroundPan, float pan, float surroundPan) {
    surroundPan -= 1.0f;
    if (ut::Abs(pan) <= ut::Abs(surroundPan)) {
        if (surroundPan <= 0.0f) {
            *outPan = pan;
            *outSurroundPan = -0.12f + 0.88f * surroundPan;
        } else {
            *outPan = 0.5f * pan;
            *outSurroundPan = -0.12f + 1.12f * surroundPan;
        }
    } else if (pan >= 0.0f) {
        if (surroundPan <= 0.0f) {
            *outPan = (0.85f + (1.0f - 0.85f) * (-surroundPan / pan)) * ut::Abs(pan);
            *outSurroundPan = -0.12f + (2.0f * surroundPan + 0.88f * pan);
        } else {
            *outPan = (0.85f + (1.0f - 0.65f) * (-surroundPan / pan)) * ut::Abs(pan);
            *outSurroundPan = -0.12f + 1.12f * pan;
        }
    } else {
        if (surroundPan <= 0.0f) {
            *outPan = ((1.0f - 0.85f) * (-surroundPan / pan) - 0.85f) * ut::Abs(pan);
            *outSurroundPan = -0.12f + (2.0f * surroundPan - 1.12f * pan);
        } else {
            *outPan = ((1.0f - 0.65f) * (-surroundPan / pan) - 0.85f) * ut::Abs(pan);
            *outSurroundPan = -0.12f + 1.12f * -pan;
        }
    }
    *outSurroundPan += 1.0f;
}

void Voice::CalcMixParam(int channel, int out, AxVoice::MixParam* mix, AxVoice::RemoteMixParam* remoteMix) {
    float mainVolume = 0.0f;
    float mainSend = 0.0f;
    float sendA = 0.0f;
    float sendB = 0.0f;
    float sendC = 0.0f;
    if (outputLines_ & OUTPUT_LINE_MAIN) {
        mainVolume = mainOutVolume_;
        mainSend = mainSend_;
        sendA = fxSends_[AUX_A] + outs_[out].fxSend;
        if (sendA < SEND_MIN) {
            sendA = SEND_MIN;
        }
        sendB = fxSends_[AUX_B];
        sendC = fxSends_[AUX_C];
    }
    float main = mainVolume * ut::Clamp(mainSend, 0.0f, 1.0f);
    float auxA = mainVolume * ut::Clamp(sendA, 0.0f, 1.0f);
    float auxB = mainVolume * ut::Clamp(sendB, 0.0f, 1.0f);
    float auxC = mainVolume * ut::Clamp(sendC, 0.0f, 1.0f);

    // BUG: no value for the remotes that are off
    float remoteVolumes[REMOTE_MAX];
    for (int i = 0; i < REMOTE_MAX; i++) {
        if (outputLines_ & (OUTPUT_LINE_REMOTE << i)) {
            remoteVolumes[i] = remoteOutVolumes_[i];
        }
    }

    float left, right, surround, center;
    float front, rear;
    Util::PanInfo pan;
    pan.curve = Util::PAN_CURVE_SQRT;
    pan.isCenterZero = false;
    pan.isClamped = false;
    switch (panCurve_) {
    case PAN_CURVE_SQRT:
        pan.curve = Util::PAN_CURVE_SQRT;
        break;
    case PAN_CURVE_SQRT_0DB:
        pan.curve = Util::PAN_CURVE_SQRT;
        pan.isCenterZero = true;
        break;
    case PAN_CURVE_SQRT_0DB_CLAMP:
        pan.curve = Util::PAN_CURVE_SQRT;
        pan.isCenterZero = true;
        pan.isClamped = true;
        break;
    case PAN_CURVE_SINCOS:
        pan.curve = Util::PAN_CURVE_SINCOS;
        break;
    case PAN_CURVE_SINCOS_0DB:
        pan.curve = Util::PAN_CURVE_SINCOS;
        pan.isCenterZero = true;
        break;
    case PAN_CURVE_SINCOS_0DB_CLAMP:
        pan.curve = Util::PAN_CURVE_SINCOS;
        pan.isCenterZero = true;
        pan.isClamped = true;
        break;
    case PAN_CURVE_LINEAR:
        pan.curve = Util::PAN_CURVE_LINEAR;
        break;
    case PAN_CURVE_LINEAR_0DB:
        pan.curve = Util::PAN_CURVE_LINEAR;
        pan.isCenterZero = true;
        break;
    case PAN_CURVE_LINEAR_0DB_CLAMP:
        pan.curve = Util::PAN_CURVE_LINEAR;
        pan.isCenterZero = true;
        pan.isClamped = true;
        break;
    default:
        pan.curve = Util::PAN_CURVE_SQRT;
        break;
    }

    if (channelCount_ > 1 && panMode_ == PAN_MODE_BALANCE) {
        float position = pan_ + outs_[out].pan;
        float surroundPosition = surroundPan_ + outs_[out].surroundPan;
        if (channel == 0) {
            left = Util::CalcPanRatio(position, pan);
            right = 0.0f;
        } else if (channel == 1) {
            left = 0.0f;
            right = Util::CalcPanRatio(-position, pan);
        }
        front = Util::CalcSurroundPanRatio(surroundPosition, pan);
        rear = Util::CalcSurroundPanRatio(2.0f - surroundPosition, pan);
    } else {
        float channelPan = PAN_CENTER;
        float position, surroundPosition;
        if (channelCount_ == 2) {
            if (channel == 0) {
                channelPan = PAN_LEFT;
            }
            if (channel == 1) {
                channelPan = PAN_RIGHT;
            }
        }
        switch (AxManager::GetInstance().GetOutputMode()) {
        case OUTPUT_MODE_DPL2:
            TransformDpl2Pan(&position, &surroundPosition, pan_ + channelPan + outs_[out].pan,
                             surroundPan_ + outs_[out].surroundPan);
            break;
        case OUTPUT_MODE_STEREO:
        case OUTPUT_MODE_SURROUND:
        case OUTPUT_MODE_MONO:
        default:
            position = pan_ + channelPan + outs_[out].pan;
            surroundPosition = surroundPan_ + outs_[out].surroundPan;
            break;
        }
        left = Util::CalcPanRatio(position, pan);
        right = Util::CalcPanRatio(-position, pan);
        front = Util::CalcSurroundPanRatio(surroundPosition, pan);
        rear = Util::CalcSurroundPanRatio(2.0f - surroundPosition, pan);
    }
    surround = Util::CalcVolumeRatio(-3.0f);
    center = 0.5f * (left + right);

    float mainL;
    float mainR;
    float mainS;
    float auxAL;
    float auxAR;
    float auxAS;
    float auxBL;
    float auxBR;
    float auxBS;
    float auxCL;
    float auxCR;
    float auxCS;
    // In this mode, the surround has two sides, and the right ones take the place of bus C
    float& mainSurroundL = mainS;
    float& mainSurroundR = auxCL;
    float& auxASurroundL = auxAS;
    float& auxASurroundR = auxCR;
    float& auxBSurroundL = auxBS;
    float& auxBSurroundR = auxCS;
    switch (AxManager::GetInstance().GetOutputMode()) {
    case OUTPUT_MODE_STEREO:
        mainL = main * left;
        mainR = main * right;
        mainS = 0.0f;
        auxAL = auxA * left;
        auxAR = auxA * right;
        auxAS = 0.0f;
        auxBL = auxB * left;
        auxBR = auxB * right;
        auxBS = 0.0f;
        auxCL = auxC * left;
        auxCR = auxC * right;
        auxCS = 0.0f;
        break;
    case OUTPUT_MODE_MONO:
        mainL = main * center;
        mainR = main * center;
        mainS = 0.0f;
        auxAL = auxA * center;
        auxAR = auxA * center;
        auxAS = 0.0f;
        auxBL = auxB * center;
        auxBR = auxB * center;
        auxBS = 0.0f;
        auxCL = auxC * center;
        auxCR = auxC * center;
        auxCS = 0.0f;
        break;
    case OUTPUT_MODE_SURROUND: {
        float frontLeft = left * front;
        float frontRight = right * front;
        float rearCenter = surround * rear;
        mainL = main * frontLeft;
        mainR = main * frontRight;
        mainS = main * rearCenter;
        auxAL = auxA * frontLeft;
        auxAR = auxA * frontRight;
        auxAS = auxA * rearCenter;
        auxBL = auxB * frontLeft;
        auxBR = auxB * frontRight;
        auxBS = auxB * rearCenter;
        auxCL = auxC * frontLeft;
        auxCR = auxC * frontRight;
        auxCS = auxC * rearCenter;
        break;
    }
    case OUTPUT_MODE_DPL2: {
        float frontLeft = left * front;
        float frontRight = right * front;
        float rearLeft = left * rear;
        float rearRight = right * rear;
        mainL = main * frontLeft;
        mainR = main * frontRight;
        mainSurroundL = main * rearLeft;
        mainSurroundR = main * rearRight;
        auxAL = auxA * frontLeft;
        auxAR = auxA * frontRight;
        auxASurroundL = auxA * rearLeft;
        auxASurroundR = auxA * rearRight;
        auxBL = auxB * frontLeft;
        auxBR = auxB * frontRight;
        auxBSurroundL = auxB * rearLeft;
        auxBSurroundR = auxB * rearRight;
        break;
    }
    }

    float remoteOuts[REMOTE_MAX];
    for (int i = 0; i < REMOTE_MAX; i++) {
        remoteOuts[i] = center * remoteVolumes[i];
    }

    mix->vL = CalcMixVolume(mainL);
    mix->vR = CalcMixVolume(mainR);
    mix->vS = CalcMixVolume(mainS);
    mix->vAuxAL = CalcMixVolume(auxAL);
    mix->vAuxAR = CalcMixVolume(auxAR);
    mix->vAuxAS = CalcMixVolume(auxAS);
    mix->vAuxBL = CalcMixVolume(auxBL);
    mix->vAuxBR = CalcMixVolume(auxBR);
    mix->vAuxBS = CalcMixVolume(auxBS);
    mix->vAuxCL = CalcMixVolume(auxCL);
    mix->vAuxCR = CalcMixVolume(auxCR);
    mix->vAuxCS = CalcMixVolume(auxCS);
    remoteMix->vMain0 = CalcMixVolume(remoteOuts[0]);
    remoteMix->vAux0 = 0;
    remoteMix->vMain1 = CalcMixVolume(remoteOuts[1]);
    remoteMix->vAux1 = 0;
    remoteMix->vMain2 = CalcMixVolume(remoteOuts[2]);
    remoteMix->vAux2 = 0;
    remoteMix->vMain3 = CalcMixVolume(remoteOuts[3]);
    remoteMix->vAux3 = 0;
}

void Voice::RunAllAxVoice() {
    for (int channel = 0; channel < channelCount_; channel++) {
        for (int out = 0; out < outCount_; out++) {
            if (AxVoice* voice = voices_[channel][out]) {
                voice->Run();
            }
        }
    }
}

void Voice::StopAllAxVoice() {
    for (int channel = 0; channel < channelCount_; channel++) {
        for (int out = 0; out < outCount_; out++) {
            if (AxVoice* voice = voices_[channel][out]) {
                voice->Stop();
            }
        }
    }
}

void Voice::InvalidateWaveData(const void* start, const void* end) {
    bool isUsed = false;
    for (int channel = 0; channel < channelCount_; channel++) {
        AxVoice* voice = voices_[channel][0];
        if (voice != NULL && voice->IsDataAddressCoverd(start, end)) {
            isUsed = true;
            break;
        }
    }
    if (isUsed) {
        Stop();
        if (callback_ != NULL) {
            callback_(this, CALLBACK_STATUS_CANCEL, callbackArg_);
        }
    }
}

} // namespace detail
} // namespace snd
} // namespace nw4r
