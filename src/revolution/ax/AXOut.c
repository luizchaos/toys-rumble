#include "revolution/ai.h"
#include "revolution/ax/AXInternal.h"
#include "revolution/dsp.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSThread.h"

// Number of buffers for the speakers: two, or three in the mode that waits one more frame
#define MAX_BUFFERS 3
#define OUTPUT_MODE_TRIPLE 1

#define REMOTE_FRAMES 10
#define REMOTE_BUFFER_SAMPLES (AX_REMOTE_SAMPLES_PER_FRAME * REMOTE_FRAMES)

// Each output sample has 16 bits for each ear
#define OUTPUT_FRAME_SIZE (AX_SAMPLES_PER_FRAME * 2 * sizeof(s16))

#define MAIL_COMMAND_LIST 0xBABE0000
#define DRAM_DSP_ADDR 0xCD2

// Values of __AXOutDspReady: the DSP and the speakers wait for each other at every frame
#define FRAME_WAITING_NONE 0
#define FRAME_WAITING_SPEAKERS 1
#define FRAME_WAITING_DSP 2

typedef void (*AXExceedCallback)(u32 cycles);

AXPROFILE __AXLocalProfile;

static volatile u32 __AXOutFrame;
static u32 __AXAiDmaFrame;
static u32 __AXOutDspReady;
static AXFrameCallback __AXUserFrameCallback;
static volatile BOOL __AXDSPInitFlag;
static volatile BOOL __AXDSPDoneFlag;
static BOOL __AXDebugSteppingMode;
static OSThreadQueue __AXOutThreadQueue;
static u32 __AXOutputBufferMode;
static s32 __AXRmtBuffLen;
static s32 __AXRmtDspPtr;
static s32 __AXRmtCpuPtr;
static AXExceedCallback __AXExceedCallback;

static __declspec(align(32)) s16 __AXRmtOutBuffer[AX_MAX_REMOTES][REMOTE_BUFFER_SAMPLES];
static __declspec(align(32)) u8 __AXOutSBuffer[768];
static __declspec(align(32)) u32 __AXOutBuffer[MAX_BUFFERS][AX_SAMPLES_PER_FRAME];
static __declspec(align(32)) DSPTaskInfo __AXDSPTask;
static __declspec(align(32)) u8 __AXDramImage[64];

static inline void SendMail(u32 mail) {
    DSPSendMailToDSP(mail);
    while (DSPCheckMailToDSP()) {}
}

// Gives the DSP the commands of the next frame. Returns how long after the start of the frame this was, in DSP cycles.
u32 __AXOutNewFrame(void) {
    AXPROFILE* profile;
    u32 cycles;
    void* list;
    void* remotes[AX_MAX_REMOTES];
    s32 next;

    __AXLocalProfile.frameStart = OSGetTime();
    cycles = (AX_SAMPLES_PER_FRAME - AIGetDMABytesLeft() / sizeof(u32)) * 3797;

    if (__AXOutputBufferMode == OUTPUT_MODE_TRIPLE) {
        __AXSyncPBs(0);
    } else {
        __AXSyncPBs(24400);
    }
    __AXPrintStudio();

    list = __AXGetCommandListAddress();
    SendMail(MAIL_COMMAND_LIST | AX_COMMAND_LIST_SIZE);
    SendMail((u32)list);

    __AXServiceCallbackStack();

    __AXLocalProfile.auxStart = OSGetTime();
    __AXProcessAux();
    __AXLocalProfile.auxEnd = OSGetTime();

    __AXLocalProfile.userCallbackStart = OSGetTime();
    if (__AXUserFrameCallback) {
        __AXUserFrameCallback();
    }
    __AXLocalProfile.userCallbackEnd = OSGetTime();

    remotes[0] = &__AXRmtOutBuffer[0][__AXRmtDspPtr];
    remotes[1] = &__AXRmtOutBuffer[1][__AXRmtDspPtr];
    remotes[2] = &__AXRmtOutBuffer[2][__AXRmtDspPtr];
    remotes[3] = &__AXRmtOutBuffer[3][__AXRmtDspPtr];

    next = __AXRmtDspPtr + AX_REMOTE_SAMPLES_PER_FRAME;
    if (next >= __AXRmtBuffLen) {
        next = 0;
    }
    // The DSP caught up with the one that reads: skip what is going to be overwritten
    if (__AXRmtCpuPtr >= __AXRmtDspPtr && __AXRmtCpuPtr < __AXRmtDspPtr + AX_REMOTE_SAMPLES_PER_FRAME) {
        __AXRmtCpuPtr = next;
    }
    __AXRmtDspPtr = next;

    __AXNextFrame(__AXOutSBuffer, __AXOutBuffer[__AXOutFrame], remotes);
    __AXOutFrame++;
    if (__AXOutputBufferMode == OUTPUT_MODE_TRIPLE) {
        __AXOutFrame %= MAX_BUFFERS;
    } else {
        __AXOutFrame &= 1;
        AIInitDMA((u32)__AXOutBuffer[__AXOutFrame], OUTPUT_FRAME_SIZE);
    }

    __AXLocalProfile.frameEnd = OSGetTime();
    __AXLocalProfile.voiceCount = __AXGetNumVoices();

    profile = __AXGetCurrentProfile();
    if (profile) {
        u8* target = (u8*)profile;
        u8* source = (u8*)&__AXLocalProfile;
        s32 i;

        for (i = 0; i < sizeof(AXPROFILE); i++) {
            *target = *source;
            target++;
            source++;
        }
    }

    return cycles;
}

