#include "nw4r/snd_files.h"

namespace nw4r {
namespace snd {
namespace detail {

Bank::Bank(const void* file) : reader_(file), waveData_(NULL) {}

Bank::~Bank() {}

Channel* Bank::NoteOn(const NoteOnInfo& info) const {
    InstInfo instrument;
    if (!reader_.ReadInstInfo(&instrument, info.program, info.key, info.velocity)) {
        return NULL;
    }
    WaveInfo wave;
    const WaveInfo* waveInfo;
    if (!reader_.ReadWaveInfo(&wave, instrument.waveLocation, waveData_, &waveInfo)) {
        return NULL;
    }
    Channel* channel = Channel::AllocChannel(ut::Min(wave.channelCount, static_cast<int>(CHANNEL_MAX)), info.outCount,
                                             info.priority, info.callback, info.callbackArg);
    if (channel == NULL) {
        return NULL;
    }

    channel->SetKey(info.key);
    channel->SetOriginalKey(instrument.originalKey);
    float volume = info.velocity / 127.0f;
    volume *= volume;
    volume *= instrument.volume / 127.0f;
    channel->SetInitVolume(volume);
    channel->SetTune(instrument.tune);
    channel->SetAttack(instrument.attack);
    channel->SetHold(instrument.hold);
    channel->SetDecay(instrument.decay);
    channel->SetSustain(instrument.sustain);
    channel->SetRelease(instrument.release);
    float pan = (instrument.pan - 64) / 63.0f;
    pan += info.pan / 63.0f;
    channel->SetInitPan(pan);
    channel->SetInitSurroundPan(0.0f);
    channel->SetAlternateAssignId(instrument.alternateAssign);
    channel->SetReleaseIgnore(instrument.noteOffType == InstInfo::NOTE_OFF_TYPE_IGNORE);
    if (instrument.waveLocation.type == InstInfo::WaveDataLocation::TYPE_CALLBACK) {
        channel->SetWaveDataLocationCallback(instrument.waveLocation.callback, waveInfo);
    }
    channel->Start(wave, info.length, 0);
    return channel;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
