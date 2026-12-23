#include "revolution/ax/AXInternal.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSInterrupt.h"
#include <string.h>

// Each effect bus has three buffers that take turns: the DSP writes to one, the CPU changes another and the DSP reads
// the result from the last
#define NUM_BUFFERS 3

// In a buffer: left, right and surround, or left, right, left surround and right surround in the DPL2 mode
#define STEREO_SIZE (AX_FRAME_SIZE * 3)
#define DPL2_SIZE (AX_FRAME_SIZE * 4)
#define CHANNEL(buffer, position, channel) (&(buffer)[position][AX_FRAME_SIZE * (channel)])

static __declspec(align(32)) u8 __AXBufferAuxA[NUM_BUFFERS][DPL2_SIZE];
static __declspec(align(32)) u8 __AXBufferAuxB[NUM_BUFFERS][DPL2_SIZE];
static __declspec(align(32)) u8 __AXBufferAuxC[NUM_BUFFERS][STEREO_SIZE];

// Buffers that still have sound after their callback was removed
static u8 __clearAuxA[NUM_BUFFERS];
static u8 __clearAuxB[NUM_BUFFERS];
static u8 __clearAuxC[NUM_BUFFERS];

static AXAuxCallback __AXCallbackAuxA;
static AXAuxCallback __AXCallbackAuxB;
static AXAuxCallback __AXCallbackAuxC;
static void* __AXContextAuxA;
static void* __AXContextAuxB;
static void* __AXContextAuxC;
static void* __AXAuxADspWrite;
static void* __AXAuxADspRead;
static void* __AXAuxBDspWrite;
static void* __AXAuxBDspRead;
static void* __AXAuxCDspWrite;
static void* __AXAuxCDspRead;
static u32 __AXAuxDspWritePosition;
static u32 __AXAuxDspReadPosition;
static u32 __AXAuxCpuReadWritePosition;

void __AXAuxInit(void) {
    s32 i;
    u32* auxA = (u32*)__AXBufferAuxA;
    u32* auxB = (u32*)__AXBufferAuxB;
    u32* auxC = (u32*)__AXBufferAuxC;

    __AXCallbackAuxA = NULL;
    __AXCallbackAuxB = NULL;
    __AXCallbackAuxC = NULL;
    __AXContextAuxA = NULL;
    __AXContextAuxB = NULL;
    __AXContextAuxC = NULL;
    __AXAuxDspWritePosition = 0;
    __AXAuxDspReadPosition = 1;
    __AXAuxCpuReadWritePosition = 2;

    // Only covers the first buffer of each
    for (i = 0; i < STEREO_SIZE / sizeof(u32); i++) {
        *auxA++ = 0;
        *auxB++ = 0;
        *auxC++ = 0;
    }

    memset(__clearAuxA, FALSE, sizeof(__clearAuxA));
    memset(__clearAuxB, FALSE, sizeof(__clearAuxB));
    memset(__clearAuxC, FALSE, sizeof(__clearAuxC));
}

void __AXGetAuxAInput(void** out) {
    if (__AXCallbackAuxA) {
        *out = __AXBufferAuxA[__AXAuxDspWritePosition];
    } else {
        *out = NULL;
    }
}

void __AXGetAuxAOutput(void** out) {
    *out = __AXBufferAuxA[__AXAuxDspReadPosition];
}

void __AXGetAuxAInputDpl2(void** out) {
    *out = CHANNEL(__AXBufferAuxA, __AXAuxDspWritePosition, 3);
}

void __AXGetAuxAOutputDpl2R(void** out) {
    *out = CHANNEL(__AXBufferAuxA, __AXAuxDspReadPosition, 1);
}

void __AXGetAuxAOutputDpl2Ls(void** out) {
    *out = CHANNEL(__AXBufferAuxA, __AXAuxDspReadPosition, 2);
}

void __AXGetAuxAOutputDpl2Rs(void** out) {
    *out = CHANNEL(__AXBufferAuxA, __AXAuxDspReadPosition, 3);
}

void __AXGetAuxBInput(void** out) {
    if (__AXCallbackAuxB) {
        *out = __AXBufferAuxB[__AXAuxDspWritePosition];
    } else {
        *out = NULL;
    }
}