// Called when the speakers start a new buffer
void __AXOutAiCallback(void) {
    u32 next;

    if (__AXDSPDoneFlag == TRUE) {
        return;
    }

    if (__AXOutDspReady == FRAME_WAITING_SPEAKERS) {
        __AXOutDspReady = FRAME_WAITING_NONE;
        __AXOutNewFrame();
    } else {
        __AXOutDspReady = FRAME_WAITING_DSP;
        DSPAssertTask(&__AXDSPTask);
    }

    if (__AXOutputBufferMode == OUTPUT_MODE_TRIPLE) {
        AIInitDMA((u32)__AXOutBuffer[__AXAiDmaFrame], OUTPUT_FRAME_SIZE);
        next = __AXAiDmaFrame + 1;
        next %= MAX_BUFFERS;
        if (next != __AXOutFrame) {
            __AXAiDmaFrame = next;
        }
    }
}

static void __AXDSPInitCallback(DSPTaskInfo* task) {
    __AXDSPInitFlag = TRUE;
}

// Called when the DSP finishes a frame
static void __AXDSPResumeCallback(DSPTaskInfo* task) {
    u32 cycles;

    if (__AXOutDspReady == FRAME_WAITING_DSP) {
        __AXOutDspReady = FRAME_WAITING_NONE;
        cycles = __AXOutNewFrame();
        if (__AXExceedCallback != NULL) {
            __AXExceedCallback(cycles);
        }
    } else {
        __AXOutDspReady = FRAME_WAITING_SPEAKERS;
    }
}

static void __AXDSPDoneCallback(DSPTaskInfo* task) {
    __AXDSPDoneFlag = TRUE;
    OSWakeupThread(&__AXOutThreadQueue);
}

static void __AXDSPRequestCallback(DSPTaskInfo* task) {}

void __AXOutInitDSP(void) {
    __AXDSPTask.iramAddr = axDspSlave;
    __AXDSPTask.iramLength = axDspSlaveLength;
    __AXDSPTask.iramDspAddr = 0;
    __AXDSPTask.dramAddr = (u16*)__AXDramImage;
    __AXDSPTask.dramLength = sizeof(__AXDramImage);
    __AXDSPTask.dramDspAddr = DRAM_DSP_ADDR;
    __AXDSPTask.initVector = axDspInitVector;
    __AXDSPTask.resumeVector = axDspResumeVector;
    __AXDSPTask.initCallback = __AXDSPInitCallback;
    __AXDSPTask.resumeCallback = __AXDSPResumeCallback;
    __AXDSPTask.doneCallback = __AXDSPDoneCallback;
    __AXDSPTask.requestCallback = __AXDSPRequestCallback;
    __AXDSPTask.priority = 0;

    __AXDSPInitFlag = FALSE;
    __AXDSPDoneFlag = FALSE;
    OSInitThreadQueue(&__AXOutThreadQueue);

    if (!DSPCheckInit()) {
        DSPInit();
    }
    DSPAddTask(&__AXDSPTask);
    while (!__AXDSPInitFlag) {}
}

