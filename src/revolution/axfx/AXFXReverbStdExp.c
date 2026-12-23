#include "revolution/axfx/AXFXInternal.h"
#include "revolution/os/OSInterrupt.h"
#include <math.h>
#include <string.h>

#define NUM_EARLY_MODES 8
#define NUM_FUSED_MODES 6
#define NUM_COMBS 2
#define NUM_ALLPASSES 2

static BOOL __AllocDelayLine(AXFX_REVERBSTD_EXP* reverb);
static void __BzeroDelayLines(AXFX_REVERBSTD_EXP* reverb);
static void __FreeDelayLine(AXFX_REVERBSTD_EXP* reverb);
static BOOL __InitParams(AXFX_REVERBSTD_EXP* reverb);

// The same as AXFXReverbHiExp with one early echo, two combs and two all-pass filters
static u32 __EarlySizeTable[NUM_EARLY_MODES] = {163, 317, 479, 641, 797, 967, 1123, 1283};
static u32 __FilterSizeTable[NUM_FUSED_MODES + 1][NUM_COMBS + NUM_ALLPASSES] = {
    {1789, 1999, 433, 149}, {149, 293, 251, 103},   {947, 1361, 433, 137},  {1279, 1531, 509, 149},
    {1531, 1847, 563, 179}, {1823, 2357, 571, 137}, {1823, 2357, 571, 179},
};

u32 AXFXReverbStdExpGetMemSize(AXFX_REVERBSTD_EXP* reverb) {
    s32 i;
    s32 samples = 0;

    samples += __EarlySizeTable[NUM_EARLY_MODES - 1];
    samples += (s32)((f32)SAMPLE_RATE * reverb->preDelayTimeMax);
    for (i = 0; i < NUM_COMBS; i++) {
        samples += __FilterSizeTable[NUM_FUSED_MODES][i];
    }
    for (i = 0; i < NUM_ALLPASSES; i++) {
        samples += __FilterSizeTable[NUM_FUSED_MODES][i + NUM_COMBS];
    }
    return samples * sizeof(f32) * AXFX_NUM_CHANNELS;
}

