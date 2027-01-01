#include "nw4r/snd_sequence.h"

namespace nw4r {
namespace snd {
namespace detail {

void SeqTrack::SetPlayerTrackNo(int number) {
    number_ = number;
}

SeqTrack::SeqTrack() : isOpen_(false), player_(NULL), channels_(NULL) {
    InitParam();
}

SeqTrack::~SeqTrack() {
    Close();
}

void SeqTrack::InitParam() {
    volume_ = 1.0f;
    pitch_ = 1.0f;
    pan_ = 0.0f;
    surroundPan_ = 0.0f;
    panRange_ = 1.0f;
    params_.base = NULL;
    params_.current = NULL;
    params_.cmpFlag = true;
    params_.noteWait = true;
    params_.tie = false;
    params_.isMonophonic = false;
    params_.callStackDepth = 0;
    params_.wait = 0;
    params_.isMuted = false;
    params_.isSilent = false;
    params_.waitsNoteFinish = false;
    params_.hasPortamento = false;
    params_.hasDamper = false;
    params_.bank = 0;
    params_.program = 0;
    params_.lfo.Init();
    params_.lfoTarget = 0;
    params_.sweepPitch = 0.0f;
    params_.volume.InitValue(127);
    params_.pan.InitValue(0);
    params_.surroundPan.InitValue(0);
    params_.volume2 = 127;
    params_.velocityRange = 127;
    params_.pitchBend.InitValue(0);
    params_.bendRange = 2;
    params_.startPan = 0;
    params_.transpose = 0;
    params_.priority = 64;
    params_.portamentoKey = 60;
    params_.portamentoTime = 0;
    params_.attack = ENVELOPE_INVALID;
    params_.decay = ENVELOPE_INVALID;
    params_.sustain = ENVELOPE_INVALID;
    params_.release = ENVELOPE_INVALID;
    params_.hold = ENVELOPE_INVALID;
    params_.mainSend = 127;
    for (int i = 0; i < AUX_BUS_NUM; i++) {
        params_.fxSends[i] = 0;
    }
    params_.lpfFrequency = 0.0f;
    params_.biquadType = 0;
    params_.biquadValue = 0.0f;
    for (int i = 0; i < VARIABLE_NUM; i++) {
        variables_[i] = SeqPlayer::VARIABLE_DEFAULT;
    }
}

void SeqTrack::SetSeqData(const void* base, s32 offset) {
    params_.base = static_cast<const u8*>(base);
    params_.current = params_.base + offset;
}

void SeqTrack::Open() {
    params_.waitsNoteFinish = false;
    params_.callStackDepth = 0;
    params_.wait = 0;
    isOpen_ = true;
}

void SeqTrack::Close() {
    SoundThread::AutoLock lock;
    ReleaseAllChannel(-1);
    FreeAllChannel();
    isOpen_ = false;
}

void SeqTrack::UpdateChannelLength() {
    SoundThread::AutoLock lock;
    if (!isOpen_) {
        return;
    }
    for (Channel* channel = channels_; channel != NULL; channel = channel->GetNextTrackChannel()) {
        if (channel->GetLength() > 0) {
            channel->SetLength(channel->GetLength() - 1);
        }
        UpdateChannelRelease(channel);
        if (!channel->IsAutoUpdateSweep()) {
            channel->UpdateSweep(1);
        }
    }
}

void SeqTrack::UpdateChannelRelease(Channel* channel) {
    if (channel->GetLength() == 0 && !channel->IsRelease() && !params_.hasDamper) {
        channel->NoteOff();
    }
}

// Returns a negative value at the end of the track
int SeqTrack::ParseNextTick(bool doNoteOn) {
    SoundThread::AutoLock lock;
    if (!isOpen_) {
        return 0;
    }
    params_.volume.Update();
    params_.pan.Update();
    params_.surroundPan.Update();
    params_.pitchBend.Update();

    if (params_.waitsNoteFinish) {
        if (channels_ != NULL) {
            return 1;
        }
        params_.waitsNoteFinish = false;
    }
    if (params_.wait > 0 && --params_.wait > 0) {
        return 1;
    }
    if (params_.current != NULL) {
        while (params_.wait == 0 && !params_.waitsNoteFinish) {
            ParseResult result = Parse(doNoteOn);
            if (result == PARSE_RESULT_FINISH) {
                return -1;
            }
        }
    }
    return 1;
}

void SeqTrack::StopAllChannel() {
    SoundThread::AutoLock lock;
    for (Channel* channel = channels_; channel != NULL; channel = channel->GetNextTrackChannel()) {
        Channel::FreeChannel(channel);
        channel->Stop();
    }
    channels_ = NULL;
}

// A negative release keeps the one of each note
void SeqTrack::ReleaseAllChannel(int release) {
    SoundThread::AutoLock lock;
    UpdateChannelParam();
    for (Channel* channel = channels_; channel != NULL; channel = channel->GetNextTrackChannel()) {
        if (channel->IsActive()) {
            if (release >= 0) {
                channel->SetRelease(static_cast<u8>(release));
            }
            channel->Release();
        }
    }
}

void SeqTrack::PauseAllChannel(bool pause) {
    SoundThread::AutoLock lock;
    for (Channel* channel = channels_; channel != NULL; channel = channel->GetNextTrackChannel()) {
        if (channel->IsActive() && pause != channel->IsPause()) {
            channel->Pause(pause);
        }
    }
}

void SeqTrack::AddChannel(Channel* channel) {
    SoundThread::AutoLock lock;
    channel->SetNextTrackChannel(channels_);
    channels_ = channel;
}

void SeqTrack::UpdateChannelParam() {
    SoundThread::AutoLock lock;
    if (!isOpen_) {
        return;
    }
    if (channels_ == NULL) {
        return;
    }

    float volume = 1.0f;
    float trackVolume = params_.volume.GetValue() / 127.0f;
    float trackVolume2 = params_.volume2 / 127.0f;
    float playerVolume = player_->GetParserPlayerParam().volume / 127.0f;
    volume *= trackVolume * trackVolume;
    volume *= trackVolume2 * trackVolume2;
    volume *= playerVolume * playerVolume;
    volume *= volume_;
    volume *= player_->GetVolume();
    float pitch = params_.pitchBend.GetValue() / 128.0f * params_.bendRange;
    float pitchRatio = 1.0f;
    pitchRatio *= player_->GetPitch();
    pitchRatio *= pitch_;
    float pan = 0.0f;
    pan += ut::Clamp(params_.pan.GetValue() / 63.0f, -1.0f, 1.0f);
    pan *= panRange_;
    pan *= player_->GetPanRange();
    pan += pan_;
    pan += player_->GetPan();
    float surroundPan = 0.0f;
    surroundPan += ut::Clamp(params_.surroundPan.GetValue() / 63.0f, 0.0f, 2.0f);
    surroundPan += surroundPan_;
    surroundPan += player_->GetSurroundPan();
    float lpfFrequency = 0.0f;
    lpfFrequency += params_.lpfFrequency;
    lpfFrequency += player_->GetLpfFreq();
    int biquadType = params_.biquadType;
    float biquadValue = params_.biquadValue;
    if (player_->GetBiquadType() != 0) {
        biquadType = player_->GetBiquadType();
        biquadValue = player_->GetBiquadValue();
    }
    int remoteFilter = 0;
    remoteFilter += player_->GetRemoteFilter();
    float mainSend = 0.0f;
    mainSend += params_.mainSend / 127.0f - 1.0f;
    mainSend += player_->GetMainSend();
    float fxSends[AUX_BUS_NUM];
    for (int i = 0; i < AUX_BUS_NUM; i++) {
        AuxBus bus = static_cast<AuxBus>(i);
        fxSends[i] = 0.0f;
        fxSends[i] += params_.fxSends[i] / 127.0f;
        fxSends[i] += player_->GetFxSend(bus);
    }

    for (Channel* channel = channels_; channel != NULL; channel = channel->GetNextTrackChannel()) {
        channel->SetUserVolume(volume);
        channel->SetUserPitch(pitch);
        channel->SetUserPitchRatio(pitchRatio);
        channel->SetUserPan(pan);
        channel->SetUserSurroundPan(surroundPan);
        channel->SetUserLpfFreq(lpfFrequency);
        channel->SetBiquadFilter(biquadType, biquadValue);
        channel->SetRemoteFilter(remoteFilter);
        channel->SetOutputLine(player_->GetOutputLine());
        channel->SetMainOutVolume(player_->GetMainOutVolume());
        channel->SetMainSend(mainSend);
        for (int i = 0; i < AUX_BUS_NUM; i++) {
            AuxBus bus = static_cast<AuxBus>(i);
            channel->SetFxSend(bus, fxSends[i]);
        }
        for (int i = 0; i < REMOTE_MAX; i++) {
            channel->SetRemoteOutVolume(i, player_->GetRemoteOutVolume(i));
        }
        for (int i = 0; i < player_->GetVoiceOutCount(); i++) {
            channel->SetVoiceOutParam(i, player_->GetVoiceOutParam(i));
        }
        channel->SetLfoParam(params_.lfo);
        channel->SetLfoTarget(static_cast<Channel::LfoTarget>(params_.lfoTarget));
    }
}

void SeqTrack::FreeAllChannel() {
    SoundThread::AutoLock lock;
    for (Channel* channel = channels_; channel != NULL; channel = channel->GetNextTrackChannel()) {
        Channel::FreeChannel(channel);
    }
    channels_ = NULL;
}

void SeqTrack::ChannelCallbackFunc(Channel* channel, Channel::ChannelCallbackStatus status, u32 arg) {
    SoundThread::AutoLock lock;
    SeqTrack* track = reinterpret_cast<SeqTrack*>(arg);
    switch (status) {
    case Channel::CALLBACK_STATUS_STOPPED:
    case Channel::CALLBACK_STATUS_FINISH:
        Channel::FreeChannel(channel);
        break;
    }
    if (track->player_ != NULL) {
        track->player_->ChannelCallback(channel);
    }

    if (track->channels_ == channel) {
        track->channels_ = channel->GetNextTrackChannel();
        return;
    }
    for (Channel* it = track->channels_; it->GetNextTrackChannel() != NULL; it = it->GetNextTrackChannel()) {
        if (it->GetNextTrackChannel() == channel) {
            it->SetNextTrackChannel(channel->GetNextTrackChannel());
            return;
        }
    }
}

void SeqTrack::SetMute(SeqMute mute) {
    SoundThread::AutoLock lock;
    switch (mute) {
    case MUTE_OFF:
        params_.isMuted = false;
        break;
    case MUTE_STOP:
        StopAllChannel();
        params_.isMuted = true;
        break;
    case MUTE_RELEASE:
        ReleaseAllChannel(-1);
        FreeAllChannel();
        params_.isMuted = true;
        break;
    case MUTE_NO_STOP:
        params_.isMuted = true;
        break;
    }
}

void SeqTrack::SetSilence(bool isSilent, int fadeTime) {
    SoundThread::AutoLock lock;
    params_.isSilent = isSilent;
    for (Channel* channel = channels_; channel != NULL; channel = channel->GetNextTrackChannel()) {
        channel->SetSilence(isSilent, (fadeTime + 2) / 3);
    }
}

void SeqTrack::SetVolume(float volume) {
    volume_ = volume;
}

void SeqTrack::SetPitch(float pitch) {
    pitch_ = pitch;
}

void SeqTrack::SetPan(float pan) {
    pan_ = pan;
}

void SeqTrack::SetSurroundPan(float pan) {
    surroundPan_ = pan;
}

void SeqTrack::SetPanRange(float range) {
    panRange_ = range;
}

void SeqTrack::SetLpfFreq(float frequency) {
    params_.lpfFrequency = frequency;
}

void SeqTrack::SetBiquadFilter(int type, float value) {
    params_.biquadType = type;
    params_.biquadValue = value;
}

void SeqTrack::SetModDepth(float depth) {
    params_.lfo.depth = depth;
}

void SeqTrack::SetModSpeed(float speed) {
    params_.lfo.speed = speed;
}

void SeqTrack::SetTrackVariable(int index, s16 value) {
    variables_[index] = value;
}

volatile s16* SeqTrack::GetVariablePtr(int index) {
    if (index < VARIABLE_NUM) {
        return &variables_[index];
    }
    return NULL;
}

Channel* SeqTrack::NoteOn(int key, int velocity, s32 length, bool tie) {
    SoundThread::AutoLock lock;
    const SeqPlayer::ParserPlayerParam& playerParams = player_->GetParserPlayerParam();
    Channel* channel = NULL;
    velocity = velocity * params_.velocityRange / 127;

    if (tie) {
        channel = GetLastChannel();
        if (channel != NULL) {
            channel->SetKey(static_cast<u8>(key));
            float volume = velocity / 127.0f;
            channel->SetInitVolume(volume * volume);
        }
    }
    if (GetParserTrackParam().isMonophonic) {
        channel = GetLastChannel();
        if (channel != NULL) {
            if (channel->IsRelease()) {
                channel->Stop();
                channel = NULL;
            } else {
                channel->SetKey(static_cast<u8>(key));
                float volume = velocity / 127.0f;
                channel->SetInitVolume(volume * volume);
                channel->SetLength(length);
            }
        }
    }
    if (channel == NULL) {
        NoteOnInfo info = {
            params_.program,
            key,
            velocity,
            tie ? -1 : length,
            params_.startPan,
            playerParams.priority + GetParserTrackParam().priority,
            player_->GetVoiceOutCount(),
            &ChannelCallbackFunc,
            reinterpret_cast<u32>(this),
        };
        channel = player_->NoteOn(params_.bank, info);
        if (channel == NULL) {
            return NULL;
        }
        // Only one note of each group at a time
        if (channel->GetAlternateAssignId() > 0) {
            for (Channel* other = channels_; other != NULL; other = other->GetNextTrackChannel()) {
                if (other->GetAlternateAssignId() == channel->GetAlternateAssignId()) {
                    other->Release();
                }
            }
        }
        AddChannel(channel);
    }

    if (params_.attack <= ENVELOPE_MAX) {
        channel->SetAttack(params_.attack);
    }
    if (params_.decay <= ENVELOPE_MAX) {
        channel->SetDecay(params_.decay);
    }
    if (params_.sustain <= ENVELOPE_MAX) {
        channel->SetSustain(params_.sustain);
    }
    if (params_.release <= ENVELOPE_MAX) {
        channel->SetRelease(params_.release);
    }
    if (params_.hold <= ENVELOPE_MAX) {
        channel->SetHold(params_.hold);
    }

    float sweepPitch = params_.sweepPitch;
    if (params_.hasPortamento) {
        sweepPitch += params_.portamentoKey - key;
    }
    if (params_.portamentoTime == 0) {
        channel->SetSweepParam(sweepPitch, length, false);
    } else {
        int time = params_.portamentoTime;
        time *= time;
        time *= sweepPitch >= 0.0f ? sweepPitch : -sweepPitch;
        time >>= 5;
        time *= 5;
        channel->SetSweepParam(sweepPitch, time, true);
    }
    params_.portamentoKey = key;
    channel->SetSilence(params_.isSilent != false, 0);
    channel->SetReleasePriorityFix(player_->IsReleasePriorityFix());
    channel->SetPanMode(player_->GetPanMode());
    channel->SetPanCurve(player_->GetPanCurve());
    return channel;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
