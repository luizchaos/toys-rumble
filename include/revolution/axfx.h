#ifndef REVOLUTION_AXFX_H
#define REVOLUTION_AXFX_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// Sound effects for the Aux buses of AX: reverb, delay and chorus. Each has a structure where the game sets the
// parameters, and a callback for AXRegisterAux*Callback. The times of the reverbs are in seconds and the others in
// milliseconds. The gains and the other amounts go from 0 to 1.

// Left, right and surround
#define AXFX_NUM_CHANNELS 3

// Bits of `active` in the effects
#define AXFX_DISABLED 1
#define AXFX_SKIP_FRAME 2

typedef struct AXFX_BUS {
    s32* left;
    s32* right;
    s32* surround;
} AXFX_BUS;

typedef struct AXFX_REVERBHI_EXP {
    f32* earlyLine[AXFX_NUM_CHANNELS];
    u32 earlyPos[3];
    u32 earlyLength;
    u32 earlyMaxLength;
    f32 earlyCoef[3];
    f32* preDelayLine[AXFX_NUM_CHANNELS];
    u32 preDelayPos;
    u32 preDelayLength;
    u32 preDelayMaxLength;
    f32* combLine[AXFX_NUM_CHANNELS][3];
    u32 combPos[3];
    u32 combLength[3];
    u32 combMaxLength[3];
    f32 combCoef[3];
    f32* allpassLine[AXFX_NUM_CHANNELS][2];
    u32 allpassPos[2];
    u32 allpassLength[2];
    u32 allpassMaxLength[2];
    f32* lastAllpassLine[AXFX_NUM_CHANNELS];
    u32 lastAllpassPos[AXFX_NUM_CHANNELS];
    u32 lastAllpassLength[AXFX_NUM_CHANNELS];
    u32 lastAllpassMaxLength[AXFX_NUM_CHANNELS];
    f32 allpassCoef;
    f32 lastLpfOut[AXFX_NUM_CHANNELS];
    f32 lpfCoef;
    u32 active;

    // Set by the game
    u32 earlyMode;
    f32 preDelayTimeMax;
    f32 preDelayTime;
    u32 fusedMode;
    f32 fusedTime;
    f32 coloration;
    f32 damping;
    f32 crosstalk;
    f32 earlyGain;
    f32 fusedGain;
    AXFX_BUS* busIn;
    AXFX_BUS* busOut;
    f32 outGain;
    f32 sendGain;
} AXFX_REVERBHI_EXP;

typedef struct AXFX_REVERBHI {
    AXFX_REVERBHI_EXP exp;

    // Set by the game
    f32 coloration;
    f32 mix;
    f32 time;
    f32 damping;
    f32 preDelay;
    f32 crosstalk;
} AXFX_REVERBHI;

typedef struct AXFX_REVERBSTD_EXP {
    f32* earlyLine[AXFX_NUM_CHANNELS];
    u32 earlyPos;
    u32 earlyLength;
    u32 earlyMaxLength;
    f32 earlyCoef;
    f32* preDelayLine[AXFX_NUM_CHANNELS];
    u32 preDelayPos;
    u32 preDelayLength;
    u32 preDelayMaxLength;
    f32* combLine[AXFX_NUM_CHANNELS][2];
    u32 combPos[2];
    u32 combLength[2];
    u32 combMaxLength[2];
    f32 combCoef[2];
    f32* allpassLine[AXFX_NUM_CHANNELS][2];
    u32 allpassPos[2];
    u32 allpassLength[2];
    u32 allpassMaxLength[2];
    f32 allpassCoef;
    f32 lastLpfOut[AXFX_NUM_CHANNELS];
    f32 lpfCoef;
    u32 active;

    // Set by the game
    u32 earlyMode;
    f32 preDelayTimeMax;
    f32 preDelayTime;
    u32 fusedMode;
    f32 fusedTime;
    f32 coloration;
    f32 damping;
    f32 earlyGain;
    f32 fusedGain;
    AXFX_BUS* busIn;
    AXFX_BUS* busOut;
    f32 outGain;
    f32 sendGain;
} AXFX_REVERBSTD_EXP;

