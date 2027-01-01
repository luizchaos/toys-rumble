#include "nw4r/snd_sequence.h"

namespace nw4r {
namespace snd {
namespace detail {

s16 SeqPlayer::sGlobalVariables[GLOBAL_VARIABLE_NUM];

void SeqPlayer::InitSeqPlayer() {
    for (int i = 0; i < GLOBAL_VARIABLE_NUM; i++) {
        sGlobalVariables[i] = VARIABLE_DEFAULT;
    }
}

SeqPlayer::SeqPlayer()
    : isActive_(false), isStarted_(false), isPaused_(false), isReleasePriorityFixed_(false), tempoRatio_(1.0f),
      tickFraction_(0.0f), skipTicks_(0), skipTime_(0.0f) {
    panRange_ = 1.0f;
    tickCount_ = 0;
    outCount_ = 0;
    userCallback_ = NULL;
    userCallbackArg_ = NULL;
    params_.tempo = TEMPO_DEFAULT;
    params_.timebase = TIMEBASE_DEFAULT;
    params_.volume = 127;
    params_.priority = 64;
    params_.callback = NULL;
    for (int i = 0; i < VARIABLE_NUM; i++) {
        variables_[i] = VARIABLE_DEFAULT;
    }
    for (int i = 0; i < TRACK_NUM; i++) {
        tracks_[i] = NULL;
    }
}

SeqPlayer::~SeqPlayer() {
    Shutdown();
}

void SeqPlayer::InitParam(int outCount, NoteOnCallback* callback) {
    BasicPlayer::InitParam();
    isStarted_ = false;
    isPaused_ = false;
    tempoRatio_ = 1.0f;
    skipTicks_ = 0;
    skipTime_ = 0.0f;
    panRange_ = 1.0f;
    tickCount_ = 0;
    outCount_ = outCount;
    params_.tempo = TEMPO_DEFAULT;
    params_.timebase = TIMEBASE_DEFAULT;
    params_.volume = 127;
    params_.priority = 64;
    params_.callback = callback;
    tickFraction_ = 0.0f;
    for (int i = 0; i < VARIABLE_NUM; i++) {
        variables_[i] = VARIABLE_DEFAULT;
    }
    for (int i = 0; i < TRACK_NUM; i++) {
        tracks_[i] = NULL;
    }
}

SeqPlayer::SetupResult SeqPlayer::Setup(SeqTrackAllocator* allocator, u32 trackMask, int outCount,
                                        NoteOnCallback* callback) {
    SoundThread::AutoLock lock;
    SeqPlayer::Stop();
    InitParam(outCount, callback);
    {
        ut::AutoInterruptLock interruptLock;
        int trackCount = 0;
        for (u32 mask = trackMask; mask != 0; mask >>= 1) {
            if (mask & 1) {
                trackCount++;
            }
        }
        if (trackCount > allocator->GetAllocatableTrackCount()) {
            return SETUP_ERR_CANNOT_ALLOCATE_TRACK;
        }
        u32 mask = trackMask;
        for (int i = 0; mask != 0; mask >>= 1, i++) {
            if (mask & 1) {
                SeqTrack* track = allocator->AllocTrack(this);
                SetPlayerTrack(i, track);
            }
        }
    }
    DisposeCallbackManager::GetInstance().RegisterDisposeCallback(this);
    allocator_ = allocator;
    isActive_ = true;
    return SETUP_SUCCESS;
}

void SeqPlayer::Shutdown() {
    SoundThread::AutoLock lock;
    FinishPlayer();
}

void SeqPlayer::SetSeqData(const void* base, s32 offset) {
    SoundThread::AutoLock lock;
    SeqTrack* track = GetPlayerTrack(0);
    if (base != NULL) {
        track->SetSeqData(base, offset);
        track->Open();
    }
}

bool SeqPlayer::Start() {
    SoundThread::AutoLock lock;
    SoundThread::GetInstance().RegisterPlayerCallback(this);
    isStarted_ = true;
    return true;
}

void SeqPlayer::Stop() {
    SoundThread::AutoLock lock;
    FinishPlayer();
}

void SeqPlayer::Pause(bool pause) {
    SoundThread::AutoLock lock;
    isPaused_ = pause;
    SeqTrack* track;
    for (int i = 0; i < TRACK_NUM; i++) {
        track = GetPlayerTrack(i);
        if (track != NULL) {
            track->PauseAllChannel(pause);
        }
    }
}

void SeqPlayer::Skip(OffsetType type, int offset) {
    SoundThread::AutoLock lock;
    if (!isActive_) {
        return;
    }
    switch (type) {
    case OFFSET_TYPE_TICK:
        skipTicks_ += offset;
        break;
    case OFFSET_TYPE_MILLISEC:
        skipTime_ += offset;
        break;
    }
}

void SeqPlayer::SetTempoRatio(float ratio) {
    tempoRatio_ = ratio;
}

void SeqPlayer::SetChannelPriority(int priority) {
    params_.priority = priority;
}

void SeqPlayer::SetReleasePriorityFix(bool fix) {
    isReleasePriorityFixed_ = fix;
}

void SeqPlayer::SetSeqUserprocCallback(SeqUserprocCallback callback, void* arg) {
    userCallback_ = callback;
    userCallbackArg_ = arg;
}

void SeqPlayer::CallSeqUserprocCallback(u16 id, SeqTrack* track) {
    if (userCallback_ == NULL) {
        return;
    }
    SeqTrack::ParserTrackParam& trackParams = track->GetParserTrackParam();
    SeqUserprocCallbackParam param;
    param.localVariable = GetVariablePtr(0);
    param.globalVariable = GetVariablePtr(VARIABLE_NUM);
    param.trackVariable = track->GetVariablePtr(0);
    param.cmpFlag = trackParams.cmpFlag;
    userCallback_(id, &param, userCallbackArg_);
    trackParams.cmpFlag = param.cmpFlag;
}

s16 SeqPlayer::GetLocalVariable(int index) const {
    return variables_[index];
}

void SeqPlayer::SetLocalVariable(int index, s16 value) {
    variables_[index] = value;
}

void SeqPlayer::SetGlobalVariable(int index, s16 value) {
    sGlobalVariables[index] = value;
}

void SeqPlayer::SetTrackMute(u32 trackMask, SeqMute mute) {
    SetTrackParam<SeqMute>(trackMask, &SeqTrack::SetMute, mute);
}

void SeqPlayer::SetTrackSilence(u32 trackMask, bool isSilent, int fadeTime) {
    SetTrackParam<bool, int>(trackMask, &SeqTrack::SetSilence, isSilent, fadeTime);
}

void SeqPlayer::SetTrackVolume(u32 trackMask, float volume) {
    SetTrackParam<float>(trackMask, &SeqTrack::SetVolume, volume);
}

void SeqPlayer::InvalidateData(const void* start, const void* end) {
    SoundThread::AutoLock lock;
    if (isActive_) {
        for (int i = 0; i < TRACK_NUM; i++) {
            SeqTrack* track = GetPlayerTrack(i);
            if (track == NULL) {
                continue;
            }
            const u8* base = track->GetParserTrackParam().base;
            if (start <= base && base <= end) {
                SeqPlayer::Stop();
                break;
            }
        }
    }
}

SeqTrack* SeqPlayer::GetPlayerTrack(int index) {
    if (index > TRACK_NUM - 1) {
        return NULL;
    }
    return tracks_[index];
}

void SeqPlayer::CloseTrack(int index) {
    SoundThread::AutoLock lock;
    SeqTrack* track = GetPlayerTrack(index);
    if (track == NULL) {
        return;
    }
    track->Close();
    allocator_->FreeTrack(tracks_[index]);
    tracks_[index] = NULL;
}

void SeqPlayer::SetPlayerTrack(int index, SeqTrack* track) {
    SoundThread::AutoLock lock;
    if (index > TRACK_NUM - 1) {
        return;
    }
    tracks_[index] = track;
    track->SetPlayerTrackNo(index);
}

void SeqPlayer::FinishPlayer() {
    SoundThread::AutoLock lock;
    if (isStarted_) {
        SoundThread::GetInstance().UnregisterPlayerCallback(this);
        isStarted_ = false;
    }
    if (isActive_) {
        DisposeCallbackManager::GetInstance().UnregisterDisposeCallback(this);
        isActive_ = false;
    }
    for (int i = 0; i < TRACK_NUM; i++) {
        CloseTrack(i);
    }
}

void SeqPlayer::UpdateChannelParam() {
    SoundThread::AutoLock lock;
    SeqTrack* track;
    for (int i = 0; i < TRACK_NUM; i++) {
        track = GetPlayerTrack(i);
        if (track != NULL) {
            track->UpdateChannelParam();
        }
    }
}

// Returns whether the music ended
int SeqPlayer::ParseNextTick(bool doNoteOn) {
    SoundThread::AutoLock lock;
    bool isPlaying = false;
    for (int i = 0; i < TRACK_NUM; i++) {
        SeqTrack* track = GetPlayerTrack(i);
        if (track == NULL) {
            continue;
        }
        track->UpdateChannelLength();
        if (track->ParseNextTick(doNoteOn) < 0) {
            CloseTrack(i);
        }
        if (track->IsOpened()) {
            isPlaying = true;
        }
    }
    if (!isPlaying) {
        return 1;
    }
    return 0;
}

// The variables of the music come first, then those that all of them share
volatile s16* SeqPlayer::GetVariablePtr(int index) {
    if (index < VARIABLE_NUM) {
        return &variables_[index];
    }
    if (index < VARIABLE_NUM + GLOBAL_VARIABLE_NUM) {
        return &sGlobalVariables[index - VARIABLE_NUM];
    }
    return NULL;
}

void SeqPlayer::Update() {
    SoundThread::AutoLock lock;
    if (!isActive_) {
        return;
    }
    if (!isStarted_) {
        return;
    }
    if (skipTicks_ != 0 || skipTime_ > 0.0f) {
        SkipTick();
    } else if (!isPaused_) {
        UpdateTick(3);
    }
    UpdateChannelParam();
}

void SeqPlayer::UpdateTick(int time) {
    float ticksPerMsec = CalcTickPerMsec();
    if (ticksPerMsec == 0.0f) {
        return;
    }
    float remaining = static_cast<float>(time);
    float next = tickFraction_ / ticksPerMsec;
    while (next < remaining) {
        remaining -= next;
        if (ParseNextTick(true)) {
            FinishPlayer();
            return;
        }
        tickCount_++;
        ticksPerMsec = CalcTickPerMsec();
        if (ticksPerMsec == 0.0f) {
            return;
        }
        next = 1.0f / ticksPerMsec;
    }
    next -= remaining;
    tickFraction_ = next * ticksPerMsec;
}

void SeqPlayer::SkipTick() {
    for (int i = 0; i < TRACK_NUM; i++) {
        SeqTrack* track = GetPlayerTrack(i);
        if (track != NULL) {
            track->ReleaseAllChannel(127);
            track->FreeAllChannel();
        }
    }

    int count = 0;
    while (skipTicks_ != 0 || skipTime_ * CalcTickPerMsec() >= 1.0f) {
        if (count >= SKIP_TICK_MAX) {
            return;
        }
        if (skipTicks_ != 0) {
            skipTicks_--;
        } else {
            float ticksPerMsec = CalcTickPerMsec();
            float tickTime = 1.0f / ticksPerMsec;
            skipTime_ -= tickTime;
        }
        if (ParseNextTick(false)) {
            FinishPlayer();
            return;
        }
        count++;
        tickCount_++;
    }
    skipTime_ = 0.0f;
}

Channel* SeqPlayer::NoteOn(int bank, const NoteOnInfo& info) {
    Channel* channel = params_.callback->NoteOn(this, bank, info);
    return channel;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
