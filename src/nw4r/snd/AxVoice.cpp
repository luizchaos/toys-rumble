#include <stdarg.h>
#include <string.h>

#include "nw4r/snd_voice.h"
#include "revolution/os/OSAddress.h"

namespace nw4r {
namespace snd {
namespace detail {

enum {
    ADPCM_SAMPLES_PER_FRAME = 14,
    ADPCM_NIBBLES_PER_FRAME = 16,
};

inline int CalcDelta(u16 current, u16 target) {
    if (current == target) {
        return 0;
    }
    return (target - current) / AX_SAMPLES_PER_FRAME;
}

AxVoice::AxVoice() : wave_(NULL), isFirstMix_(false), isReservedForFree_(false), callback_(NULL), callbackArg_(NULL) {}

AxVoice::~AxVoice() {}

void AxVoice::Setup(const void* wave, SampleFormat format, int sampleRate) {
    ut::AutoInterruptLock lock;
    wave_ = wave;
    format_ = format;
    sampleRate_ = sampleRate;
    memset(&lastMix_, 0, sizeof(MixParam));
    isFirstMix_ = true;
}

bool AxVoice::IsPlayFinished() const {
    ut::AutoInterruptLock lock;
    if (wave_ == NULL) {
        return false;
    }

    // After the end, the voice plays a buffer of silence
    u32 address = GetCurrentPlayingDspAddress();
    const void* silence = AxManager::GetInstance().GetZeroBufferAddress();
    u32 start = GetDspAddressBySample(silence, 0, format_);
    u32 end = start;
    switch (format_) {
    case SAMPLE_FORMAT_DSP_ADPCM:
        end += 0x200;
        break;
    case SAMPLE_FORMAT_PCM_S8:
        end += 0x100;
        break;
    case SAMPLE_FORMAT_PCM_S16:
        end += 0x80;
        break;
    default:
        return false;
    }
    if (start <= address && address < end) {
        return true;
    }
    return false;
}

void AxVoice::SetLoopStart(const void* base, u32 samples) {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return;
    }
    u32 address = GetDspAddressBySample(base, samples, format_);
    block_.SetVoiceLoopAddr(address);
}

void AxVoice::SetLoopEnd(const void* base, u32 samples) {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return;
    }
    u32 address = GetDspAddressBySample(base, samples - 1, format_);
    block_.SetVoiceEndAddr(address);
}

void AxVoice::SetLoopFlag(bool isLoop) {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return;
    }
    block_.SetVoiceLoop(isLoop);
}

void AxVoice::StopAtPoint(const void* base, u32 samples) {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return;
    }
    const void* silence = AxManager::GetInstance().GetZeroBufferAddress();
    u32 start = GetDspAddressBySample(silence, 0, format_);
    u32 end = GetDspAddressBySample(base, samples - 1, format_);
    block_.SetVoiceLoopAddr(start);
    block_.SetVoiceEndAddr(end);
    block_.SetVoiceLoop(false);
}

bool AxVoice::IsDataAddressCoverd(const void* start, const void* end) const {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return false;
    }
    return wave_ != NULL && (start <= wave_ && wave_ <= end);
}

u32 AxVoice::GetCurrentPlayingSample() const {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return 0;
    }
    if (wave_ == NULL) {
        return 0;
    }
    if (IsPlayFinished()) {
        u32 end = GetLoopEndDspAddress();
        u32 samples = GetSampleByDspAddress(wave_, end, format_);
        return samples + 1;
    }
    u32 current = GetCurrentPlayingDspAddress();
    u32 samples = GetSampleByDspAddress(wave_, current, format_);
    return samples;
}

u32 AxVoice::GetCurrentPlayingDspAddress() const {
    return block_.GetCurrentAddress();
}

u32 AxVoice::GetLoopEndDspAddress() const {
    return block_.GetEndAddress();
}

void AxVoice::VoiceCallback(AXVPB* dropped) {
    ut::AutoInterruptLock lock;
    AxVoice* voice = reinterpret_cast<AxVoice*>(dropped->userContext);
    voice->block_.Clear();
    AxVoiceManager::GetInstance().ReserveForFreeAxVoice(voice);
}

u32 AxVoice::GetDspAddressBySample(const void* base, u32 samples, SampleFormat format) {
    if (base != NULL) {
        base = reinterpret_cast<const void*>(OSCachedToPhysical(base));
    }
    u32 address = 0;
    switch (format) {
    case SAMPLE_FORMAT_DSP_ADPCM: // In nibbles
        address = (samples / ADPCM_SAMPLES_PER_FRAME * ADPCM_NIBBLES_PER_FRAME) +
                  (samples % ADPCM_SAMPLES_PER_FRAME) + (reinterpret_cast<u32>(base) * sizeof(u16)) + sizeof(u16);
        break;
    case SAMPLE_FORMAT_PCM_S8:
        address = reinterpret_cast<u32>(base) + samples;
        break;
    case SAMPLE_FORMAT_PCM_S16:
        address = reinterpret_cast<u32>(base) / sizeof(u16) + samples;
        break;
    }
    return address;
}

