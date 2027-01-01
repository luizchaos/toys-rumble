#include <string.h>

#include "nw4r/snd_sound.h"

namespace nw4r {
namespace snd {
namespace detail {

ut::detail::RuntimeTypeInfo BasicSound::typeInfo(NULL);

BasicSound::BasicSound(int priority, int ambientPriority)
    : heap_(NULL), handle_(NULL), tempHandle_(NULL), player_(NULL), actor_(NULL), externalPlayer_(NULL),
      id_(INVALID_ID) {
    ambientInfo_.paramCallback = NULL;
    ambientInfo_.argCallback = NULL;
    ambientInfo_.argAllocater = NULL;
    ambientInfo_.arg = NULL;
    ambientInfo_.argSize = 0;
    outCount_ = 1;
    priority_ = priority;
    ambientParam_.priority = ambientPriority;
}

void BasicSound::InitParam() {
    pauseState_ = PAUSE_STATE_NORMAL;
    isUnpausing_ = false;
    isStarting_ = false;
    isStarted_ = false;
    isAutoStop_ = false;
    isFadingOut_ = false;
    autoStopCounter_ = 0;
    updateCount_ = 0;
    fadeVolume_.InitValue(0.0f);
    pauseVolume_.InitValue(1.0f);
    fadeVolume_.SetTarget(1.0f, 1);
    startVolume_ = 1.0f;
    pitch_ = 1.0f;
    pan_ = 0.0f;
    surroundPan_ = 0.0f;
    volume_.InitValue(1.0f);
    lpfFrequency_ = 0.0f;
    biquadType_ = 0;
    biquadValue_ = 0.0f;
    outputLines_ = player_ != NULL ? player_->GetDefaultOutputLine() : OUTPUT_LINE_MAIN;
    mainOutVolume_ = 1.0f;
    mainSend_ = 0.0f;
    for (int i = 0; i < AUX_BUS_NUM; i++) {
        fxSends_[i] = 0.0f;
    }
    for (int i = 0; i < REMOTE_MAX; i++) {
        remoteOutVolumes_[i] = 1.0f;
    }
    ambientParam_.volume = 1.0f;
    ambientParam_.pitch = 1.0f;
    ambientParam_.pan = 0.0f;
    ambientParam_.surroundPan = 0.0f;
    ambientParam_.fxSend = 0.0f;
    ambientParam_.lpf = 0.0f;
    ambientParam_.biquadValue = 0.0f;
    ambientParam_.biquadType = 0;
    ambientParam_.priority = 0;
}

void BasicSound::StartPrepared() {
    if (!isStarted_) {
        isStarting_ = true;
    }
}

void BasicSound::Stop(int fadeFrames) {
    BasicPlayer& player = GetBasicPlayer();
    if (fadeFrames == 0 || !player.IsActive() || !player.IsStarted() || player.IsPause()) {
        Shutdown();
        return;
    }
    int frames = fadeFrames * fadeVolume_.GetValue();
    fadeVolume_.SetTarget(0.0f, frames);
    SetPlayerPriority(0);
    isAutoStop_ = false;
    pauseState_ = PAUSE_STATE_NORMAL;
    isUnpausing_ = false;
    isFadingOut_ = true;
}

void BasicSound::Pause(bool pause, int fadeFrames) {
    int frames;
    if (pause) {
        switch (pauseState_) {
        case PAUSE_STATE_NORMAL:
        case PAUSE_STATE_PAUSING:
        case PAUSE_STATE_UNPAUSING:
            frames = fadeFrames * pauseVolume_.GetValue();
            if (frames <= 0) {
                frames = 1;
            }
            pauseVolume_.SetTarget(0.0f, frames);
            pauseState_ = PAUSE_STATE_PAUSING;
            isUnpausing_ = false;
            return;
        case PAUSE_STATE_PAUSED:
            return;
        default:
            return;
        }
    } else {
        switch (pauseState_) {
        case PAUSE_STATE_NORMAL:
            return;
        case PAUSE_STATE_PAUSING:
        case PAUSE_STATE_PAUSED:
        case PAUSE_STATE_UNPAUSING:
            frames = fadeFrames * (1.0f - pauseVolume_.GetValue());
            if (frames <= 0) {
                frames = 1;
            }
            pauseVolume_.SetTarget(1.0f, frames);
            pauseState_ = PAUSE_STATE_UNPAUSING;
            isUnpausing_ = true;
            return;
        default:
            return;
        }
    }
}

void BasicSound::SetAutoStopCounter(int frames) {
    autoStopCounter_ = frames;
    isAutoStop_ = frames > 0;
}

void BasicSound::FadeIn(int frames) {
    if (!isFadingOut_) {
        int remaining = frames * (1.0f - fadeVolume_.GetValue());
        fadeVolume_.SetTarget(1.0f, remaining);
    }
}

bool BasicSound::IsPause() const {
    return pauseState_ == PAUSE_STATE_PAUSING || pauseState_ == PAUSE_STATE_PAUSED;
}

void BasicSound::Update() {
    BasicPlayer& player = GetBasicPlayer();
    if (isAutoStop_ && player.IsActive()) {
        if (autoStopCounter_ == 0) {
            if (pauseState_ == PAUSE_STATE_NORMAL || pauseState_ == PAUSE_STATE_UNPAUSING) {
                Stop(0);
                return;
            }
        } else {
            autoStopCounter_--;
        }
    }

    bool isFirst = false;
    if (!isStarted_) {
        if (!isStarting_) {
            return;
        }
        if (!IsPrepared()) {
            return;
        }
        isFirst = true;
    }
    if (player.IsStarted() && updateCount_ < 0xFFFFFFFF) {
        updateCount_++;
    }
    if (!player.IsActive()) {
        Shutdown();
        return;
    }

    switch (pauseState_) {
    case PAUSE_STATE_PAUSING:
        pauseVolume_.Update();
        break;
    case PAUSE_STATE_UNPAUSING:
        pauseVolume_.Update();
        UpdateMoveValue();
        break;
    case PAUSE_STATE_NORMAL:
        UpdateMoveValue();
        break;
    }

    if (ambientInfo_.argCallback != NULL) {
        ambientInfo_.argCallback->detail_UpdateAmbientArg(ambientInfo_.arg, this);
    }
    if (ambientInfo_.paramCallback != NULL) {
        SoundAmbientParam param;
        if (updateCount_ != 0) {
            param.volume = ambientParam_.volume;
            param.pitch = ambientParam_.pitch;
            param.pan = ambientParam_.pan;
            param.surroundPan = ambientParam_.surroundPan;
            param.fxSend = ambientParam_.fxSend;
            param.lpf = ambientParam_.lpf;
            param.biquadValue = ambientParam_.biquadValue;
            param.biquadType = ambientParam_.biquadType;
            param.priority = ambientParam_.priority;
            param.userData = ambientParam_.userData;
        } else {
            param.userData = 0;
        }
        for (int i = 0; i < outCount_; i++) {
            param.outs[i] = player.GetVoiceOutParam(i);
        }
        ambientInfo_.paramCallback->detail_UpdateAmbientParam(ambientInfo_.arg, id_, outCount_, &param);
        ambientParam_.volume = param.volume;
        ambientParam_.pitch = param.pitch;
        ambientParam_.pan = param.pan;
        ambientParam_.surroundPan = param.surroundPan;
        ambientParam_.fxSend = param.fxSend;
        ambientParam_.lpf = param.lpf;
        ambientParam_.biquadValue = param.biquadValue;
        ambientParam_.biquadType = param.biquadType;
        ambientParam_.priority = param.priority;
        ambientParam_.userData = param.userData;
        for (int i = 0; i < outCount_; i++) {
            player.SetVoiceOutParam(i, param.outs[i]);
        }
    }
    if (actor_ != NULL) {
        actorParam_ = actor_->detail_GetActorParam();
    }
    UpdateParam();

    if (isFadingOut_ && fadeVolume_.IsFinished()) {
        isFadingOut_ = false;
        Shutdown();
        return;
    }
    if (isFirst) {
        if (player.Start()) {
            isStarted_ = true;
            isStarting_ = false;
        } else {
            Shutdown();
            return;
        }
    }
    if (pauseState_ == PAUSE_STATE_PAUSING) {
        if (pauseVolume_.IsFinished()) {
            player.Pause(true);
            pauseState_ = PAUSE_STATE_PAUSED;
        }
    } else if (pauseState_ == PAUSE_STATE_UNPAUSING) {
        if (pauseVolume_.IsFinished()) {
            pauseState_ = PAUSE_STATE_NORMAL;
        }
    }
    if (isUnpausing_) {
        player.Pause(false);
        isUnpausing_ = false;
    }
}

void BasicSound::UpdateMoveValue() {
    fadeVolume_.Update();
    volume_.Update();
}

void BasicSound::UpdateParam() {
    float volume = 1.0f;
    volume *= startVolume_;
    volume *= GetSoundPlayer()->GetVolume();
    volume *= volume_.GetValue();
    volume *= fadeVolume_.GetValue();
    volume *= pauseVolume_.GetValue();
    volume *= ambientParam_.volume;
    volume *= actorParam_.volume;
    float pan = 0.0f;
    pan += pan_;
    pan += ambientParam_.pan;
    pan += actorParam_.pan;
    float surroundPan = 0.0f;
    surroundPan += surroundPan_;
    surroundPan += ambientParam_.surroundPan;
    float pitch = 1.0f;
    pitch *= pitch_;
    pitch *= ambientParam_.pitch;
    pitch *= actorParam_.pitch;
    float lpfFrequency = lpfFrequency_;
    lpfFrequency += ambientParam_.lpf;
    lpfFrequency += GetSoundPlayer()->GetLpfFreq();

    // The first of them that has a filter
    int biquadType = biquadType_;
    float biquadValue = biquadValue_;
    if (biquadType == 0) {
        biquadType = GetSoundPlayer()->GetBiquadFilterType();
        biquadValue = GetSoundPlayer()->GetBiquadFilterValue();
        if (biquadType == 0) {
            biquadType = ambientParam_.biquadType;
            biquadValue = ambientParam_.biquadValue;
        }
    }

    int outputLines = outputLines_;
    float mainOutVolume = 1.0f;
    mainOutVolume *= mainOutVolume_;
    mainOutVolume *= GetSoundPlayer()->GetMainOutVolume();
    float remoteOutVolumes[REMOTE_MAX];
    for (int i = 0; i < REMOTE_MAX; i++) {
        remoteOutVolumes[i] = 1.0f;
        remoteOutVolumes[i] *= GetSoundPlayer()->GetRemoteOutVolume(i);
        remoteOutVolumes[i] *= remoteOutVolumes_[i];
    }
    float mainSend = 0.0f;
    mainSend += mainSend_;
    mainSend += GetSoundPlayer()->GetMainSend();
    float fxSends[AUX_BUS_NUM];
    for (int i = 0; i < AUX_BUS_NUM; i++) {
        fxSends[i] = 0.0f;
        fxSends[i] += fxSends_[i];
        fxSends[i] += GetSoundPlayer()->GetFxSend(i);
    }
    fxSends[AUX_A] += ambientParam_.fxSend;

    BasicPlayer& player = GetBasicPlayer();
    player.SetVolume(volume);
    player.SetPan(pan);
    player.SetSurroundPan(surroundPan);
    player.SetPitch(pitch);
    player.SetLpfFreq(lpfFrequency);
    player.SetBiquadFilter(biquadType, biquadValue);
    player.SetOutputLine(outputLines);
    player.SetMainOutVolume(mainOutVolume);
    for (int i = 0; i < REMOTE_MAX; i++) {
        player.SetRemoteOutVolume(i, remoteOutVolumes[i]);
    }
    player.SetMainSend(mainSend);
    for (int i = 0; i < AUX_BUS_NUM; i++) {
        player.SetFxSend(static_cast<AuxBus>(i), fxSends[i]);
    }
}

void BasicSound::Shutdown() {
    BasicPlayer& player = GetBasicPlayer();
    if (player.IsActive()) {
        if (isFadingOut_) {
            player.SetVolume(0.0f);
        }
        player.Stop();
    }
    SetId(INVALID_ID);
    if (IsAttachedGeneralHandle()) {
        DetachGeneralHandle();
    }
    if (IsAttachedTempGeneralHandle()) {
        DetachTempGeneralHandle();
    }
    if (IsAttachedTempSpecialHandle()) {
        DetachTempSpecialHandle();
    }
    if (heap_ != NULL) {
        player_->detail_FreePlayerHeap(this);
    }
    if (player_ != NULL) {
        player_->detail_RemoveSound(this);
    }
    if (externalPlayer_ != NULL) {
        externalPlayer_->RemoveSound(this);
    }
    if (ambientInfo_.argAllocater != NULL) {
        ambientInfo_.argAllocater->detail_FreeAmbientArg(ambientInfo_.arg, this);
        ambientInfo_.arg = NULL;
    }
    isStarted_ = false;
    isFadingOut_ = false;
}

void BasicSound::AttachPlayerHeap(PlayerHeap* heap) {
    heap_ = heap;
}

void BasicSound::DetachPlayerHeap(PlayerHeap*) {
    heap_ = NULL;
}

void BasicSound::AttachSoundPlayer(SoundPlayer* player) {
    player_ = player;
}

void BasicSound::DetachSoundPlayer(SoundPlayer*) {
    player_ = NULL;
}

void BasicSound::AttachSoundActor(SoundActor* actor) {
    actor_ = actor;
}

void BasicSound::DetachSoundActor(SoundActor*) {
    actor_ = NULL;
}

void BasicSound::AttachExternalSoundPlayer(ExternalSoundPlayer* player) {
    externalPlayer_ = player;
}

void BasicSound::DetachExternalSoundPlayer(ExternalSoundPlayer*) {
    externalPlayer_ = NULL;
}

int BasicSound::GetRemainingFadeFrames() const {
    return pauseVolume_.GetRemainingTime();
}

int BasicSound::GetVoiceOutCount() const {
    return outCount_;
}

void BasicSound::SetPlayerPriority(int priority) {
    priority_ = priority;
    if (player_ != NULL) {
        player_->detail_SortPriorityList(this);
    }
    OnUpdatePlayerPriority();
}

void BasicSound::SetInitialVolume(float volume) {
    if (volume < 0.0f) {
        volume = 0.0f;
    }
    startVolume_ = volume;
}

void BasicSound::SetVolume(float volume, int frames) {
    if (volume < 0.0f) {
        volume = 0.0f;
    }
    volume_.SetTarget(volume, frames);
}

void BasicSound::SetPitch(float pitch) {
    pitch_ = pitch;
}

void BasicSound::SetPan(float pan) {
    pan_ = pan;
}

void BasicSound::SetSurroundPan(float pan) {
    surroundPan_ = pan;
}

void BasicSound::SetLpfFreq(float frequency) {
    lpfFrequency_ = frequency;
}

void BasicSound::SetOutputLineFlag(int lines) {
    outputLines_ = lines;
}

void BasicSound::SetFxSend(AuxBus bus, float send) {
    fxSends_[bus] = send;
}

void BasicSound::SetRemoteFilter(int filter) {
    GetBasicPlayer().SetRemoteFilter(filter);
}

void BasicSound::SetPanMode(PanMode mode) {
    GetBasicPlayer().SetPanMode(mode);
}

void BasicSound::SetPanCurve(PanCurve curve) {
    GetBasicPlayer().SetPanCurve(curve);
}

// The sound keeps a copy of the argument
void BasicSound::SetAmbientInfo(const AmbientInfo& info) {
    void* arg = info.argAllocater->detail_AllocAmbientArg(info.argSize);
    if (arg == NULL) {
        return;
    }
    memcpy(arg, info.arg, info.argSize);
    ambientInfo_ = info;
    ambientInfo_.arg = arg;
    if (info.paramCallback != NULL) {
        int outCount = ambientInfo_.paramCallback->detail_GetRequiredVoiceOutCount(ambientInfo_.arg, id_);
        if (outCount > REMOTE_MAX) {
            outCount = REMOTE_MAX;
        }
        outCount_ = outCount;
    }
}

int BasicSound::GetAmbientPriority(const AmbientInfo& info, u32 id) {
    if (info.paramCallback == NULL) {
        return PRIORITY_MIN;
    }
    int priority = info.paramCallback->detail_GetAmbientPriority(info.arg, id);
    return priority;
}

bool BasicSound::IsAttachedGeneralHandle() {
    return handle_ != NULL;
}

bool BasicSound::IsAttachedTempGeneralHandle() {
    return tempHandle_ != NULL;
}

void BasicSound::DetachGeneralHandle() {
    handle_->DetachSound();
}

void BasicSound::DetachTempGeneralHandle() {
    tempHandle_->DetachSound();
}

void BasicSound::SetId(u32 id) {
    id_ = id;
    GetBasicPlayer().SetId(id);
}

} // namespace detail
} // namespace snd
} // namespace nw4r