void __AXGetAuxBOutput(void** out) {
    *out = __AXBufferAuxB[__AXAuxDspReadPosition];
}

void __AXGetAuxBInputDpl2(void** out) {
    *out = CHANNEL(__AXBufferAuxB, __AXAuxDspWritePosition, 3);
}

void __AXGetAuxBOutputDpl2R(void** out) {
    *out = CHANNEL(__AXBufferAuxB, __AXAuxDspReadPosition, 1);
}

void __AXGetAuxBOutputDpl2Ls(void** out) {
    *out = CHANNEL(__AXBufferAuxB, __AXAuxDspReadPosition, 2);
}

void __AXGetAuxBOutputDpl2Rs(void** out) {
    *out = CHANNEL(__AXBufferAuxB, __AXAuxDspReadPosition, 3);
}

void __AXGetAuxCInput(void** out) {
    if (__AXCallbackAuxC) {
        *out = __AXBufferAuxC[__AXAuxDspWritePosition];
    } else {
        *out = NULL;
    }
}

void __AXGetAuxCOutput(void** out) {
    *out = __AXBufferAuxC[__AXAuxDspReadPosition];
}

// Lets the game change the sound of each effect bus
void __AXProcessAux(void) {
    __AXAuxADspWrite = __AXBufferAuxA[__AXAuxDspWritePosition];
    __AXAuxADspRead = __AXBufferAuxA[__AXAuxDspReadPosition];
    __AXAuxBDspWrite = __AXBufferAuxB[__AXAuxDspWritePosition];
    __AXAuxBDspRead = __AXBufferAuxB[__AXAuxDspReadPosition];
    __AXAuxCDspWrite = __AXBufferAuxC[__AXAuxDspWritePosition];
    __AXAuxCDspRead = __AXBufferAuxC[__AXAuxDspReadPosition];

    if (__AXCallbackAuxA) {
        if (__AXClMode == AX_MODE_DPL2) {
            void* channels[4];

            channels[0] = CHANNEL(__AXBufferAuxA, __AXAuxCpuReadWritePosition, 0);
            channels[1] = CHANNEL(__AXBufferAuxA, __AXAuxCpuReadWritePosition, 1);
            channels[2] = CHANNEL(__AXBufferAuxA, __AXAuxCpuReadWritePosition, 2);
            channels[3] = CHANNEL(__AXBufferAuxA, __AXAuxCpuReadWritePosition, 3);
            DCInvalidateRange(channels[0], DPL2_SIZE);
            __AXCallbackAuxA(channels, __AXContextAuxA);
            DCFlushRangeNoSync(channels[0], DPL2_SIZE);
        } else {
            void* channels[3];

            channels[0] = CHANNEL(__AXBufferAuxA, __AXAuxCpuReadWritePosition, 0);
            channels[1] = CHANNEL(__AXBufferAuxA, __AXAuxCpuReadWritePosition, 1);
            channels[2] = CHANNEL(__AXBufferAuxA, __AXAuxCpuReadWritePosition, 2);
            DCInvalidateRange(channels[0], STEREO_SIZE);
            __AXCallbackAuxA(channels, __AXContextAuxA);
            DCFlushRangeNoSync(channels[0], STEREO_SIZE);
        }
    } else if (__clearAuxA[__AXAuxCpuReadWritePosition]) {
        void* buffer = __AXBufferAuxA[__AXAuxCpuReadWritePosition];

        memset(buffer, 0, DPL2_SIZE);
        DCFlushRange(buffer, DPL2_SIZE);
        __clearAuxA[__AXAuxCpuReadWritePosition] = FALSE;
    }

    if (__AXCallbackAuxB) {
        if (__AXClMode == AX_MODE_DPL2) {
            void* channels[4];

            channels[0] = CHANNEL(__AXBufferAuxB, __AXAuxCpuReadWritePosition, 0);
            channels[1] = CHANNEL(__AXBufferAuxB, __AXAuxCpuReadWritePosition, 1);
            channels[2] = CHANNEL(__AXBufferAuxB, __AXAuxCpuReadWritePosition, 2);
            channels[3] = CHANNEL(__AXBufferAuxB, __AXAuxCpuReadWritePosition, 3);
            DCInvalidateRange(channels[0], DPL2_SIZE);
            __AXCallbackAuxB(channels, __AXContextAuxB);
            DCFlushRangeNoSync(channels[0], DPL2_SIZE);
        } else {
            void* channels[3];

            channels[0] = CHANNEL(__AXBufferAuxB, __AXAuxCpuReadWritePosition, 0);
            channels[1] = CHANNEL(__AXBufferAuxB, __AXAuxCpuReadWritePosition, 1);
            channels[2] = CHANNEL(__AXBufferAuxB, __AXAuxCpuReadWritePosition, 2);
            DCInvalidateRange(channels[0], STEREO_SIZE);
            __AXCallbackAuxB(channels, __AXContextAuxB);
            DCFlushRangeNoSync(channels[0], STEREO_SIZE);
        }
    } else if (__clearAuxB[__AXAuxCpuReadWritePosition]) {
        void* buffer = __AXBufferAuxB[__AXAuxCpuReadWritePosition];

        memset(buffer, 0, DPL2_SIZE);
        DCFlushRange(buffer, DPL2_SIZE);
        __clearAuxB[__AXAuxCpuReadWritePosition] = FALSE;
    }

    // Aux C is not used in the DPL2 mode
    if (__AXCallbackAuxC && __AXClMode != AX_MODE_DPL2) {
        void* channels[3];

        channels[0] = CHANNEL(__AXBufferAuxC, __AXAuxCpuReadWritePosition, 0);
        channels[1] = CHANNEL(__AXBufferAuxC, __AXAuxCpuReadWritePosition, 1);
        channels[2] = CHANNEL(__AXBufferAuxC, __AXAuxCpuReadWritePosition, 2);
        DCInvalidateRange(channels[0], STEREO_SIZE);
        __AXCallbackAuxC(channels, __AXContextAuxC);
        DCFlushRangeNoSync(channels[0], STEREO_SIZE);
    } else if (!__AXCallbackAuxC && __clearAuxC[__AXAuxCpuReadWritePosition]) {
        void* buffer = __AXBufferAuxC[__AXAuxCpuReadWritePosition];

        memset(buffer, 0, STEREO_SIZE);
        DCFlushRange(buffer, STEREO_SIZE);
        __clearAuxC[__AXAuxCpuReadWritePosition] = FALSE;
    }

    __AXAuxDspWritePosition++;
    __AXAuxDspWritePosition %= NUM_BUFFERS;
    __AXAuxDspReadPosition++;
    __AXAuxDspReadPosition %= NUM_BUFFERS;
    __AXAuxCpuReadWritePosition++;
    __AXAuxCpuReadWritePosition %= NUM_BUFFERS;
}