u32 AxVoice::GetSampleByDspAddress(const void* base, u32 address, SampleFormat format) {
    if (base != NULL) {
        base = reinterpret_cast<const void*>(OSCachedToPhysical(base));
    }
    u32 samples = 0;
    switch (format) {
    case SAMPLE_FORMAT_DSP_ADPCM:
        samples = address - reinterpret_cast<u32>(base) * sizeof(u16);
        samples = (samples % ADPCM_NIBBLES_PER_FRAME) +
                  (samples / ADPCM_NIBBLES_PER_FRAME * ADPCM_SAMPLES_PER_FRAME) - sizeof(u16);
        break;
    case SAMPLE_FORMAT_PCM_S8:
        samples = address - reinterpret_cast<u32>(base);
        break;
    case SAMPLE_FORMAT_PCM_S16:
        samples = address - reinterpret_cast<u32>(base) / sizeof(u16);
        break;
    }
    return samples;
}

void AxVoice::SetPriority(u32 priority) {
    block_.SetVoicePriority(priority);
}

void AxVoice::SetVoiceType(VoiceType type) {
    block_.SetVoiceType(type);
}

void AxVoice::EnableRemote(bool enable) {
    block_.SetVoiceRmtOn(enable);
}

void AxVoice::ResetDelta() {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return;
    }
    block_.UpdateDelta();

    AXPBMIX mix;
    mix.vL = lastMix_.vL;
    mix.vDeltaL = 0;
    mix.vR = lastMix_.vR;
    mix.vDeltaR = 0;
    mix.vAuxAL = lastMix_.vAuxAL;
    mix.vDeltaAuxAL = 0;
    mix.vAuxAR = lastMix_.vAuxAR;
    mix.vDeltaAuxAR = 0;
    mix.vAuxBL = lastMix_.vAuxBL;
    mix.vDeltaAuxBL = 0;
    mix.vAuxBR = lastMix_.vAuxBR;
    mix.vDeltaAuxBR = 0;
    mix.vAuxCL = lastMix_.vAuxCL;
    mix.vDeltaAuxCL = 0;
    mix.vAuxCR = lastMix_.vAuxCR;
    mix.vDeltaAuxCR = 0;
    mix.vS = lastMix_.vS;
    mix.vDeltaS = 0;
    mix.vAuxAS = lastMix_.vAuxAS;
    mix.vDeltaAuxAS = 0;
    mix.vAuxBS = lastMix_.vAuxBS;
    mix.vDeltaAuxBS = 0;
    mix.vAuxCS = lastMix_.vAuxCS;
    mix.vDeltaAuxCS = 0;
    block_.SetVoiceMix(mix, true);
}

void AxVoice::SetAddr(bool isLoop, const void* wave, u32 offset, u32 loopStart, u32 loopEnd) {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return;
    }
    u32 start;
    u32 end;
    u32 loop;
    if (offset > loopEnd) {
        const void* silence = AxManager::GetInstance().GetZeroBufferAddress();
        isLoop = false;
        start = GetDspAddressBySample(silence, 0, format_);
        loop = GetDspAddressBySample(silence, 0, format_);
        end = GetDspAddressBySample(silence, 1, format_);
    } else {
        if (isLoop) {
            loop = GetDspAddressBySample(wave, loopStart, format_);
        } else {
            const void* silence = AxManager::GetInstance().GetZeroBufferAddress();
            loop = GetDspAddressBySample(silence, 0, format_);
        }
        start = GetDspAddressBySample(wave, offset, format_);
        end = GetDspAddressBySample(wave, loopEnd - 1, format_);
    }

    AXPBADDR address;
    address.loopFlag = isLoop;
    address.format = GetAxFormatFromSampleFormat(format_);
    address.loopAddressHi = loop >> 16;
    address.loopAddressLo = loop & 0xFFFF;
    address.endAddressHi = end >> 16;
    address.endAddressLo = end & 0xFFFF;
    address.currentAddressHi = start >> 16;
    address.currentAddressLo = start & 0xFFFF;
    block_.SetVoiceAddr(address);
}

u16 AxVoice::GetAxFormatFromSampleFormat(SampleFormat format) {
    switch (format) {
    case SAMPLE_FORMAT_DSP_ADPCM:
        return AX_FORMAT_ADPCM;
    case SAMPLE_FORMAT_PCM_S8:
        return AX_FORMAT_PCM8;
    case SAMPLE_FORMAT_PCM_S16:
        return AX_FORMAT_PCM16;
    default:
        return AX_FORMAT_ADPCM;
    }
}

