#include "revolution/axfx/AXFXInternal.h"
#include "revolution/os/OSInterrupt.h"
#include <string.h>

// This effect only uses integers, with 7 bits of fraction
#define FIXED_SHIFT 7
#define FIXED_ONE (1 << FIXED_SHIFT)
#define TO_FIXED(value) (s32)((f32)FIXED_ONE * (value))

static BOOL AllocDelayLine(AXFX_DELAY_EXP* delay);
static void FreeDelayLine(AXFX_DELAY_EXP* delay);
static BOOL __InitParams(AXFX_DELAY_EXP* delay);

u32 AXFXDelayExpGetMemSize(AXFX_DELAY_EXP* delay) {
    return (s32)(SAMPLES_PER_MSEC * delay->maxDelay) * (sizeof(s32) * AXFX_NUM_CHANNELS);
}

BOOL AXFXDelayExpInit(AXFX_DELAY_EXP* delay) {
    BOOL enabled = OSDisableInterrupts();

    delay->active = AXFX_DISABLED;

    if (delay->maxDelay <= 0.0f) {
        AXFXDelayExpShutdown(delay);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    delay->maxLength = (u32)(SAMPLES_PER_MSEC * delay->maxDelay);
    if (delay->maxLength == 0) {
        delay->maxLength = 1;
    }

    if (!AllocDelayLine(delay)) {
        AXFXDelayExpShutdown(delay);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }
    if (!__InitParams(delay)) {
        AXFXDelayExpShutdown(delay);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    delay->active |= AXFX_SKIP_FRAME;
    delay->active &= ~AXFX_DISABLED;
    OSRestoreInterrupts(enabled);
    return TRUE;
}

// For changes that need other memory
BOOL AXFXDelayExpSettings(AXFX_DELAY_EXP* delay) {
    BOOL enabled = OSDisableInterrupts();

    delay->active |= AXFX_DISABLED;
    AXFXDelayExpShutdown(delay);
    if (!AXFXDelayExpInit(delay)) {
        AXFXDelayExpShutdown(delay);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    delay->active |= AXFX_SKIP_FRAME;
    delay->active &= ~AXFX_DISABLED;
    OSRestoreInterrupts(enabled);
    return TRUE;
}

BOOL AXFXDelayExpSettingsUpdate(AXFX_DELAY_EXP* delay) {
    BOOL enabled = OSDisableInterrupts();

    delay->active |= AXFX_DISABLED;
    if (!__InitParams(delay)) {
        AXFXDelayExpShutdown(delay);
        OSRestoreInterrupts(enabled);
        return FALSE;
    }

    delay->active |= AXFX_SKIP_FRAME;
    delay->active &= ~AXFX_DISABLED;
    OSRestoreInterrupts(enabled);
    return TRUE;
}

void AXFXDelayExpShutdown(AXFX_DELAY_EXP* delay) {
    BOOL enabled = OSDisableInterrupts();

    delay->active |= AXFX_DISABLED;
    FreeDelayLine(delay);
    OSRestoreInterrupts(enabled);
}

void AXFXDelayExpCallback(AXFX_BUS* bus, AXFX_DELAY_EXP* delay) {
    s32* inLeft;
    s32* inRight;
    s32* inSurround;
    s32* outLeft;
    s32* outRight;
    s32* outSurround;
    s32 lpfCoef;
    s32* left;
    s32* right;
    s32* surround;
    s32 delayedLeft;
    s32 delayedRight;
    s32 delayedSurround;
    s32 newLeft;
    s32 newRight;
    s32 newSurround;
    s32 lpfInCoef;
    u32 i;

    if (delay->active) {
        delay->active &= ~AXFX_SKIP_FRAME;
        return;
    }

    left = bus->left;
    right = bus->right;
    surround = bus->surround;
    lpfCoef = delay->lpfFixed;
    lpfInCoef = FIXED_ONE - lpfCoef;

    if (delay->busIn) {
        inLeft = delay->busIn->left;
        inRight = delay->busIn->right;
        inSurround = delay->busIn->surround;
    }
    if (delay->busOut) {
        outLeft = delay->busOut->left;
        outRight = delay->busOut->right;
        outSurround = delay->busOut->surround;
    }

    for (i = 0; i < SAMPLES_PER_FRAME; i++) {
        delayedLeft = delay->lineL[delay->position];
        delayedRight = delay->lineR[delay->position];
        delayedSurround = delay->lineS[delay->position];

        if (delay->busIn) {
            newLeft = lpfInCoef * (*left + *inLeft++) + lpfCoef * delay->lastLpfOut[0];
            newRight = lpfInCoef * (*right + *inRight++) + lpfCoef * delay->lastLpfOut[1];
            newSurround = lpfInCoef * (*surround + *inSurround++) + lpfCoef * delay->lastLpfOut[2];
        } else {
            newLeft = lpfInCoef * *left + lpfCoef * delay->lastLpfOut[0];
            newRight = lpfInCoef * *right + lpfCoef * delay->lastLpfOut[1];
            newSurround = lpfInCoef * *surround + lpfCoef * delay->lastLpfOut[2];
        }
        newLeft >>= FIXED_SHIFT;
        newRight >>= FIXED_SHIFT;
        newSurround >>= FIXED_SHIFT;
        delay->lastLpfOut[0] = newLeft;
        delay->lastLpfOut[1] = newRight;
        delay->lastLpfOut[2] = newSurround;

        delay->lineL[delay->position] = newLeft + ((delayedLeft * delay->feedbackFixed) >> FIXED_SHIFT);
        delay->lineR[delay->position] = newRight + ((delayedRight * delay->feedbackFixed) >> FIXED_SHIFT);
        delay->lineS[delay->position++] = newSurround + ((delayedSurround * delay->feedbackFixed) >> FIXED_SHIFT);
        if (delay->position >= delay->length) {
            delay->position = 0;
        }

        *left++ = (delayedLeft * delay->outGainFixed) >> FIXED_SHIFT;
        *right++ = (delayedRight * delay->outGainFixed) >> FIXED_SHIFT;
        *surround++ = (delayedSurround * delay->outGainFixed) >> FIXED_SHIFT;
        if (delay->busOut) {
            *outLeft++ = (delayedLeft * delay->sendGainFixed) >> FIXED_SHIFT;
            *outRight++ = (delayedRight * delay->sendGainFixed) >> FIXED_SHIFT;
            *outSurround++ = (delayedSurround * delay->sendGainFixed) >> FIXED_SHIFT;
        }
    }
}

static BOOL AllocDelayLine(AXFX_DELAY_EXP* delay) {
    delay->lineL = __AXFXAlloc(delay->maxLength * sizeof(s32));
    if (!delay->lineL) {
        return FALSE;
    }
    delay->lineR = __AXFXAlloc(delay->maxLength * sizeof(s32));
    if (!delay->lineR) {
        return FALSE;
    }
    delay->lineS = __AXFXAlloc(delay->maxLength * sizeof(s32));
    return delay->lineS != NULL;
}

static void FreeDelayLine(AXFX_DELAY_EXP* delay) {
    if (delay->lineL) {
        __AXFXFree(delay->lineL);
        delay->lineL = NULL;
    }
    if (delay->lineR) {
        __AXFXFree(delay->lineR);
        delay->lineR = NULL;
    }
    if (delay->lineS) {
        __AXFXFree(delay->lineS);
        delay->lineS = NULL;
    }
}

static __declspec(noinline) BOOL __InitParams(AXFX_DELAY_EXP* delay) {
    f32 lpf;

    if (delay->delay > delay->maxDelay) {
        return FALSE;
    }
    if (delay->feedback < 0.0f || delay->feedback >= 1.0f) {
        return FALSE;
    }
    if (delay->lpf < 0.0f || delay->lpf > 1.0f) {
        return FALSE;
    }
    if (delay->outGain < 0.0f || delay->outGain > 1.0f) {
        return FALSE;
    }
    if (delay->sendGain < 0.0f || delay->sendGain > 1.0f) {
        return FALSE;
    }
    if (!delay->lineL) {
        return FALSE;
    }
    if (!delay->lineR) {
        return FALSE;
    }
    if (!delay->lineS) {
        return FALSE;
    }

    memset(delay->lineL, 0, delay->maxLength * sizeof(s32));
    memset(delay->lineR, 0, delay->maxLength * sizeof(s32));
    memset(delay->lineS, 0, delay->maxLength * sizeof(s32));

    delay->length = (u32)(SAMPLES_PER_MSEC * delay->delay);
    if (delay->length == 0) {
        delay->length = 1;
    }
    delay->position = 0;
    delay->feedbackFixed = TO_FIXED(delay->feedback);

    lpf = 1.0f - delay->lpf;
    if (lpf > 0.95f) {
        lpf = 0.95f;
    }
    delay->lpfFixed = TO_FIXED(lpf);
    delay->lastLpfOut[0] = 0;
    delay->lastLpfOut[1] = 0;
    delay->lastLpfOut[2] = 0;
    delay->outGainFixed = TO_FIXED(delay->outGain);
    delay->sendGainFixed = TO_FIXED(delay->sendGain);
    return TRUE;
}
