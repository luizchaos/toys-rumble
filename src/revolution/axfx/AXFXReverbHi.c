#include "revolution/axfx/AXFXInternal.h"

// The older interface of the reverb, with fewer parameters
static void ConvertParams(AXFX_REVERBHI* reverb) {
    reverb->exp.earlyMode = 5;
    reverb->exp.preDelayTimeMax = reverb->preDelay;
    reverb->exp.preDelayTime = reverb->preDelay;
    reverb->exp.fusedMode = 0;
    reverb->exp.fusedTime = reverb->time;
    reverb->exp.coloration = reverb->coloration;
    reverb->exp.damping = reverb->damping;
    reverb->exp.crosstalk = reverb->crosstalk;
    reverb->exp.earlyGain = 0.0f;
    reverb->exp.fusedGain = 1.0f;
    reverb->exp.busIn = NULL;
    reverb->exp.busOut = NULL;
    reverb->exp.outGain = reverb->mix;
    reverb->exp.sendGain = 0.0f;
}

BOOL AXFXReverbHiInit(AXFX_REVERBHI* reverb) {
    ConvertParams(reverb);
    return AXFXReverbHiExpInit(&reverb->exp);
}

BOOL AXFXReverbHiShutdown(AXFX_REVERBHI* reverb) {
    AXFXReverbHiExpShutdown(&reverb->exp);
    return TRUE;
}

void AXFXReverbHiCallback(void* bus, void* reverb) {
    AXFXReverbHiExpCallback(bus, reverb);
}