void AxVoice::SetSrcType(SrcType type, float pitch) {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return;
    }
    if (type == SRC_4TAP_AUTO) {
        float ratio = GetDspRatio(pitch);
        if (ratio > 4.0f / 3.0f) {
            type = SRC_4TAP_8K;
        } else if (ratio > 1.0f) {
            type = SRC_4TAP_12K;
        } else {
            type = SRC_4TAP_16K;
        }
    }
    block_.SetVoiceSrcType(type);
}

void AxVoice::SetAdpcm(const AdpcmParam* param) {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return;
    }
    AXPBADPCM adpcm;
    switch (format_) {
    case SAMPLE_FORMAT_DSP_ADPCM:
        memcpy(adpcm.coefs, param->coefs, sizeof(adpcm.coefs));
        adpcm.gain = param->gain;
        adpcm.predScale = param->predScale;
        adpcm.yn1 = param->yn1;
        adpcm.yn2 = param->yn2;
        break;
    case SAMPLE_FORMAT_PCM_S16:
        memset(adpcm.coefs, 0, sizeof(adpcm.coefs));
        adpcm.gain = 0x800;
        adpcm.predScale = 0;
        adpcm.yn1 = 0;
        adpcm.yn2 = 0;
        break;
    case SAMPLE_FORMAT_PCM_S8:
        memset(adpcm.coefs, 0, sizeof(adpcm.coefs));
        adpcm.gain = 0x100;
        adpcm.predScale = 0;
        adpcm.yn1 = 0;
        adpcm.yn2 = 0;
        break;
    }
    block_.SetVoiceAdpcm(adpcm);
}

bool AxVoice::IsNeedNextUpdate(const MixParam& param) const {
    if (lastMix_.vL != param.vL) {
        return true;
    }
    if (lastMix_.vR != param.vR) {
        return true;
    }
    if (lastMix_.vS != param.vS) {
        return true;
    }
    if (lastMix_.vAuxAL != param.vAuxAL) {
        return true;
    }
    if (lastMix_.vAuxAR != param.vAuxAR) {
        return true;
    }
    if (lastMix_.vAuxAS != param.vAuxAS) {
        return true;
    }
    if (lastMix_.vAuxBL != param.vAuxBL) {
        return true;
    }
    if (lastMix_.vAuxBR != param.vAuxBR) {
        return true;
    }
    if (lastMix_.vAuxBS != param.vAuxBS) {
        return true;
    }
    if (lastMix_.vAuxCL != param.vAuxCL) {
        return true;
    }
    if (lastMix_.vAuxCR != param.vAuxCR) {
        return true;
    }
    if (lastMix_.vAuxCS != param.vAuxCS) {
        return true;
    }
    return false;
}

void AxVoice::SetAdpcmLoop(const AdpcmLoopParam* param) {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return;
    }
    AXPBADPCMLOOP loop;
    if (format_ == SAMPLE_FORMAT_DSP_ADPCM) {
        loop.predScale = param->predScale;
        loop.yn1 = param->yn1;
        loop.yn2 = param->yn2;
    } else {
        loop.predScale = 0;
        loop.yn1 = 0;
        loop.yn2 = 0;
    }
    block_.SetVoiceAdpcmLoop(loop);
}

