#ifndef REVOLUTION_HBM_SYN_H
#define REVOLUTION_HBM_SYN_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// A MIDI synthesizer

#define HBMSYN_NUM_MIDI_CHANNELS 16
#define HBMSYN_NUM_MIDI_NOTES 128
#define HBMSYN_INPUT_BUFFER_SIZE 256

typedef struct HBMSYNVOICE HBMSYNVOICE;
typedef struct HBMSYNSYNTH HBMSYNSYNTH;

// The parts of a wavetable

typedef struct WTADPCM {
    u16 coefs[8][2];
    u16 gain;
    u16 predScale;
    u16 yn1;
    u16 yn2;
    u16 loopPredScale;
    u16 loopYn1;
    u16 loopYn2;
} WTADPCM;

// Articulation. "eg" is an envelope generator: the first one changes the volume, and the second one the pitch.
typedef struct WTART {
    s32 lfoFreq;
    s32 lfoDelay;
    s32 lfoAtten;
    s32 lfoPitch;
    s32 lfoMod2Atten;
    s32 lfoMod2Pitch;
    s32 eg1Attack;
    s32 eg1Decay;
    s32 eg1Sustain;
    s32 eg1Release;
    s32 eg1Vel2Attack;
    s32 eg1Key2Decay;
    s32 eg2Attack;
    s32 eg2Decay;
    s32 eg2Sustain;
    s32 eg2Release;
    s32 eg2Vel2Attack;
    s32 eg2Key2Decay;
    s32 eg2Pitch;
    s32 pan;
} WTART;

typedef struct WTINST {
    u16 keyRegion[HBMSYN_NUM_MIDI_NOTES]; // 0xFFFF if the instrument does not have the note
} WTINST;

// The notes that use one sample
typedef struct WTREGION {
    u8 unityNote;
    u8 keyGroup;
    s16 fineTune;
    s32 attn;
    u32 loopStart;
    u32 loopLength;
    u32 articulationIndex;
    u32 sampleIndex;
} WTREGION;

typedef struct WTSAMPLE {
    u16 format;
    u16 sampleRate;
    u32 offset;
    u32 length;
    u16 adpcmIndex;
} WTSAMPLE;

// Attenuations have 16 bits of fraction, in tenths of a decibel
struct HBMSYNSYNTH {
    HBMSYNSYNTH* next;
    WTINST* percussiveInst;
    WTINST* melodicInst;
    WTREGION* region;
    WTART* art;
    WTSAMPLE* sample;
    WTADPCM* adpcm;
    // The same address, in the unit of each format
    u32 samplesBaseWord;
    u32 samplesBaseByte;
    u32 samplesBaseNibble;
    WTINST* inst[HBMSYN_NUM_MIDI_CHANNELS];
    s32 masterVolume;
    s32 volAttn[HBMSYN_NUM_MIDI_CHANNELS];
    s32 auxAAttn[HBMSYN_NUM_MIDI_CHANNELS];
    u8 pan[HBMSYN_NUM_MIDI_CHANNELS];
    u8 input[HBMSYN_INPUT_BUFFER_SIZE][3];
    u8* inputPosition;
    u32 inputCounter;
    u32 notes;
    HBMSYNVOICE* voice[HBMSYN_NUM_MIDI_CHANNELS][HBMSYN_NUM_MIDI_NOTES];
};

void HBMSYNInit(void);
void HBMSYNQuit(void);
void HBMSYNRunAudioFrame(void);

void HBMSYNInitSynth(HBMSYNSYNTH* synth, u8* wavetable, u8* samples, u8* zeros);
void HBMSYNQuitSynth(HBMSYNSYNTH* synth);
void HBMSYNMidiInput(HBMSYNSYNTH* synth, u8* input); // 3 bytes
void HBMSYNSetMasterVolume(HBMSYNSYNTH* synth, s32 volume);

#ifdef __cplusplus
}
#endif

#endif
