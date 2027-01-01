#include "nw4r/snd_sound.h"

namespace nw4r {
namespace snd {
namespace detail {

void PlayerParamSet::Init() {
    volume = 1.0f;
    pitch = 1.0f;
    pan = 0.0f;
    surroundPan = 0.0f;
    lpfFrequency = 0.0f;
    biquadType = 0;
    biquadValue = 0.0f;
    remoteFilter = 0;
    outputLines = OUTPUT_LINE_MAIN;
    mainOutVolume = 1.0f;
    mainSend = 0.0f;
    panMode = PAN_MODE_DUAL;
    panCurve = PAN_CURVE_SQRT;
    for (int i = 0; i < AUX_BUS_NUM; i++) {
        fxSends[i] = 0.0f;
    }
    for (int i = 0; i < REMOTE_MAX; i++) {
        remoteOutVolumes[i] = 1.0f;
    }
    for (int i = 0; i < REMOTE_MAX; i++) {
        VoiceOutParam* out = &outs[i];
        out->volume = 1.0f;
        out->pitch = 1.0f;
        out->pan = 0.0f;
        out->surroundPan = 0.0f;
        out->fxSend = 0.0f;
        out->lpf = 0.0f;
    }
}

BasicPlayer::BasicPlayer() : id_(BasicSound::INVALID_ID) {
    InitParam();
}

void BasicPlayer::InitParam() {
    params_.Init();
}

void BasicPlayer::SetFxSend(AuxBus bus, float send) {
    params_.fxSends[bus] = send;
}

float BasicPlayer::GetFxSend(AuxBus bus) const {
    return params_.fxSends[bus];
}

void BasicPlayer::SetBiquadFilter(int type, float value) {
    params_.biquadType = type;
    params_.biquadValue = value;
}

void BasicPlayer::SetRemoteFilter(int filter) {
    params_.remoteFilter = filter;
}

void BasicPlayer::SetRemoteOutVolume(int remote, float volume) {
    params_.remoteOutVolumes[remote] = volume;
}

float BasicPlayer::GetRemoteOutVolume(int remote) const {
    return params_.remoteOutVolumes[remote];
}

} // namespace detail
} // namespace snd
} // namespace nw4r