bool AxVoice::SetMix(const MixParam& param) {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return false;
    }
    AXPBMIX mix;
    if (isFirstMix_ || !IsRun()) {
        lastMix_ = param;
        isFirstMix_ = false;
    }
    bool needsUpdate = IsNeedNextUpdate(param);

    mix.vL = lastMix_.vL;
    mix.vR = lastMix_.vR;
    mix.vS = lastMix_.vS;
    mix.vAuxAL = lastMix_.vAuxAL;
    mix.vAuxAR = lastMix_.vAuxAR;
    mix.vAuxAS = lastMix_.vAuxAS;
    mix.vAuxBL = lastMix_.vAuxBL;
    mix.vAuxBR = lastMix_.vAuxBR;
    mix.vAuxBS = lastMix_.vAuxBS;
    mix.vAuxCL = lastMix_.vAuxCL;
    mix.vAuxCR = lastMix_.vAuxCR;
    mix.vAuxCS = lastMix_.vAuxCS;

    int deltaL = CalcDelta(lastMix_.vL, param.vL);
    int deltaR = CalcDelta(lastMix_.vR, param.vR);
    int deltaS = CalcDelta(lastMix_.vS, param.vS);
    int deltaAuxAL = CalcDelta(lastMix_.vAuxAL, param.vAuxAL);
    int deltaAuxAR = CalcDelta(lastMix_.vAuxAR, param.vAuxAR);
    int deltaAuxAS = CalcDelta(lastMix_.vAuxAS, param.vAuxAS);
    int deltaAuxBL = CalcDelta(lastMix_.vAuxBL, param.vAuxBL);
    int deltaAuxBR = CalcDelta(lastMix_.vAuxBR, param.vAuxBR);
    int deltaAuxBS = CalcDelta(lastMix_.vAuxBS, param.vAuxBS);
    int deltaAuxCL = CalcDelta(lastMix_.vAuxCL, param.vAuxCL);
    int deltaAuxCR = CalcDelta(lastMix_.vAuxCR, param.vAuxCR);
    int deltaAuxCS = CalcDelta(lastMix_.vAuxCS, param.vAuxCS);
    mix.vDeltaL = deltaL;
    mix.vDeltaR = deltaR;
    mix.vDeltaS = deltaS;
    mix.vDeltaAuxAL = deltaAuxAL;
    mix.vDeltaAuxAR = deltaAuxAR;
    mix.vDeltaAuxAS = deltaAuxAS;
    mix.vDeltaAuxBL = deltaAuxBL;
    mix.vDeltaAuxBR = deltaAuxBR;
    mix.vDeltaAuxBS = deltaAuxBS;
    mix.vDeltaAuxCL = deltaAuxCL;
    mix.vDeltaAuxCR = deltaAuxCR;
    mix.vDeltaAuxCS = deltaAuxCS;
    block_.SetVoiceMix(mix, false);

    // The division leaves a rest, so the volumes get to their values in the next frames
    if (param.vL == 0 || deltaL == 0) {
        lastMix_.vL = param.vL;
    } else {
        lastMix_.vL += deltaL * AX_SAMPLES_PER_FRAME;
    }
    if (param.vR == 0 || deltaR == 0) {
        lastMix_.vR = param.vR;
    } else {
        lastMix_.vR += deltaR * AX_SAMPLES_PER_FRAME;
    }
    if (param.vS == 0 || deltaS == 0) {
        lastMix_.vS = param.vS;
    } else {
        lastMix_.vS += deltaS * AX_SAMPLES_PER_FRAME;
    }
    if (param.vAuxAL == 0 || deltaAuxAL == 0) {
        lastMix_.vAuxAL = param.vAuxAL;
    } else {
        lastMix_.vAuxAL += deltaAuxAL * AX_SAMPLES_PER_FRAME;
    }
    if (param.vAuxAR == 0 || deltaAuxAR == 0) {
        lastMix_.vAuxAR = param.vAuxAR;
    } else {
        lastMix_.vAuxAR += deltaAuxAR * AX_SAMPLES_PER_FRAME;
    }
    if (param.vAuxAS == 0 || deltaAuxAS == 0) {
        lastMix_.vAuxAS = param.vAuxAS;
    } else {
        lastMix_.vAuxAS += deltaAuxAS * AX_SAMPLES_PER_FRAME;
    }
    if (param.vAuxBL == 0 || deltaAuxBL == 0) {
        lastMix_.vAuxBL = param.vAuxBL;
    } else {
        lastMix_.vAuxBL += deltaAuxBL * AX_SAMPLES_PER_FRAME;
    }
    if (param.vAuxBR == 0 || deltaAuxBR == 0) {
        lastMix_.vAuxBR = param.vAuxBR;
    } else {
        lastMix_.vAuxBR += deltaAuxBR * AX_SAMPLES_PER_FRAME;
    }
    if (param.vAuxBS == 0 || deltaAuxBS == 0) {
        lastMix_.vAuxBS = param.vAuxBS;
    } else {
        lastMix_.vAuxBS += deltaAuxBS * AX_SAMPLES_PER_FRAME;
    }
    if (param.vAuxCL == 0 || deltaAuxCL == 0) {
        lastMix_.vAuxCL = param.vAuxCL;
    } else {
        lastMix_.vAuxCL += deltaAuxCL * AX_SAMPLES_PER_FRAME;
    }
    if (param.vAuxCR == 0 || deltaAuxCR == 0) {
        lastMix_.vAuxCR = param.vAuxCR;
    } else {
        lastMix_.vAuxCR += deltaAuxCR * AX_SAMPLES_PER_FRAME;
    }
    if (param.vAuxCS == 0 || deltaAuxCS == 0) {
        lastMix_.vAuxCS = param.vAuxCS;
    } else {
        lastMix_.vAuxCS += deltaAuxCS * AX_SAMPLES_PER_FRAME;
    }
    return needsUpdate;
}

void AxVoice::SetRmtMix(const RemoteMixParam& param) {
    AXPBRMTMIX mix;
    mix.vMain0 = param.vMain0;
    mix.vDeltaMain0 = 0;
    mix.vAux0 = param.vAux0;
    mix.vDeltaAux0 = 0;
    mix.vMain1 = param.vMain1;
    mix.vDeltaMain1 = 0;
    mix.vAux1 = param.vAux1;
    mix.vDeltaAux1 = 0;
    mix.vMain2 = param.vMain2;
    mix.vDeltaMain2 = 0;
    mix.vAux2 = param.vAux2;
    mix.vDeltaAux2 = 0;
    mix.vMain3 = param.vMain3;
    mix.vDeltaMain3 = 0;
    mix.vAux3 = param.vAux3;
    mix.vDeltaAux3 = 0;
    block_.SetVoiceRmtMix(mix);
}