BOOL AXFXReverbStdExpInit(AXFX_REVERBSTD_EXP* reverb) {
    u32 i;
    BOOL success = TRUE;
    BOOL enabled = OSDisableInterrupts();

    reverb->active = AXFX_DISABLED;

    if (reverb->preDelayTimeMax < 0.0f) {
        AXFXReverbStdExpShutdown(reverb);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    reverb->earlyMaxLength = __EarlySizeTable[NUM_EARLY_MODES - 1];
    reverb->preDelayMaxLength = (u32)((f32)SAMPLE_RATE * reverb->preDelayTimeMax);
    for (i = 0; i < NUM_COMBS; i++) {
        reverb->combMaxLength[i] = __FilterSizeTable[NUM_FUSED_MODES][i];
    }
    for (i = 0; i < NUM_ALLPASSES; i++) {
        reverb->allpassMaxLength[i] = __FilterSizeTable[NUM_FUSED_MODES][i + NUM_COMBS];
    }

    success = __AllocDelayLine(reverb);
    if (!success) {
        AXFXReverbStdExpShutdown(reverb);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    __BzeroDelayLines(reverb);
    success = __InitParams(reverb);
    if (!success) {
        AXFXReverbStdExpShutdown(reverb);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    reverb->active &= ~AXFX_DISABLED;
    OSRestoreInterrupts(enabled);
    return TRUE;
}

// For changes that need other memory
BOOL AXFXReverbStdExpSettings(AXFX_REVERBSTD_EXP* reverb) {
    BOOL success = TRUE;
    BOOL enabled = OSDisableInterrupts();

    reverb->active |= AXFX_DISABLED;
    AXFXReverbStdExpShutdown(reverb);
    success = AXFXReverbStdExpInit(reverb);
    if (!success) {
        AXFXReverbStdExpShutdown(reverb);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    reverb->active |= AXFX_SKIP_FRAME;
    reverb->active &= ~AXFX_DISABLED;
    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL AXFXReverbStdExpSettingsUpdate(AXFX_REVERBSTD_EXP* reverb) {
    BOOL success = TRUE;
    BOOL enabled = OSDisableInterrupts();

    reverb->active |= AXFX_DISABLED;
    __BzeroDelayLines(reverb);
    success = __InitParams(reverb);
    if (!success) {
        AXFXReverbStdExpShutdown(reverb);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    reverb->active |= AXFX_SKIP_FRAME;
    reverb->active &= ~AXFX_DISABLED;
    OSRestoreInterrupts(enabled);
    return TRUE;
}

void AXFXReverbStdExpShutdown(AXFX_REVERBSTD_EXP* reverb) {
    BOOL enabled = OSDisableInterrupts();

    reverb->active |= AXFX_DISABLED;
    __FreeDelayLine(reverb);
    OSRestoreInterrupts(enabled);
}

void AXFXReverbStdExpCallback(AXFX_BUS* bus, AXFX_REVERBSTD_EXP* reverb) {
    u32 sample;
    u32 channel;
    s32* data[AXFX_NUM_CHANNELS];
    s32* busIn[AXFX_NUM_CHANNELS];
    s32* busOut[AXFX_NUM_CHANNELS];
    u32 earlyPos;
    u32 preDelayPos;
    u32 combPos0;
    u32 combPos1;
    u32 allpassPos0;
    u32 allpassPos1;
    f32 input;
    f32 output;
    f32* earlyLine;
    f32 earlyOut;
    f32 earlyCoef;
    f32* preDelayLine;
    f32 preDelayOut;
    f32* combLine0;
    f32* combLine1;
    f32 combOut0;
    f32 combOut1;
    f32 combOut;
    f32 combCoef0;
    f32 combCoef1;
    f32 delayed;
    f32 allpassIn;
    f32 allpassOut0;
    f32 allpassOut1;
    f32 allpassCoef;
    f32 lpfOut;
    f32 lpfInCoef;
    f32 lpfCoef;
    f32 earlyGain;
    f32 fusedGain;
    f32* allpassLine;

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
    earlyCoef = reverb->earlyCoef;
    combCoef0 = reverb->combCoef[0];
    combCoef1 = reverb->combCoef[1];
    allpassCoef = reverb->allpassCoef;
    earlyGain = 0.6f * reverb->earlyGain;
    fusedGain = 0.6f * reverb->fusedGain;

    for (sample = 0; sample < SAMPLES_PER_FRAME; sample++) {
        earlyPos = reverb->earlyPos;
        preDelayPos = reverb->preDelayPos;
        combPos0 = reverb->combPos[0];
        combPos1 = reverb->combPos[1];
        allpassPos0 = reverb->allpassPos[0];
        allpassPos1 = reverb->allpassPos[1];

        for (channel = 0; channel < AXFX_NUM_CHANNELS; channel++) {
            if (reverb->busIn != NULL) {
                input = *data[channel] + *busIn[channel]++;
            } else {
                input = *data[channel];
            }

            earlyLine = reverb->earlyLine[channel];
            earlyOut = earlyLine[earlyPos];
            earlyLine[earlyPos] = input + earlyOut * earlyCoef;

            if (reverb->preDelayLength != 0) {
                preDelayLine = reverb->preDelayLine[channel];
                preDelayOut = preDelayLine[preDelayPos];
                preDelayLine[preDelayPos] = input;
            } else {
                preDelayOut = input;
            }

            combLine0 = reverb->combLine[channel][0];
            combOut0 = combLine0[combPos0];
            combLine0[combPos0] = preDelayOut + combOut0 * combCoef0;
            combLine1 = reverb->combLine[channel][1];
            combOut1 = combLine1[combPos1];
            combLine1[combPos1] = preDelayOut + combOut1 * combCoef1;
            combOut = combOut0 + combOut1;

            allpassLine = reverb->allpassLine[channel][0];
            delayed = allpassLine[allpassPos0];
            allpassIn = combOut + delayed * allpassCoef;
            allpassLine[allpassPos0] = allpassIn;
            allpassOut0 = delayed - allpassIn * allpassCoef;

            lpfOut = lpfInCoef * allpassOut0 + lpfCoef * reverb->lastLpfOut[channel];
            reverb->lastLpfOut[channel] = lpfOut;

            allpassLine = reverb->allpassLine[channel][1];
            delayed = allpassLine[allpassPos1];
            allpassIn = lpfOut + delayed * allpassCoef;
            allpassLine[allpassPos1] = allpassIn;
            allpassOut1 = delayed - allpassIn * allpassCoef;

            output = earlyOut * earlyGain + allpassOut1 * fusedGain;
            *data[channel]++ = output * reverb->outGain;
            if (reverb->busOut != NULL) {
                *busOut[channel]++ = output * reverb->sendGain;
            }
        }

        if (++reverb->earlyPos >= reverb->earlyLength) {
            reverb->earlyPos = 0;
        }
        if (reverb->preDelayLength != 0) {
            if (++reverb->preDelayPos >= reverb->preDelayLength) {
                reverb->preDelayPos = 0;
            }
        }
        if (++reverb->combPos[0] >= reverb->combLength[0]) {
            reverb->combPos[0] = 0;
        }
        if (++reverb->combPos[1] >= reverb->combLength[1]) {
            reverb->combPos[1] = 0;
        }
        if (++reverb->allpassPos[0] >= reverb->allpassLength[0]) {
            reverb->allpassPos[0] = 0;
        }
        if (++reverb->allpassPos[1] >= reverb->allpassLength[1]) {
            reverb->allpassPos[1] = 0;
        }
    }
}

static BOOL __AllocDelayLine(AXFX_REVERBSTD_EXP* reverb) {
    u32 channel;
    u32 i;

    for (channel = 0; channel < AXFX_NUM_CHANNELS; channel++) {
        reverb->earlyLine[channel] = __AXFXAlloc(reverb->earlyMaxLength * sizeof(f32));
        if (reverb->earlyLine[channel] == NULL) {
            return FALSE;
        }

        if (reverb->preDelayMaxLength != 0) {
            reverb->preDelayLine[channel] = __AXFXAlloc(reverb->preDelayMaxLength * sizeof(f32));
            if (reverb->preDelayLine[channel] == NULL) {
                return FALSE;
            }
        } else {
            reverb->preDelayLine[channel] = NULL;
        }

        for (i = 0; i < NUM_COMBS; i++) {
            reverb->combLine[channel][i] = __AXFXAlloc(reverb->combMaxLength[i] * sizeof(f32));
            if (reverb->combLine[channel][i] == NULL) {
                return FALSE;
            }
        }

        for (i = 0; i < NUM_ALLPASSES; i++) {
            reverb->allpassLine[channel][i] = __AXFXAlloc(reverb->allpassMaxLength[i] * sizeof(f32));
            if (reverb->allpassLine[channel][i] == NULL) {
                return FALSE;
            }
        }
    }
    return TRUE;
}

static void __BzeroDelayLines(AXFX_REVERBSTD_EXP* reverb) {
    u32 channel;
    u32 i;

    for (channel = 0; channel < AXFX_NUM_CHANNELS; channel++) {
        if (reverb->earlyLine[channel] != NULL) {
            memset(reverb->earlyLine[channel], 0, reverb->earlyMaxLength * sizeof(f32));
        }
        if (reverb->preDelayLine[channel] != NULL) {
            memset(reverb->preDelayLine[channel], 0, reverb->preDelayMaxLength * sizeof(f32));
        }
        for (i = 0; i < NUM_COMBS; i++) {
            if (reverb->combLine[channel][i] != NULL) {
                memset(reverb->combLine[channel][i], 0, reverb->combMaxLength[i] * sizeof(f32));
            }
        }
        for (i = 0; i < NUM_ALLPASSES; i++) {
            if (reverb->allpassLine[channel][i] != NULL) {
                memset(reverb->allpassLine[channel][i], 0, reverb->allpassMaxLength[i] * sizeof(f32));
            }
        }
    }
}

static void __FreeDelayLine(AXFX_REVERBSTD_EXP* reverb) {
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
    }
}

static BOOL __InitParams(AXFX_REVERBSTD_EXP* reverb) {
    u32 i;
    u32 channel;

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

    reverb->earlyPos = 0;
    reverb->earlyLength = __EarlySizeTable[reverb->earlyMode];
    if (reverb->earlyMode <= 3) {
        reverb->earlyCoef = -0.33f;
    } else {
        reverb->earlyCoef = 0.33f;
    }

    reverb->preDelayPos = 0;
    reverb->preDelayLength = reverb->preDelayTime * (f32)SAMPLE_RATE;

    // Each comb gets 60 dB lower after fusedTime
    for (i = 0; i < NUM_COMBS; i++) {
        reverb->combPos[i] = 0;
        reverb->combLength[i] = __FilterSizeTable[reverb->fusedMode][i];
        reverb->combCoef[i] = powf(10.0f, reverb->combLength[i] * -3.0f / (reverb->fusedTime * (f32)SAMPLE_RATE));
    }

    for (i = 0; i < NUM_ALLPASSES; i++) {
        reverb->allpassPos[i] = 0;
        reverb->allpassLength[i] = __FilterSizeTable[reverb->fusedMode][i + NUM_COMBS];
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
