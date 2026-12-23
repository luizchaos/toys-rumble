#include "revolution/axfx/AXFXInternal.h"
#include "revolution/os/OSInterrupt.h"
#include <math.h>
#include <string.h>

#define NUM_EARLY_MODES 8
#define NUM_FUSED_MODES 6
#define NUM_EARLY_TAPS 3
#define NUM_COMBS 3
#define NUM_ALLPASSES 2

// The first echoes: where each one is, in samples, and how loud
static u32 __EarlySizeTable[NUM_EARLY_MODES][NUM_EARLY_TAPS] = {
    {157, 479, 829},   {317, 809, 1117},  {479, 941, 1487},   {641, 1259, 1949},
    {797, 1667, 2579}, {967, 1901, 2903}, {1123, 2179, 3413}, {1279, 2477, 3889},
};
static f32 __EarlyCoefTable[NUM_EARLY_MODES][NUM_EARLY_TAPS] = {
    {0.4f, -1.0f, 0.3f}, {0.5f, -0.95f, 0.3f}, {0.6f, -0.9f, 0.3f}, {0.75f, -0.85f, 0.3f},
    {-0.9f, 0.8f, 0.3f}, {-1.0f, 0.7f, 0.3f},  {-1.0f, 0.7f, 0.3f}, {-1.0f, 0.7f, 0.3f},
};

// Lengths of the filters that mix the echoes: three combs, two all-pass filters and one more all-pass filter for each
// channel. Prime numbers, so that their echoes do not meet. The last line has the largest sizes.
static u32 __FilterSizeTable[NUM_FUSED_MODES + 1][NUM_COMBS + NUM_ALLPASSES + AXFX_NUM_CHANNELS] = {
    {1789, 1999, 2333, 433, 149, 47, 73, 67}, {149, 293, 449, 251, 103, 47, 73, 67},
    {947, 1361, 1531, 433, 137, 47, 73, 67},  {1279, 1531, 1973, 509, 149, 47, 73, 67},
    {1531, 1847, 2297, 563, 179, 47, 73, 67}, {1823, 2357, 2693, 571, 137, 47, 73, 67},
    {1823, 2357, 2693, 571, 179, 47, 73, 67},
};

static BOOL __AllocDelayLine(AXFX_REVERBHI_EXP* reverb);
static void __BzeroDelayLines(AXFX_REVERBHI_EXP* reverb);
static void __FreeDelayLine(AXFX_REVERBHI_EXP* reverb);
static BOOL __InitParams(AXFX_REVERBHI_EXP* reverb);

u32 AXFXReverbHiExpGetMemSize(AXFX_REVERBHI_EXP* reverb) {
    s32 i;
    s32 channel;
    s32 samples = 0;

    samples += __EarlySizeTable[NUM_EARLY_MODES - 1][NUM_EARLY_TAPS - 1];
    samples += (s32)((f32)SAMPLE_RATE * reverb->preDelayTimeMax);
    for (i = 0; i < NUM_COMBS; i++) {
        samples += __FilterSizeTable[NUM_FUSED_MODES][i];
    }
    for (i = 0; i < NUM_ALLPASSES; i++) {
        samples += __FilterSizeTable[NUM_FUSED_MODES][i + NUM_COMBS];
    }
    samples = samples * AXFX_NUM_CHANNELS;
    for (channel = 0; channel < AXFX_NUM_CHANNELS; channel++) {
        samples += __FilterSizeTable[NUM_FUSED_MODES][channel + NUM_COMBS + NUM_ALLPASSES];
    }
    return samples * sizeof(f32);
}