void AxVoice::SetSrc(float ratio, bool isFirst) {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return;
    }
    if (isFirst) {
        ratio = ut::Clamp(GetDspRatio(ratio), 0.0f, 65535.0f);
        u32 fixed = 65536 * ratio;
        AXPBSRC converter;
        converter.ratioHi = fixed >> 16;
        converter.ratioLo = fixed & 0xFFFF;
        converter.currentAddressFrac = 0;
        converter.lastSamples[0] = 0;
        converter.lastSamples[1] = 0;
        converter.lastSamples[2] = 0;
        converter.lastSamples[3] = 0;
        block_.SetVoiceSrc(converter);
    } else {
        ratio = GetDspRatio(ratio);
        block_.SetVoiceSrcRatio(ratio);
    }
}

void AxVoice::SetVe(float volume, float startVolume) {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return;
    }
    int target = volume * (AX_MAX_VOLUME - 1);
    int start = startVolume * (AX_MAX_VOLUME - 1);
    target = ut::Clamp(target, 0, 0xFFFF);
    start = ut::Clamp(start, 0, 0xFFFF);
    block_.SetVoiceVe(target, start);
}

void AxVoice::SetLpf(u16 frequency) {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return;
    }
    if (frequency >= 16000) {
        AXPBLPF filter;
        filter.on = AX_FILTER_OFF;
        filter.yn1 = 0;
        block_.SetVoiceLpf(filter);
    } else if (block_.IsLpfEnable()) {
        u16 a0, b0;
        AXGetLpfCoefs(frequency, &a0, &b0);
        block_.SetVoiceLpfCoefs(a0, b0);
    } else {
        AXPBLPF filter;
        filter.on = AX_FILTER_LPF;
        filter.yn1 = 0;
        AXGetLpfCoefs(frequency, &filter.a0, &filter.b0);
        block_.SetVoiceLpf(filter);
    }
}

void AxVoice::SetBiquad(u8 type, float value) {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return;
    }
    const BiquadFilterCallback* callback = AxManager::GetInstance().GetBiquadFilterCallback(type);
    bool isEnabled = true;
    if (type == 0) {
        isEnabled = false;
    }
    if (callback == NULL) {
        isEnabled = false;
    }
    if (!isEnabled) {
        AXPBBIQUAD filter;
        filter.on = AX_FILTER_OFF;
        filter.xn1 = 0;
        filter.xn2 = 0;
        filter.yn1 = 0;
        filter.yn2 = 0;
        block_.SetVoiceBiquad(filter);
    } else {
        BiquadFilterCallback::BiquadCoef coef;
        callback->GetCoef(type, value, &coef);
        if (block_.IsBiquadEnable()) {
            block_.SetVoiceBiquadCoefs(coef.b0, coef.b1, coef.b2, coef.a1, coef.a2);
        } else {
            AXPBBIQUAD filter;
            filter.on = AX_FILTER_BIQUAD;
            filter.xn1 = 0;
            filter.xn2 = 0;
            filter.yn1 = 0;
            filter.yn2 = 0;
            filter.b0 = coef.b0;
            filter.b1 = coef.b1;
            filter.b2 = coef.b2;
            filter.a1 = coef.a1;
            filter.a2 = coef.a2;
            block_.SetVoiceBiquad(filter);
        }
    }
}

void AxVoice::SetRemoteFilter(u8 filter) {
    ut::AutoInterruptLock lock;
    if (!block_.IsAvailable()) {
        return;
    }
    if (filter == 0) {
        AXPBRMTIIR remoteFilter;
        remoteFilter.lpf.on = AX_FILTER_OFF;
        block_.SetVoiceRmtIIR(remoteFilter);
    } else if (block_.IsRmtIirEnable()) {
        u16 b0, b1, b2, a1, a2;
        Util::GetRemoteFilterCoefs(filter, &b0, &b1, &b2, &a1, &a2);
        block_.SetVoiceRmtIIRCoefs(AX_FILTER_BIQUAD, b0, b1, b2, a1, a2);
    } else {
        AXPBRMTIIR remoteFilter;
        remoteFilter.biquad.on = AX_FILTER_BIQUAD;
        remoteFilter.biquad.xn1 = 0;
        remoteFilter.biquad.xn2 = 0;
        remoteFilter.biquad.yn1 = 0;
        remoteFilter.biquad.yn2 = 0;
        Util::GetRemoteFilterCoefs(filter, &remoteFilter.biquad.b0, &remoteFilter.biquad.b1, &remoteFilter.biquad.b2,
                                   &remoteFilter.biquad.a1, &remoteFilter.biquad.a2);
        block_.SetVoiceRmtIIR(remoteFilter);
    }
}

