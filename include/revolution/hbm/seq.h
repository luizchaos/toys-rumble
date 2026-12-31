#ifndef REVOLUTION_HBM_SEQ_H
#define REVOLUTION_HBM_SEQ_H

#include "revolution/hbm/syn.h"

#ifdef __cplusplus
extern "C" {
#endif

// Plays MIDI files with a synthesizer

#define HBMSEQ_MAX_TRACKS 64

typedef u32 HBMSEQSTATE;

enum {
    HBMSEQ_STATE_STOP,
    HBMSEQ_STATE_RUN,
    HBMSEQ_STATE_RUNLOOPED,
    HBMSEQ_STATE_PAUSE,
};

typedef struct HBMSEQSEQUENCE HBMSEQSEQUENCE;

// Ticks have 16 bits of fraction
typedef struct HBMSEQTRACK {
    HBMSEQSEQUENCE* sequence;
    u8* start;
    u8* end;
    u8* current;
    u8 status;
    f32 beatsPerSec;
    u32 defaultTicksPerFrame;
    u32 ticksPerFrame;
    u32 delay;
    u32 state;
} HBMSEQTRACK;

struct HBMSEQSEQUENCE {
    HBMSEQSEQUENCE* next;
    HBMSEQSTATE state;
    u16 numTracks;
    s16 timeFormat; // Ticks in a beat
    u32 tracksRunning;
    u32 end;
    HBMSYNSYNTH synth;
    HBMSEQTRACK track[HBMSEQ_MAX_TRACKS];
};

void HBMSEQInit(void);
void HBMSEQQuit(void);
void HBMSEQRunAudioFrame(void);

void HBMSEQAddSequence(HBMSEQSEQUENCE* sequence, u8* midi, u8* wavetable, u8* samples, u8* zeros);
void HBMSEQRemoveSequence(HBMSEQSEQUENCE* sequence);
void HBMSEQSetState(HBMSEQSEQUENCE* sequence, HBMSEQSTATE state);
HBMSEQSTATE HBMSEQGetState(HBMSEQSEQUENCE* sequence);
void HBMSEQSetVolume(HBMSEQSEQUENCE* sequence, s32 volume);

#ifdef __cplusplus
}
#endif

#endif