void AXRegisterAuxACallback(AXAuxCallback callback, void* context) {
    BOOL enabled = OSDisableInterrupts();

    __AXCallbackAuxA = callback;
    __AXContextAuxA = context;
    if (callback == NULL) {
        memset(&__clearAuxA, TRUE, sizeof(__clearAuxA));
    }

    OSRestoreInterrupts(enabled);
}

void AXRegisterAuxBCallback(AXAuxCallback callback, void* context) {
    BOOL enabled = OSDisableInterrupts();

    __AXCallbackAuxB = callback;
    __AXContextAuxB = context;
    if (callback == NULL) {
        memset(&__clearAuxB, TRUE, sizeof(__clearAuxB));
    }

    OSRestoreInterrupts(enabled);
}

void AXRegisterAuxCCallback(AXAuxCallback callback, void* context) {
    BOOL enabled = OSDisableInterrupts();

    __AXCallbackAuxC = callback;
    __AXContextAuxC = context;
    if (callback == NULL) {
        memset(&__clearAuxC, TRUE, sizeof(__clearAuxC));
    }

    OSRestoreInterrupts(enabled);
}

void AXGetAuxACallback(AXAuxCallback* callback, void** context) {
    *callback = __AXCallbackAuxA;
    *context = __AXContextAuxA;
}

void AXGetAuxBCallback(AXAuxCallback* callback, void** context) {
    *callback = __AXCallbackAuxB;
    *context = __AXContextAuxB;
}

void AXGetAuxCCallback(AXAuxCallback* callback, void** context) {
    *callback = __AXCallbackAuxC;
    *context = __AXContextAuxC;
}