void AxVoice::CalcOffsetAdpcmParam(u16* predScale, u16* yn1, u16* yn2, u32 offset, const void* wave,
                                   const AdpcmParam& param) {
    AXPBADPCM state;
    memcpy(state.coefs, param.coefs, sizeof(state.coefs));
    state.gain = param.gain;
    state.predScale = param.predScale;
    state.yn1 = param.yn1;
    state.yn2 = param.yn2;

    u32 address = GetDspAddressBySample(wave, 0, SAMPLE_FORMAT_DSP_ADPCM);
    u32 end = GetDspAddressBySample(wave, offset, SAMPLE_FORMAT_DSP_ADPCM);
    while (address < end) {
        // Each frame starts with a byte for the decoder
        if (address % ADPCM_NIBBLES_PER_FRAME == 0) {
            state.predScale = *static_cast<u8*>(OSPhysicalToCached(address / sizeof(u16)));
            address += sizeof(u16);
        }
        u8 byte = *static_cast<u8*>(OSPhysicalToCached(address / sizeof(u16)));
        u8 nibble;
        if (address % sizeof(u16) != 0) {
            nibble = byte & 0x0F;
        } else {
            nibble = byte >> 4;
        }
        DecodeDspAdpcm(&state, nibble);
        address++;
    }

    *predScale = state.predScale;
    *yn1 = state.yn1;
    *yn2 = state.yn2;
}

void AxVoiceParamBlock::Sync() {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }

    // The volume goes to its value along the frame, as near as a whole step per sample gets
    voice_->pb.ve.currentVolume = lastVolume_.currentVolume;
    s16 step = (volume_ - lastVolume_.currentVolume) / AX_SAMPLES_PER_FRAME;
    s16 smallStep = (step + (step > 0 ? 1 : 0) != 0) ? 1 : -1;
    int end = lastVolume_.currentVolume + (step * AX_SAMPLES_PER_FRAME);
    int smallEnd = lastVolume_.currentVolume + (smallStep * AX_SAMPLES_PER_FRAME);
    if (ut::Abs(volume_ - end) < ut::Abs(volume_ - smallEnd)) {
        voice_->pb.ve.currentDelta = step;
    } else {
        voice_->pb.ve.currentDelta = smallStep;
    }

    int next = lastVolume_.currentVolume + (voice_->pb.ve.currentDelta * AX_SAMPLES_PER_FRAME);
    if (next < 0) {
        voice_->pb.ve.currentDelta = -lastVolume_.currentVolume / AX_SAMPLES_PER_FRAME;
    } else if (next > 0xFFFF) {
        voice_->pb.ve.currentDelta = (0xFFFF - lastVolume_.currentVolume) / AX_SAMPLES_PER_FRAME;
    }
    if (voice_->pb.ve.currentDelta == 0 && lastVolume_.currentDelta == 0) {
        voice_->pb.ve.currentVolume = volume_;
    }

    sync_ &= ~AX_SYNC_VE_DELTA;
    sync_ |= AX_SYNC_VE;
    lastVolume_.currentVolume = voice_->pb.ve.currentVolume;
    lastVolume_.currentDelta = voice_->pb.ve.currentDelta;
    voice_->sync |= sync_;
    sync_ = 0;
}

bool AxVoiceParamBlock::IsRmtIirEnable() const {
    return IsAvailable() && voice_->pb.rmtIIR.biquad.on == AX_FILTER_BIQUAD;
}

AxVoiceParamBlock::AxVoiceParamBlock() : voice_(NULL), sync_(0), isFirstVolume_(false), volume_(AX_MAX_VOLUME) {
    lastVolume_.currentVolume = AX_MAX_VOLUME;
    lastVolume_.currentDelta = 0;
}

void AxVoiceParamBlock::Set(AXVPB* voice) {
    voice_ = voice;
    sync_ = 0;
    isFirstVolume_ = true;
    volume_ = AX_MAX_VOLUME;
    lastVolume_.currentVolume = AX_MAX_VOLUME;
    lastVolume_.currentDelta = 0;
}

void AxVoiceParamBlock::Clear() {
    voice_ = NULL;
    sync_ = 0;
}

void AxVoiceParamBlock::SetVoiceType(u16 type) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    voice_->pb.type = type;
    sync_ |= AX_SYNC_TYPE;
}

void AxVoiceParamBlock::SetVoiceVe(u16 volume, u16 startVolume) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    if (isFirstVolume_) {
        lastVolume_.currentVolume = startVolume;
        isFirstVolume_ = false;
    }
    volume_ = volume;
}