typedef struct AXFX_DELAY_EXP {
    s32* lineL;
    s32* lineR;
    s32* lineS;
    u32 position;
    u32 length;
    u32 maxLength;
    s32 feedbackFixed;
    s32 lastLpfOut[AXFX_NUM_CHANNELS];
    s32 lpfFixed;
    s32 outGainFixed;
    s32 sendGainFixed;
    u32 active;

    // Set by the game
    f32 maxDelay;
    f32 delay;
    f32 feedback;
    f32 lpf;
    AXFX_BUS* busIn;
    AXFX_BUS* busOut;
    f32 outGain;
    f32 sendGain;
} AXFX_DELAY_EXP;

// Positions with 16 bits of fraction, except inPos
typedef struct AXFXChorusDelay {
    f32* line[AXFX_NUM_CHANNELS];
    u32 inPos;
    u32 outPos;
    u32 lastPos;
    u32 sizeFixed;
    u32 size;
} AXFXChorusDelay;

// Slow wave that moves the position that is read
typedef struct AXFXChorusLfo {
    s32* table;
    s32 phaseAdd;
    s32 stepSamples;
    s32 depthSamples;
    u32 phase;
    u32 negative;
    u32 lastIndex;
    s32 lastValue;
    s32 slope;
    s32 slopeFactor;
} AXFXChorusLfo;

typedef struct AXFX_CHORUS_EXP {
    AXFXChorusDelay delay;
    AXFXChorusLfo lfo;
    f32 history[AXFX_NUM_CHANNELS][4];
    u32 historyIndex;
    u32 active;

    // Set by the game
    f32 delayTime;
    f32 depth;
    f32 rate;
    f32 feedback;
    AXFX_BUS* busIn;
    AXFX_BUS* busOut;
    f32 outGain;
    f32 sendGain;
} AXFX_CHORUS_EXP;

typedef void* (*AXFXAllocHook)(u32 size);
typedef void (*AXFXFreeHook)(void* block);

void AXFXSetHooks(AXFXAllocHook alloc, AXFXFreeHook free);
void AXFXGetHooks(AXFXAllocHook* alloc, AXFXFreeHook* free);

BOOL AXFXReverbHiInit(AXFX_REVERBHI* reverb);
BOOL AXFXReverbHiShutdown(AXFX_REVERBHI* reverb);
void AXFXReverbHiCallback(void* bus, void* reverb);

u32 AXFXReverbHiExpGetMemSize(AXFX_REVERBHI_EXP* reverb);
BOOL AXFXReverbHiExpInit(AXFX_REVERBHI_EXP* reverb);
void AXFXReverbHiExpShutdown(AXFX_REVERBHI_EXP* reverb);
void AXFXReverbHiExpCallback(AXFX_BUS* bus, AXFX_REVERBHI_EXP* reverb);

u32 AXFXReverbStdExpGetMemSize(AXFX_REVERBSTD_EXP* reverb);
BOOL AXFXReverbStdExpInit(AXFX_REVERBSTD_EXP* reverb);
BOOL AXFXReverbStdExpSettings(AXFX_REVERBSTD_EXP* reverb);
BOOL AXFXReverbStdExpSettingsUpdate(AXFX_REVERBSTD_EXP* reverb);
void AXFXReverbStdExpShutdown(AXFX_REVERBSTD_EXP* reverb);
void AXFXReverbStdExpCallback(AXFX_BUS* bus, AXFX_REVERBSTD_EXP* reverb);

u32 AXFXDelayExpGetMemSize(AXFX_DELAY_EXP* delay);
BOOL AXFXDelayExpInit(AXFX_DELAY_EXP* delay);
BOOL AXFXDelayExpSettings(AXFX_DELAY_EXP* delay);
BOOL AXFXDelayExpSettingsUpdate(AXFX_DELAY_EXP* delay);
void AXFXDelayExpShutdown(AXFX_DELAY_EXP* delay);
void AXFXDelayExpCallback(AXFX_BUS* bus, AXFX_DELAY_EXP* delay);

u32 AXFXChorusExpGetMemSize(AXFX_CHORUS_EXP* chorus);
BOOL AXFXChorusExpInit(AXFX_CHORUS_EXP* chorus);
BOOL AXFXChorusExpSettingsUpdate(AXFX_CHORUS_EXP* chorus);
void AXFXChorusExpShutdown(AXFX_CHORUS_EXP* chorus);
void AXFXChorusExpCallback(AXFX_BUS* bus, AXFX_CHORUS_EXP* chorus);

#ifdef __cplusplus
}
#endif

#endif