void __AXOutInit(u32 mode) {
    s32 i;
    u32* output;
    u32* other;
    void* remotes[AX_MAX_REMOTES];

    __AXOutFrame = 0;
    __AXAiDmaFrame = 0;
    __AXOutputBufferMode = mode;
    __AXDebugSteppingMode = FALSE;

    for (output = (u32*)__AXOutBuffer, i = 0; i < sizeof(__AXOutBuffer) / sizeof(u32); i++) {
        *output++ = 0;
    }
    DCFlushRange(__AXOutBuffer, sizeof(__AXOutBuffer));

    for (other = (u32*)__AXOutSBuffer, i = 0; i < sizeof(__AXOutSBuffer) / sizeof(u32); i++) {
        *other++ = 0;
    }
    DCFlushRange(__AXOutSBuffer, sizeof(__AXOutSBuffer));

    for (other = (u32*)__AXRmtOutBuffer, i = 0; i < sizeof(__AXRmtOutBuffer) / sizeof(u32); i++) {
        *other++ = 0;
    }
    DCFlushRange(__AXRmtOutBuffer, sizeof(__AXRmtOutBuffer));

    __AXOutInitDSP();
    AIRegisterDMACallback(__AXOutAiCallback);

    remotes[0] = __AXRmtOutBuffer[0];
    remotes[1] = __AXRmtOutBuffer[1];
    remotes[2] = __AXRmtOutBuffer[2];
    remotes[3] = __AXRmtOutBuffer[3];
    __AXRmtCpuPtr = AX_REMOTE_SAMPLES_PER_FRAME;
    __AXRmtDspPtr = AX_REMOTE_SAMPLES_PER_FRAME;
    __AXRmtBuffLen = REMOTE_BUFFER_SAMPLES;

    if (__AXOutputBufferMode == OUTPUT_MODE_TRIPLE) {
        __AXNextFrame(__AXOutSBuffer, __AXOutBuffer[2], remotes);
    } else {
        __AXNextFrame(__AXOutSBuffer, __AXOutBuffer[1], remotes);
    }

    __AXOutDspReady = FRAME_WAITING_SPEAKERS;
    __AXUserFrameCallback = NULL;

    if (__AXOutputBufferMode == OUTPUT_MODE_TRIPLE) {
        AIInitDMA((u32)__AXOutBuffer[__AXAiDmaFrame], OUTPUT_FRAME_SIZE);
        __AXAiDmaFrame++;
    } else {
        AIInitDMA((u32)__AXOutBuffer[__AXOutFrame], OUTPUT_FRAME_SIZE);
    }

    AIStartDMA();
    __AXExceedCallback = NULL;
}

AXFrameCallback AXRegisterCallback(AXFrameCallback callback) {
    AXFrameCallback previous = __AXUserFrameCallback;
    BOOL enabled = OSDisableInterrupts();

    __AXUserFrameCallback = callback;
    OSRestoreInterrupts(enabled);
    return previous;
}

s32 AXRmtGetSamplesLeft(void) {
    // The last two frames may not be ready yet
    s32 samples = __AXRmtDspPtr - AX_REMOTE_SAMPLES_PER_FRAME * 2;

    if (samples < 0) {
        samples += __AXRmtBuffLen;
    }
    samples -= __AXRmtCpuPtr;
    if (samples < 0) {
        samples += __AXRmtBuffLen;
    }
    return samples;
}

s32 AXRmtGetSamples(s32 chan, s16* samples, s32 count) {
    s32 available = AXRmtGetSamplesLeft();
    s32 copied = count > available ? available : count;
    s32 position = __AXRmtCpuPtr;
    s32 i;

    for (i = 0; i < copied; i++) {
        *samples++ = __AXRmtOutBuffer[chan][position];
        if (++position >= __AXRmtBuffLen) {
            position = 0;
        }
    }

    DCInvalidateRange(__AXRmtOutBuffer[chan], __AXRmtBuffLen * sizeof(s16));
    return copied;
}

s32 AXRmtAdvancePtr(s32 count) {
    s32 available = AXRmtGetSamplesLeft();
    s32 advanced = count > available ? available : count;

    __AXRmtCpuPtr += advanced;
    if (__AXRmtCpuPtr >= __AXRmtBuffLen) {
        __AXRmtCpuPtr -= __AXRmtBuffLen;
    }
    return advanced;
}