void AxVoiceParamBlock::SetVoiceMix(const AXPBMIX& mix, bool isImmediate) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }

    const u16* source = reinterpret_cast<const u16*>(&mix);
    u16* target = reinterpret_cast<u16*>(&voice_->pb.mix);
    u32 control = 0;
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_L;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_DELTA | AX_MIXER_CTRL_L;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_R;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_DELTA | AX_MIXER_CTRL_R;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_AL;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_DELTA_A | AX_MIXER_CTRL_AL;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_AR;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_DELTA_A | AX_MIXER_CTRL_AR;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_BL;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_DELTA_B | AX_MIXER_CTRL_BL;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_BR;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_DELTA_B | AX_MIXER_CTRL_BR;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_CL;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_DELTA_C | AX_MIXER_CTRL_CL;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_CR;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_DELTA_C | AX_MIXER_CTRL_CR;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_S;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_DELTA_S | AX_MIXER_CTRL_S;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_AS;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_DELTA_AS | AX_MIXER_CTRL_AS;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_BS;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_DELTA_BS | AX_MIXER_CTRL_BS;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_CS;
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_MIXER_CTRL_DELTA_CS | AX_MIXER_CTRL_CS;
    }
    voice_->pb.mixerCtrl = control;

    if (isImmediate) {
        voice_->sync |= AX_SYNC_MIX | AX_SYNC_MIXER_CTRL;
    } else {
        sync_ |= AX_SYNC_MIX | AX_SYNC_MIXER_CTRL;
    }
}

void AxVoiceParamBlock::SetVoiceLoop(u16 isLoop) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    voice_->pb.addr.loopFlag = isLoop;
    if (!(voice_->sync & AX_SYNC_ADDR)) {
        voice_->sync |= AX_SYNC_LOOP_FLAG;
    }
}

void AxVoiceParamBlock::SetVoiceLoopAddr(u32 address) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    voice_->pb.addr.loopAddressHi = address >> 16;
    voice_->pb.addr.loopAddressLo = address & 0xFFFF;
    if (!(voice_->sync & AX_SYNC_ADDR)) {
        voice_->sync |= AX_SYNC_LOOP_ADDR;
    }
}

void AxVoiceParamBlock::SetVoiceEndAddr(u32 address) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    voice_->pb.addr.endAddressHi = address >> 16;
    voice_->pb.addr.endAddressLo = address & 0xFFFF;
    if (!(voice_->sync & AX_SYNC_ADDR)) {
        voice_->sync |= AX_SYNC_END_ADDR;
    }
}

void AxVoiceParamBlock::SetVoiceAdpcm(const AXPBADPCM& adpcm) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    memcpy(&voice_->pb.adpcm, &adpcm, sizeof(AXPBADPCM));
    sync_ |= AX_SYNC_ADPCM;
}

void AxVoiceParamBlock::SetVoiceSrcType(u32 type) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    switch (type) {
    case AxVoice::SRC_NONE:
        voice_->pb.srcSelect = 2;
        break;
    case AxVoice::SRC_LINEAR:
        voice_->pb.srcSelect = 1;
        break;
    case AxVoice::SRC_4TAP_8K:
        voice_->pb.srcSelect = 0;
        voice_->pb.coefSelect = 0;
        break;
    case AxVoice::SRC_4TAP_12K:
        voice_->pb.srcSelect = 0;
        voice_->pb.coefSelect = 1;
        break;
    case AxVoice::SRC_4TAP_16K:
        voice_->pb.srcSelect = 0;
        voice_->pb.coefSelect = 2;
        break;
    }
    sync_ |= AX_SYNC_SELECT;
}

void AxVoiceParamBlock::SetVoiceSrc(const AXPBSRC& converter) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    memcpy(&voice_->pb.src, &converter, sizeof(AXPBSRC));
    sync_ &= ~AX_SYNC_SRC_RATIO;
    sync_ |= AX_SYNC_SRC;
}

void AxVoiceParamBlock::SetVoiceSrcRatio(float ratio) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    u32 fixed = 65536 * ratio;
    voice_->pb.src.ratioHi = fixed >> 16;
    voice_->pb.src.ratioLo = fixed & 0xFFFF;
    if (!(sync_ & AX_SYNC_SRC)) {
        sync_ |= AX_SYNC_SRC_RATIO;
    }
}

void AxVoiceParamBlock::SetVoiceAdpcmLoop(const AXPBADPCMLOOP& loop) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    memcpy(&voice_->pb.adpcmLoop, &loop, sizeof(AXPBADPCMLOOP));
    sync_ |= AX_SYNC_ADPCM_LOOP;
}

void AxVoiceParamBlock::SetVoiceLpf(const AXPBLPF& filter) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    memcpy(&voice_->pb.lpf, &filter, sizeof(AXPBLPF));
    sync_ |= AX_SYNC_LPF;
}

