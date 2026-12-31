#ifndef REVOLUTION_HBM_SYNPRIVATE_H
#define REVOLUTION_HBM_SYNPRIVATE_H

#include "revolution/ax.h"
#include "revolution/hbm/syn.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HBMSYN_MAX_VOICES 16

enum {
    HBMSYN_VE_ATTACK,
    HBMSYN_VE_DECAY,
    HBMSYN_VE_SUSTAIN,
    HBMSYN_VE_RELEASE,
    HBMSYN_VE_END,
};

enum {
    HBMSYN_VOICE_ONESHOT,
    HBMSYN_VOICE_LOOPED,
};

struct HBMSYNVOICE {
    void* next;
    AXVPB* axvpb;
    HBMSYNSYNTH* synth; // NULL if the voice is free
    u8 midiChannel;
    u8 keyNum;
    u8 keyVel;
    u8 pan;
    WTREGION* region;
    WTART* art;
    WTSAMPLE* sample;
    WTADPCM* adpcm;
    u32 type;
    f32 srcRatio;
    s32 cents; // With 16 bits of fraction
    s32 attn;
    // Volume envelope
    u32 veState;
    s32 veAttn;
    s32 veAttack; // Percentage of the attack, with 16 bits of fraction
    s32 veAttackDelta;
    s32 veDecay;
    s32 veSustain;
    s32 veRelease;
};

extern HBMSYNVOICE* __HBMSYNVoice;
// The tables have no size here, as in the original
extern f32 __HBMSYNn128[]; // n / 128
extern s32 __HBMSYNVolumeAttenuation[];
extern s32 __HBMSYNAttackAttnTable[];

void __HBMSYNSetController(HBMSYNSYNTH* synth, u8 midiChannel, u8 function, u8 value);
void __HBMSYNResetAllControllers(HBMSYNSYNTH* synth);
void __HBMSYNRunInputBufferEvents(HBMSYNSYNTH* synth);
BOOL __HBMSYNGetWavetableData(HBMSYNVOICE* voice);

s32 __HBMSYNGetEnvelopeTime(s32 scale, s32 mod, u8 key);
void __HBMSYNSetupVolumeEnvelope(HBMSYNVOICE* voice);
void __HBMSYNRunVolumeEnvelope(HBMSYNVOICE* voice);

void __HBMSYNSetupVolume(HBMSYNVOICE* voice);
void __HBMSYNSetupPan(HBMSYNVOICE* voice);
s32 __HBMSYNGetVoiceInput(HBMSYNVOICE* voice);
s32 __HBMSYNGetVoiceFader(HBMSYNVOICE* voice);
void __HBMSYNUpdateMix(HBMSYNVOICE* voice);

f32 __HBMSYNGetRelativePitch(HBMSYNVOICE* voice);
void __HBMSYNSetupPitch(HBMSYNVOICE* voice);
void __HBMSYNSetupSrc(HBMSYNVOICE* voice);
void __HBMSYNUpdateSrc(HBMSYNVOICE* voice);

void __HBMSYNSetupSample(HBMSYNVOICE* voice);

void __HBMSYNClearVoiceReferences(void* axvpb);
void __HBMSYNSetVoiceToRelease(HBMSYNVOICE* voice);
void __HBMSYNServiceVoice(int index);

#ifdef __cplusplus
}
#endif

#endif