BOOL AXFXReverbHiExpInit(AXFX_REVERBHI_EXP* reverb) {
    u32 channel;
    u32 i;
    BOOL success = TRUE;
    BOOL enabled = OSDisableInterrupts();

    reverb->active = AXFX_DISABLED;

    if (reverb->preDelayTimeMax < 0.0f) {
        AXFXReverbHiExpShutdown(reverb);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    reverb->earlyMaxLength = __EarlySizeTable[NUM_EARLY_MODES - 1][NUM_EARLY_TAPS - 1];
    reverb->preDelayMaxLength = (u32)(reverb->preDelayTimeMax * (f32)SAMPLE_RATE);
    for (i = 0; i < NUM_COMBS; i++) {
        reverb->combMaxLength[i] = __FilterSizeTable[NUM_FUSED_MODES][i];
    }
    for (i = 0; i < NUM_ALLPASSES; i++) {
        reverb->allpassMaxLength[i] = __FilterSizeTable[NUM_FUSED_MODES][NUM_COMBS + i];
    }
    for (channel = 0; channel < AXFX_NUM_CHANNELS; channel++) {
        reverb->lastAllpassMaxLength[channel] =
            __FilterSizeTable[NUM_FUSED_MODES][NUM_COMBS + NUM_ALLPASSES + channel];
    }

    success = __AllocDelayLine(reverb);
    if (success == FALSE) {
        AXFXReverbHiExpShutdown(reverb);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    __BzeroDelayLines(reverb);
    success = __InitParams(reverb);
    if (success == FALSE) {
        AXFXReverbHiExpShutdown(reverb);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    reverb->active &= ~AXFX_DISABLED;
    OSRestoreInterrupts(enabled);
    return TRUE;
}

void AXFXReverbHiExpShutdown(AXFX_REVERBHI_EXP* reverb) {
    BOOL enabled = OSDisableInterrupts();

    reverb->active |= AXFX_DISABLED;
    __FreeDelayLine(reverb);
    OSRestoreInterrupts(enabled);
}

void AXFXReverbHiExpCallback(AXFX_BUS* bus, AXFX_REVERBHI_EXP* reverb) {
    u32 channel;
    u32 i;
    u32 sample;
    s32* data[AXFX_NUM_CHANNELS];
    f32 input;
    f32 output[AXFX_NUM_CHANNELS];
    f32* earlyLine;
    f32 earlyOut;
    f32* preDelayLine;
    f32 preDelayOut;
    f32 filterOut;
    f32* combLine;
    f32 combOut;
    f32* allpassLine;
    f32 allpassOut;
    f32 allpassIn;
    f32 allpassCoef;
    f32 lpfOut;
    f32 lpfInCoef;
    f32 lpfCoef;
    f32 fusedOut[AXFX_NUM_CHANNELS];
    f32 fusedGain;
    f32 crosstalkGain;
    f32 othersL;
    f32 othersR;
    f32 othersS;
    s32* busIn[AXFX_NUM_CHANNELS];
    s32* busOut[AXFX_NUM_CHANNELS];

    if (reverb->active != 0) {
        reverb->active &= ~AXFX_SKIP_FRAME;
        return;
    }

    data[0] = bus->left;
    data[1] = bus->right;
    data[2] = bus->surround;
    if (reverb->busIn != NULL) {
        busIn[0] = reverb->busIn->left;
        busIn[1] = reverb->busIn->right;
        busIn[2] = reverb->busIn->surround;
    }
    if (reverb->busOut != NULL) {
        busOut[0] = reverb->busOut->left;
        busOut[1] = reverb->busOut->right;
        busOut[2] = reverb->busOut->surround;
    }

    lpfInCoef = 1.0f - reverb->lpfCoef;
    lpfCoef = reverb->lpfCoef;
    allpassCoef = reverb->allpassCoef;
    fusedGain = reverb->fusedGain * 0.6f;
    crosstalkGain = reverb->crosstalk * 0.5f;

    for (sample = 0; sample < SAMPLES_PER_FRAME; sample++) {
        for (channel = 0; channel < AXFX_NUM_CHANNELS; channel++) {
            if (reverb->busIn != NULL) {
                input = (f32)(*data[channel] + *busIn[channel]++);
            } else {
                input = (f32)*data[channel];
            }

            earlyLine = reverb->earlyLine[channel];
            earlyOut = earlyLine[reverb->earlyPos[0]] * reverb->earlyCoef[0] +
                       earlyLine[reverb->earlyPos[1]] * reverb->earlyCoef[1] +
                       earlyLine[reverb->earlyPos[2]] * reverb->earlyCoef[2];
            earlyLine[reverb->earlyPos[2]] = input;

            if (reverb->preDelayLength != 0) {
                preDelayLine = reverb->preDelayLine[channel];
                preDelayOut = preDelayLine[reverb->preDelayPos];
                preDelayLine[reverb->preDelayPos] = input;
            } else {
                preDelayOut = input;
            }

            filterOut = 0.0f;
            for (i = 0; i < NUM_COMBS; i++) {
                combLine = reverb->combLine[channel][i];
                combOut = combLine[reverb->combPos[i]];
                combLine[reverb->combPos[i]] = preDelayOut + combOut * reverb->combCoef[i];
                filterOut += combOut;
            }

            for (i = 0; i < NUM_ALLPASSES; i++) {
                allpassLine = reverb->allpassLine[channel][i];
                allpassOut = allpassLine[reverb->allpassPos[i]];
                allpassIn = filterOut + allpassOut * allpassCoef;
                allpassLine[reverb->allpassPos[i]] = allpassIn;
                filterOut = allpassOut - allpassIn * allpassCoef;
            }

            lpfOut = lpfInCoef * filterOut + lpfCoef * reverb->lastLpfOut[channel];
            reverb->lastLpfOut[channel] = lpfOut;

            allpassLine = reverb->lastAllpassLine[channel];
            allpassOut = allpassLine[reverb->lastAllpassPos[channel]];
            allpassIn = lpfOut + allpassOut * allpassCoef;
            allpassLine[reverb->lastAllpassPos[channel]] = allpassIn;
            fusedOut[channel] = allpassOut - allpassIn * allpassCoef;
            if (++reverb->lastAllpassPos[channel] >= reverb->lastAllpassLength[channel]) {
                reverb->lastAllpassPos[channel] = 0;
            }

            fusedOut[channel] *= fusedGain;
            fusedOut[channel] += earlyOut;
        }

        // Each channel also gets some of the other two
        othersL = fusedOut[1] + fusedOut[2];
        othersR = fusedOut[0] + fusedOut[2];
        othersS = fusedOut[0] + fusedOut[1];
        output[0] = fusedOut[0] + othersL * crosstalkGain;
        output[1] = fusedOut[1] + othersR * crosstalkGain;
        output[2] = fusedOut[2] + othersS * crosstalkGain;

        *data[0]++ = (s32)(output[0] * reverb->outGain);
        *data[1]++ = (s32)(output[1] * reverb->outGain);
        *data[2]++ = (s32)(output[2] * reverb->outGain);
        if (reverb->busOut != NULL) {
            *busOut[0]++ = (s32)(output[0] * reverb->sendGain);
            *busOut[1]++ = (s32)(output[1] * reverb->sendGain);
            *busOut[2]++ = (s32)(output[2] * reverb->sendGain);
        }

        for (i = 0; i < NUM_EARLY_TAPS; i++) {
            if (++reverb->earlyPos[i] >= reverb->earlyLength) {
                reverb->earlyPos[i] = 0;
            }
        }
        if (reverb->preDelayLength != 0) {
            if (++reverb->preDelayPos >= reverb->preDelayLength) {
                reverb->preDelayPos = 0;
            }
        }
        for (i = 0; i < NUM_COMBS; i++) {
            if (++reverb->combPos[i] >= reverb->combLength[i]) {
                reverb->combPos[i] = 0;
            }
        }
        for (i = 0; i < NUM_ALLPASSES; i++) {
            if (++reverb->allpassPos[i] >= reverb->allpassLength[i]) {
                reverb->allpassPos[i] = 0;
            }
        }
    }
}

static BOOL __AllocDelayLine(AXFX_REVERBHI_EXP* reverb) {
    u32 channel;
    u32 i;

    for (channel = 0; channel < AXFX_NUM_CHANNELS; channel++) {
        reverb->earlyLine[channel] = __AXFXAlloc(sizeof(f32) * reverb->earlyMaxLength);
        if (reverb->earlyLine[channel] == NULL) {
            return FALSE;
        }

        if (reverb->preDelayMaxLength != 0) {
            reverb->preDelayLine[channel] = __AXFXAlloc(sizeof(f32) * reverb->preDelayMaxLength);
            if (reverb->preDelayLine[channel] == NULL) {
                return FALSE;
            }
        } else {
            reverb->preDelayLine[channel] = NULL;
        }

        for (i = 0; i < NUM_COMBS; i++) {
            reverb->combLine[channel][i] = __AXFXAlloc(sizeof(f32) * reverb->combMaxLength[i]);
            if (reverb->combLine[channel][i] == NULL) {
                return FALSE;
            }
        }

        for (i = 0; i < NUM_ALLPASSES; i++) {
            reverb->allpassLine[channel][i] = __AXFXAlloc(sizeof(f32) * reverb->allpassMaxLength[i]);
            if (reverb->allpassLine[channel][i] == NULL) {
                return FALSE;
            }
        }

        reverb->lastAllpassLine[channel] = __AXFXAlloc(sizeof(f32) * reverb->lastAllpassMaxLength[channel]);
        if (reverb->lastAllpassLine[channel] == NULL) {
            return FALSE;
        }
    }
    return TRUE;
}

static void __BzeroDelayLines(AXFX_REVERBHI_EXP* reverb) {
    u32 channel;
    u32 i;

    for (channel = 0; channel < AXFX_NUM_CHANNELS; channel++) {
        if (reverb->earlyLine[channel] != NULL) {
            memset(reverb->earlyLine[channel], 0, sizeof(f32) * reverb->earlyMaxLength);
        }
        if (reverb->preDelayLine[channel] != NULL) {
            memset(reverb->preDelayLine[channel], 0, sizeof(f32) * reverb->preDelayMaxLength);
        }
        for (i = 0; i < NUM_COMBS; i++) {
            if (reverb->combLine[channel][i] != NULL) {
                memset(reverb->combLine[channel][i], 0, sizeof(f32) * reverb->combMaxLength[i]);
            }
        }
        for (i = 0; i < NUM_ALLPASSES; i++) {
            if (reverb->allpassLine[channel][i] != NULL) {
                memset(reverb->allpassLine[channel][i], 0, sizeof(f32) * reverb->allpassMaxLength[i]);
            }
        }
        if (reverb->lastAllpassLine[channel] != NULL) {
            memset(reverb->lastAllpassLine[channel], 0, sizeof(f32) * reverb->lastAllpassMaxLength[channel]);
        }
    }
}

static void __FreeDelayLine(AXFX_REVERBHI_EXP* reverb) {
    u32 channel;
    u32 i;

    for (channel = 0; channel < AXFX_NUM_CHANNELS; channel++) {
        if (reverb->earlyLine[channel] != NULL) {
            __AXFXFree(reverb->earlyLine[channel]);
            reverb->earlyLine[channel] = NULL;
        }
        if (reverb->preDelayLine[channel] != NULL) {
            __AXFXFree(reverb->preDelayLine[channel]);
            reverb->preDelayLine[channel] = NULL;
        }
        for (i = 0; i < NUM_COMBS; i++) {
            if (reverb->combLine[channel][i] != NULL) {
                __AXFXFree(reverb->combLine[channel][i]);
                reverb->combLine[channel][i] = NULL;
            }
        }
        for (i = 0; i < NUM_ALLPASSES; i++) {
            if (reverb->allpassLine[channel][i] != NULL) {
                __AXFXFree(reverb->allpassLine[channel][i]);
                reverb->allpassLine[channel][i] = NULL;
            }
        }
        if (reverb->lastAllpassLine[channel] != NULL) {
            __AXFXFree(reverb->lastAllpassLine[channel]);
            reverb->lastAllpassLine[channel] = NULL;
        }
    }
}

static BOOL __InitParams(AXFX_REVERBHI_EXP* reverb) {
    u32 channel;
    u32 i;

    if (reverb->earlyMode >= NUM_EARLY_MODES) {
        return FALSE;
    }
    if (reverb->preDelayTime < 0.0f || reverb->preDelayTime > reverb->preDelayTimeMax) {
        return FALSE;
    }
    if (reverb->fusedMode >= NUM_FUSED_MODES) {
        return FALSE;
    }
    if (reverb->fusedTime < 0.0f) {
        return FALSE;
    }
    if (reverb->coloration < 0.0f || reverb->coloration > 1.0f) {
        return FALSE;
    }
    if (reverb->damping < 0.0f || reverb->damping > 1.0f) {
        return FALSE;
    }
    if (reverb->crosstalk < 0.0f || reverb->crosstalk > 1.0f) {
        return FALSE;
    }
    if (reverb->earlyGain < 0.0f || reverb->earlyGain > 1.0f) {
        return FALSE;
    }
    if (reverb->fusedGain < 0.0f || reverb->fusedGain > 1.0f) {
        return FALSE;
    }
    if (reverb->outGain < 0.0f || reverb->outGain > 1.0f) {
        return FALSE;
    }
    if (reverb->sendGain < 0.0f || reverb->sendGain > 1.0f) {
        return FALSE;
    }

    reverb->earlyLength = __EarlySizeTable[reverb->earlyMode][NUM_EARLY_TAPS - 1];
    for (i = 0; i < NUM_EARLY_TAPS; i++) {
        reverb->earlyPos[i] = reverb->earlyLength - __EarlySizeTable[reverb->earlyMode][i];
        reverb->earlyCoef[i] = __EarlyCoefTable[reverb->earlyMode][i] * reverb->earlyGain * 0.6f;
    }

    reverb->preDelayPos = 0;
    reverb->preDelayLength = (u32)(reverb->preDelayTime * (f32)SAMPLE_RATE);

    // Each comb gets 60 dB lower after fusedTime
    for (i = 0; i < NUM_COMBS; i++) {
        reverb->combPos[i] = 0;
        reverb->combLength[i] = __FilterSizeTable[reverb->fusedMode][i];
        reverb->combCoef[i] = powf(10.0f, -3.0f * (f32)reverb->combLength[i] / (f32)(reverb->fusedTime * SAMPLE_RATE));
    }

    for (i = 0; i < NUM_ALLPASSES; i++) {
        reverb->allpassPos[i] = 0;
        reverb->allpassLength[i] = __FilterSizeTable[reverb->fusedMode][NUM_COMBS + i];
    }
    for (channel = 0; channel < AXFX_NUM_CHANNELS; channel++) {
        reverb->lastAllpassPos[channel] = 0;
        reverb->lastAllpassLength[channel] =
            __FilterSizeTable[reverb->fusedMode][NUM_COMBS + NUM_ALLPASSES + channel];
    }

    reverb->allpassCoef = reverb->coloration;
    reverb->lpfCoef = 1.0f - reverb->damping;
    if (reverb->lpfCoef > 0.95f) {
        reverb->lpfCoef = 0.95f;
    }
    for (channel = 0; channel < AXFX_NUM_CHANNELS; channel++) {
        reverb->lastLpfOut[channel] = 0.0f;
    }
    return TRUE;
}