void AxVoiceParamBlock::SetVoiceLpfCoefs(u16 a0, u16 b0) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    voice_->pb.lpf.a0 = a0;
    voice_->pb.lpf.b0 = b0;
    sync_ |= AX_SYNC_LPF_COEFS;
}

void AxVoiceParamBlock::SetVoiceBiquad(const AXPBBIQUAD& filter) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    memcpy(&voice_->pb.biquad, &filter, sizeof(AXPBBIQUAD));
    sync_ |= AX_SYNC_BIQUAD;
}

void AxVoiceParamBlock::SetVoiceBiquadCoefs(u16 b0, u16 b1, u16 b2, u16 a1, u16 a2) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    voice_->pb.biquad.b0 = b0;
    voice_->pb.biquad.b1 = b1;
    voice_->pb.biquad.b2 = b2;
    voice_->pb.biquad.a1 = a1;
    voice_->pb.biquad.a2 = a2;
    sync_ |= AX_SYNC_BIQUAD_COEFS;
}

void AxVoiceParamBlock::SetVoiceRmtOn(u16 isOn) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    voice_->pb.remote = isOn;
    sync_ |= AX_SYNC_REMOTE;
}

void AxVoiceParamBlock::SetVoiceRmtMix(const AXPBRMTMIX& mix) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }

    u16* target = reinterpret_cast<u16*>(&voice_->pb.rmtMix);
    const u16* source = reinterpret_cast<const u16*>(&mix);
    u16 control = 0;
    if ((*target++ = *source++) != 0) {
        control |= AX_REMOTE_CTRL_MAIN(0);
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_REMOTE_CTRL_DELTA_MAIN(0);
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_REMOTE_CTRL_AUX(0);
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_REMOTE_CTRL_DELTA_AUX(0);
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_REMOTE_CTRL_MAIN(1);
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_REMOTE_CTRL_DELTA_MAIN(1);
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_REMOTE_CTRL_AUX(1);
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_REMOTE_CTRL_DELTA_AUX(1);
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_REMOTE_CTRL_MAIN(2);
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_REMOTE_CTRL_DELTA_MAIN(2);
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_REMOTE_CTRL_AUX(2);
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_REMOTE_CTRL_DELTA_AUX(2);
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_REMOTE_CTRL_MAIN(3);
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_REMOTE_CTRL_DELTA_MAIN(3);
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_REMOTE_CTRL_AUX(3);
    }
    if ((*target++ = *source++) != 0) {
        control |= AX_REMOTE_CTRL_DELTA_AUX(3);
    }
    voice_->pb.rmtMixerCtrl = control;
    sync_ |= AX_SYNC_REMOTE_MIXER_CTRL | AX_SYNC_REMOTE_MIX;
}

void AxVoiceParamBlock::SetVoiceRmtIIR(const AXPBRMTIIR& filter) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    memcpy(&voice_->pb.rmtIIR, &filter, sizeof(AXPBRMTIIR));
    sync_ |= AX_SYNC_REMOTE_IIR;
}

void AxVoiceParamBlock::SetVoiceRmtIIRCoefs(u16 type, ...) {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }

    int i;
    int count;
    if (type == AX_FILTER_LPF) {
        count = 2;
    } else if (type == AX_FILTER_BIQUAD) {
        count = 5;
    } else {
        return;
    }

    va_list args;
    u16 coefs[5];
    va_start(args, type);
    for (i = 0; i < count; i++) {
        coefs[i] = va_arg(args, u32);
    }
    va_end(args);

    if (type == AX_FILTER_LPF) {
        voice_->pb.rmtIIR.lpf.a0 = coefs[0];
        voice_->pb.rmtIIR.lpf.b0 = coefs[1];
        sync_ |= AX_SYNC_REMOTE_LPF_COEFS;
    } else {
        voice_->pb.rmtIIR.biquad.b0 = coefs[0];
        voice_->pb.rmtIIR.biquad.b1 = coefs[1];
        voice_->pb.rmtIIR.biquad.b2 = coefs[2];
        voice_->pb.rmtIIR.biquad.a1 = coefs[3];
        voice_->pb.rmtIIR.biquad.a2 = coefs[4];
        sync_ |= AX_SYNC_REMOTE_BIQUAD_COEFS;
    }
}

void AxVoiceParamBlock::UpdateDelta() {
    ut::AutoInterruptLock lock;
    if (!IsAvailable()) {
        return;
    }
    lastVolume_.currentVolume += voice_->pb.ve.currentDelta * AX_SAMPLES_PER_FRAME;
    voice_->pb.ve.currentVolume = lastVolume_.currentVolume;
    voice_->pb.ve.currentDelta = 0;
    voice_->sync |= AX_SYNC_VE;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
