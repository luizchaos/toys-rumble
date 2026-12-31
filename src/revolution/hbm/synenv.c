#include <math.h>

#include "revolution/hbm/synprivate.h"

// A time in "time cents": 1200 * log2(seconds), with 16 bits of fraction. This value means no time at all.
#define NO_TIME ((s32)0x80000000)

// Tenths of a decibel
#define SILENCE -(960 << 16)
#define ALMOST_SILENCE -(720 << 16)

#define FRAME_LENGTH 3 // Milliseconds

s32 __HBMSYNGetEnvelopeTime(s32 scale, s32 mod, u8 key) {
    if (scale == NO_TIME) {
        return 0;
    }
    if (mod == NO_TIME) {
        return powf(2.0f, scale / (65536.0f * 1200.0f)) * 1000.0f;
    }
    return powf(2.0f, (mod * __HBMSYNn128[key] + scale) / (65535.0f * 1200.0f)) * 1000.0f;
}

void __HBMSYNSetupVolumeEnvelope(HBMSYNVOICE* voice) {
    if (voice->art->eg1Attack == NO_TIME) {
        voice->veState = HBMSYN_VE_DECAY;
        voice->veAttn = 0;
        if (voice->art->eg1Decay == NO_TIME) {
            voice->veState = HBMSYN_VE_SUSTAIN;
            voice->veAttn = voice->art->eg1Sustain;
        }
    } else {
        s32 frames =
            __HBMSYNGetEnvelopeTime(voice->art->eg1Attack, voice->art->eg1Vel2Attack, voice->keyVel) / FRAME_LENGTH;
        if (frames != 0) {
            voice->veAttack = 0;
            voice->veAttackDelta = (100 << 16) / frames;
            voice->veAttn = SILENCE;
            voice->veState = HBMSYN_VE_ATTACK;
        } else {
            voice->veAttack = 0;
            voice->veAttackDelta = 100 << 16;
            voice->veAttn = SILENCE;
            voice->veState = HBMSYN_VE_ATTACK;
        }
    }

    if (voice->veState < HBMSYN_VE_SUSTAIN) {
        s32 frames =
            __HBMSYNGetEnvelopeTime(voice->art->eg1Decay, voice->art->eg1Key2Decay, voice->keyNum) / FRAME_LENGTH;
        if (frames != 0) {
            voice->veDecay = SILENCE / frames;
        } else {
            voice->veDecay = SILENCE;
        }
    }
    voice->veSustain = voice->art->eg1Sustain;
    voice->veRelease = voice->art->eg1Release;
}

void __HBMSYNRunVolumeEnvelope(HBMSYNVOICE* voice) {
    switch (voice->veState) {
    case HBMSYN_VE_ATTACK:
        voice->veAttack += voice->veAttackDelta;
        if (voice->veAttack >= (99 << 16)) {
            voice->veAttn = 0;
        } else {
            voice->veAttn = __HBMSYNAttackAttnTable[voice->veAttack >> 16];
        }
        if (voice->veAttn == 0) {
            voice->veState = HBMSYN_VE_DECAY;
        }
        break;

    case HBMSYN_VE_DECAY:
        voice->veAttn += voice->veDecay;
        if (voice->veAttn <= voice->veSustain) {
            voice->veAttn = voice->veSustain;
            voice->veState = HBMSYN_VE_SUSTAIN;
        }
        if (voice->veAttn <= ALMOST_SILENCE) {
            voice->veState = HBMSYN_VE_END;
            voice->synth->voice[voice->midiChannel][voice->keyNum] = NULL;
        }
        break;

    case HBMSYN_VE_SUSTAIN:
        break;

    case HBMSYN_VE_RELEASE:
        if (voice->veAttn <= ALMOST_SILENCE) {
            voice->veState = HBMSYN_VE_END;
        } else {
            voice->veAttn += voice->veRelease;
        }
        break;
    }
}
