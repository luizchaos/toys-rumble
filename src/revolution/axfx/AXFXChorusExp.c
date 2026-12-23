#include "revolution/axfx/AXFXInternal.h"
#include "revolution/os/OSInterrupt.h"
#include <string.h>

#define LINE_LENGTH 3200
#define LFO_TABLE_LENGTH 128
#define HISTORY_MASK 3

static BOOL AllocDelay(AXFX_CHORUS_EXP* chorus);
static BOOL InitDelay(AXFX_CHORUS_EXP* chorus);
static void FreeDelay(AXFX_CHORUS_EXP* chorus);
static BOOL __InitParams(AXFX_CHORUS_EXP* chorus);
static void __CalcLFO(s32* values, AXFXChorusLfo* lfo);

u32 AXFXChorusExpGetMemSize(AXFX_CHORUS_EXP* chorus) {
    return LINE_LENGTH * sizeof(f32) * AXFX_NUM_CHANNELS;
}

BOOL AXFXChorusExpInit(AXFX_CHORUS_EXP* chorus) {
    BOOL success;
    BOOL enabled = OSDisableInterrupts();

    chorus->active = AXFX_DISABLED;

    success = AllocDelay(chorus);
    if (success == FALSE) {
        AXFXChorusExpShutdown(chorus);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }
    success = InitDelay(chorus);
    if (success == FALSE) {
        AXFXChorusExpShutdown(chorus);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }
    success = __InitParams(chorus);
    if (success == FALSE) {
        AXFXChorusExpShutdown(chorus);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    chorus->active &= ~AXFX_DISABLED;
    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL AXFXChorusExpSettingsUpdate(AXFX_CHORUS_EXP* chorus) {
    BOOL success;
    BOOL enabled = OSDisableInterrupts();

    chorus->active |= AXFX_DISABLED;

    success = InitDelay(chorus);
    if (!success) {
        AXFXChorusExpShutdown(chorus);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }
    success = __InitParams(chorus);
    if (!success) {
        AXFXChorusExpShutdown(chorus);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    chorus->active |= AXFX_SKIP_FRAME;
    chorus->active &= ~AXFX_DISABLED;
    OSRestoreInterrupts(enabled);
    return success;
}

void AXFXChorusExpShutdown(AXFX_CHORUS_EXP* chorus) {
    BOOL enabled = OSDisableInterrupts();

    chorus->active |= AXFX_DISABLED;
    FreeDelay(chorus);
    OSRestoreInterrupts(enabled);
}

void AXFXChorusExpCallback(AXFX_BUS* bus, AXFX_CHORUS_EXP* chorus) {
    u32 sample;
    u32 channel;
    u32 i;
    s32 lfoValues[SAMPLES_PER_FRAME];
    s32* data[AXFX_NUM_CHANNELS];
    s32* busIn[AXFX_NUM_CHANNELS];
    s32* busOut[AXFX_NUM_CHANNELS];
    s32 lfoValue;
    s32 outPos;
    s32 advance;
    u32 newSamples;
    s32 fraction;
    u32 readPos;
    f32* coefs;
    u32 coefIndex;
    AXFX_CHORUS_EXP* effect;
    f32 input;
    f32 output;
    u32 historyIndex;

    if (chorus->active != 0) {
        chorus->active &= ~AXFX_SKIP_FRAME;
        return;
    }

    data[0] = bus->left;
    data[1] = bus->right;
    data[2] = bus->surround;
    if (chorus->busIn != NULL) {
        busIn[0] = chorus->busIn->left;
        busIn[1] = chorus->busIn->right;
        busIn[2] = chorus->busIn->surround;
    }
    if (chorus->busOut != NULL) {
        busOut[0] = chorus->busOut->left;
        busOut[1] = chorus->busOut->right;
        busOut[2] = chorus->busOut->surround;
    }

    effect = chorus;
    __CalcLFO(lfoValues, &chorus->lfo);

    for (sample = 0; sample < SAMPLES_PER_FRAME; sample++) {
        lfoValue = lfoValues[sample];
        outPos = effect->delay.outPos + lfoValue;
        if (outPos >= (s32)effect->delay.sizeFixed) {
            outPos -= effect->delay.sizeFixed;
        } else if (outPos < 0) {
            outPos += effect->delay.sizeFixed;
        }

        advance = outPos - effect->delay.lastPos;
        if (advance < 0) {
            advance += effect->delay.sizeFixed;
        }
        newSamples = (advance & 0xFFFF0000) >> 16;
        fraction = advance & 0xFFFF;

        // The history has the last four samples that were read
        readPos = effect->delay.lastPos >> 16;
        historyIndex = chorus->historyIndex;
        while (newSamples--) {
            chorus->history[0][historyIndex] = effect->delay.line[0][readPos];
            chorus->history[1][historyIndex] = effect->delay.line[1][readPos];
            chorus->history[2][historyIndex++] = effect->delay.line[2][readPos++];
            historyIndex &= HISTORY_MASK;
            if (readPos >= effect->delay.size) {
                readPos = 0;
            }
        }

        coefIndex = (u32)(fraction & 0xFE00) >> 9;
        effect->delay.lastPos = outPos & 0xFFFF0000;
        coefs = __AXFXGetSrcCoef(coefIndex);

        for (channel = 0; channel < AXFX_NUM_CHANNELS; channel++) {
            output = 0.0f;
            for (i = 0; i < 4; i++) {
                output += coefs[i] * chorus->history[channel][historyIndex++];
                historyIndex &= HISTORY_MASK;
            }

            if (chorus->busIn != NULL) {
                input = *data[channel] + *busIn[channel]++;
            } else {
                input = *data[channel];
            }

            effect->delay.line[channel][effect->delay.inPos] = input + output * chorus->feedback;
            *data[channel]++ = output * chorus->outGain;
            if (chorus->busOut != NULL) {
                *busOut[channel]++ = output * chorus->sendGain;
            }
        }

        chorus->historyIndex = historyIndex;
        if (++effect->delay.inPos >= effect->delay.size) {
            effect->delay.inPos = 0;
        }
        if ((effect->delay.outPos += 0x10000) >= effect->delay.sizeFixed) {
            effect->delay.outPos = 0;
        }
    }
}

static BOOL AllocDelay(AXFX_CHORUS_EXP* chorus) {
    AXFX_CHORUS_EXP* effect = chorus;
    u32 channel;

    effect->delay.size = LINE_LENGTH;
    for (channel = 0; channel < AXFX_NUM_CHANNELS; channel++) {
        effect->delay.line[channel] = __AXFXAlloc(effect->delay.size * sizeof(f32));
        if (effect->delay.line[channel] == NULL) {
            return FALSE;
        }
    }
    return TRUE;
}

static BOOL InitDelay(AXFX_CHORUS_EXP* chorus) {
    AXFX_CHORUS_EXP* effect = chorus;
    u32 channel;

    for (channel = 0; channel < AXFX_NUM_CHANNELS; channel++) {
        if (effect->delay.line[channel] == NULL) {
            return FALSE;
        }
        memset(effect->delay.line[channel], 0, effect->delay.size * sizeof(f32));
    }

    effect->delay.inPos = 0;
    effect->delay.outPos = effect->delay.size - (u32)(SAMPLES_PER_MSEC * chorus->delayTime);
    effect->delay.outPos <<= 16;
    effect->delay.lastPos = effect->delay.outPos;
    effect->delay.sizeFixed = effect->delay.size << 16;
    return TRUE;
}

static void FreeDelay(AXFX_CHORUS_EXP* chorus) {
    u32 channel;
    AXFX_CHORUS_EXP* effect = chorus;

    for (channel = 0; channel < AXFX_NUM_CHANNELS; channel++) {
        if (effect->delay.line[channel] != NULL) {
            __AXFXFree(effect->delay.line[channel]);
        }
        effect->delay.line[channel] = NULL;
    }
}

static BOOL __InitParams(AXFX_CHORUS_EXP* chorus) {
    u32 channel;
    u32 i;
    f32 slope;
    f32 delaySamples;
    f32 stepSamples;
    f32 depthSamples;

    if (chorus->delayTime < 0.1f || chorus->delayTime > 50.0f) {
        return FALSE;
    }
    if (chorus->depth < 0.0f || chorus->depth > 1.0f) {
        return FALSE;
    }
    if (chorus->rate < 0.1f || chorus->rate > 2.0f) {
        return FALSE;
    }
    if (chorus->feedback < 0.0f || chorus->feedback >= 1.0f) {
        return FALSE;
    }
    if (chorus->outGain < 0.0f || chorus->outGain > 1.0f) {
        return FALSE;
    }
    if (chorus->sendGain < 0.0f || chorus->sendGain > 1.0f) {
        return FALSE;
    }

    chorus->lfo.table = __AXFXGetLfoSinTable();

    delaySamples = SAMPLES_PER_MSEC * chorus->delayTime;
    depthSamples = delaySamples * chorus->depth;
    if (depthSamples >= delaySamples) {
        depthSamples -= 1.0f;
        if (depthSamples < 0.0f) {
            depthSamples = 0.0f;
        }
    }

    // The table has half of the 256 steps of a period
    chorus->lfo.depthSamples = 65536.0f * depthSamples;
    chorus->lfo.phaseAdd = 65536.0f * (256.0f * chorus->rate / (f32)SAMPLE_RATE);
    stepSamples = (f32)SAMPLE_RATE / chorus->rate / 256.0f;
    chorus->lfo.stepSamples = 65536.0f * stepSamples;
    slope = depthSamples / stepSamples;
    chorus->lfo.slopeFactor = 65536.0f * slope;
    chorus->lfo.phase = 0;
    chorus->lfo.negative = FALSE;
    chorus->lfo.lastIndex = -1;
    chorus->lfo.lastValue = 0;
    chorus->lfo.slope = 0;

    for (channel = 0; channel < AXFX_NUM_CHANNELS; channel++) {
        for (i = 0; i < 4; i++) {
            chorus->history[channel][i] = 0.0f;
        }
    }
    chorus->historyIndex = 0;
    return TRUE;
}

// Calculates the wave for one frame. Between two values of the table it goes in a straight line.
static void __CalcLFO(s32* values, AXFXChorusLfo* lfo) {
    u32 i;
    s32 nextValue;
    s32 value;
    s32 nextIndex;
    u32 index;
    s64 result;
    s64 slope;

    result = 0;

    for (i = 0; i < SAMPLES_PER_FRAME; i++) {
        index = lfo->phase & 0xFFFF0000;
        if (index != lfo->lastIndex) {
            lfo->lastIndex = index;
            index = index >> 16;
            nextIndex = index + 1;
            nextIndex &= LFO_TABLE_LENGTH - 1;
            value = lfo->table[index];
            nextValue = lfo->table[nextIndex];

            slope = nextValue - value;
            slope = slope * lfo->slopeFactor;
            slope = slope >> 24;
            lfo->slope = slope;

            result = (s64)value * (s64)lfo->depthSamples;
            result = result >> 24;
        } else {
            result = lfo->lastValue + lfo->slope;
        }
        lfo->lastValue = result;

        if (lfo->negative >= 1) {
            result *= -1;
        }

        lfo->phase += lfo->phaseAdd;
        if ((lfo->phase & 0xFF800000) != 0) {
            lfo->phase &= 0x7FFFFF;
            lfo->negative ^= 1;
        }

        values[i] = result;
    }
}
