#include "revolution/wenc.h"
#include "string.h"

#define WENC_MIN_STEP 0x7F
#define WENC_MAX_STEP 0x6000

// 4-bit ADPCM encoder for the Wii Remote speaker
s32 WENCGetEncodeData(WENCState* state, u32 flags, const s16* pcm, s32 sampleCount, u8* adpcm) {
    const f64 stepScale[] = {0.8984375, 0.8984375, 0.8984375, 0.8984375, 1.19921875, 1.59765625, 2.0, 2.3984375};

    u8* out;
    const s16* in;
    int i;
    s32 sample;
    s32 sign, bit2, bit1, bit0;
    s32 eighthStep;
    s32 next;
    s32 shift;
    s32 magnitude;
    s32 size;
    s32 predictor;
    s32 step;
    s32 delta;
    s32 remainder;
    s32 halfStep;
    s32 quarterStep;
    u8 nibble;

    size = (sampleCount + 1) / 2;
    memset(adpcm, 0, size);

    in = pcm;
    out = adpcm;

    if ((flags & WENC_FLAG_CONTINUE) == 0) {
        predictor = 0;
        step = WENC_MIN_STEP;
        delta = 0;
        remainder = 0;
        halfStep = 0;
        quarterStep = 0;
    } else {
        predictor = state->predictor;
        step = state->step;
        delta = state->delta;
        remainder = state->remainder;
        halfStep = state->halfStep;
        quarterStep = state->quarterStep;
    }

    for (i = 0; i < sampleCount; i++) {
        bit0 = 0;
        bit1 = 0;
        bit2 = 0;
        sign = 0;

        sample = *in++;
        if (sample < predictor) {
            sign = 1;
        }

        remainder = __abs(sample - predictor);
        if (remainder >= step) {
            bit2 = 1;
            remainder -= step;
        }

        halfStep = step / 2;
        if (remainder >= halfStep) {
            bit1 = 1;
            remainder -= halfStep;
        }

        quarterStep = halfStep / 2;
        if (remainder >= quarterStep) {
            bit0 = 1;
            remainder -= quarterStep;
        }

        eighthStep = quarterStep / 2;
        delta = (1 - sign * 2) * (step * bit2 + halfStep * bit1 + quarterStep * bit0 + eighthStep);

        if (delta > 0xFFFF) {
            delta = 0xFFFF;
        }
        if (delta < -0x10000) {
            delta = -0x10000;
        }

        next = predictor + delta;
        if (next > 0x7FFF) {
            next = 0x7FFF;
        }
        if (next < -0x8000) {
            next = -0x8000;
        }

        predictor = next;
        shift = (i & 1) == 0 ? 4 : 0;

        nibble = sign * 8 + bit2 * 4 + bit1 * 2 + bit0;
        out[i / 2] |= nibble << shift;

        magnitude = bit2 * 4 + bit1 * 2 + bit0;
        step *= stepScale[magnitude];

        if (step <= WENC_MIN_STEP) {
            step = WENC_MIN_STEP;
        }
        if (step >= WENC_MAX_STEP) {
            step = WENC_MAX_STEP;
        }
    }

    state->predictor = predictor;
    state->step = step;
    state->delta = delta;
    state->remainder = remainder;
    state->halfStep = halfStep;
    state->quarterStep = quarterStep;

    return sampleCount;
}
