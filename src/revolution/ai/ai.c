#include "revolution/ai.h"
#include "revolution/hw_regs.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSContext.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSTime.h"

// Indexes in DSP_REGS: the DMA that feeds the speakers is in the block of the DSP
#define DSP_CONTROL 5
#define DMA_ADDR_HIGH 24
#define DMA_ADDR_LOW 25
#define DMA_CONTROL 27
#define DMA_BLOCKS_LEFT 29

#define DSP_CONTROL_AI_INTERRUPT 0x08
#define DSP_CONTROL_AR_INTERRUPT 0x20
#define DSP_CONTROL_DSP_INTERRUPT 0x80

#define DMA_START 0x8000
#define DMA_LENGTH_MASK 0x7FFF
#define DMA_BLOCK_SHIFT 5

// Indexes in AI_REGS
#define AI_CONTROL 0
#define AI_VOLUME 1
#define AI_SAMPLE_COUNTER 2
#define AI_INTERRUPT_TIMING 3

#define AI_CONTROL_PLAY 0x01
#define AI_CONTROL_STREAM_48KHZ 0x02
#define AI_CONTROL_INTERRUPT_MASK 0x04
#define AI_CONTROL_INTERRUPT_VALID 0x10
#define AI_CONTROL_RESET_COUNTER 0x20
#define AI_CONTROL_DSP_32KHZ 0x40

#define SAMPLE_COUNT_MASK 0x7FFFFFFF

#define AI_INTERRUPT 5
#define AI_INTERRUPT_MASK (0x80000000u >> AI_INTERRUPT)

#define NSEC_TO_TICKS(nsec, clock) (((nsec) * ((clock) / 125000)) / 8000)
#define SET_FIELD(reg, value, mask, shift) (reg) = ((reg) & ~(mask)) | ((value) << (shift))

const char* __AIVersion = "<< RVL_SDK - AI \trelease build: Feb 27 2009 10:01:30 (0x4302_145) >>";

static AIDCallback __AID_Callback;
static u8* __CallbackStack;
static u8* __OldStack;
static volatile BOOL __AI_init_flag = FALSE;
static volatile BOOL __AID_Active = FALSE;

// Limits of the time that one sample takes at each rate, and how long to wait after measuring it
static OSTime bound_32KHz;
static OSTime bound_48KHz;
static OSTime min_wait;
static OSTime max_wait;
static OSTime buffer;

static void __AIDHandler(__OSInterrupt interrupt, OSContext* context);
static void __AICallbackStackSwitch(register void* callback);
static void __AI_SRC_INIT(void);

AIDCallback AIRegisterDMACallback(AIDCallback callback) {
    AIDCallback previous;
    BOOL enabled;

    previous = __AID_Callback;
    enabled = OSDisableInterrupts();
    __AID_Callback = callback;
    OSRestoreInterrupts(enabled);
    return previous;
}

void AIInitDMA(u32 addr, u32 length) {
    BOOL enabled;

    enabled = OSDisableInterrupts();
    DSP_REGS[DMA_ADDR_HIGH] = (DSP_REGS[DMA_ADDR_HIGH] & ~0x1FFF) | (addr >> 16);
    DSP_REGS[DMA_ADDR_LOW] = (DSP_REGS[DMA_ADDR_LOW] & ~0xFFE0) | (addr & 0xFFFF);
    DSP_REGS[DMA_CONTROL] = (DSP_REGS[DMA_CONTROL] & ~DMA_LENGTH_MASK) | ((length >> DMA_BLOCK_SHIFT) & 0xFFFF);
    OSRestoreInterrupts(enabled);
}

void AIStartDMA(void) {
    DSP_REGS[DMA_CONTROL] |= DMA_START;
}

u32 AIGetDMABytesLeft(void) {
    return (DSP_REGS[DMA_BLOCKS_LEFT] & DMA_LENGTH_MASK) << DMA_BLOCK_SHIFT;
}

u32 AIGetDMAStartAddr(void) {
    return ((DSP_REGS[DMA_ADDR_HIGH] & 0x1FFF) << 16) | (DSP_REGS[DMA_ADDR_LOW] & 0xFFE0);
}

u32 AIGetDMALength(void) {
    return (DSP_REGS[DMA_CONTROL] & DMA_LENGTH_MASK) << DMA_BLOCK_SHIFT;
}

static u32 AIGetDSPSampleRate(void) {
    return ((AI_REGS[AI_CONTROL] & AI_CONTROL_DSP_32KHZ) >> 6) ^ 1;
}

static void AISetDSPSampleRate(u32 rate) {
    BOOL enabled;

    if (rate != AIGetDSPSampleRate()) {
        AI_REGS[AI_CONTROL] &= ~AI_CONTROL_DSP_32KHZ;
        if (rate == AI_SAMPLERATE_32KHZ) {
            enabled = OSDisableInterrupts();
            __AI_SRC_INIT();
            AI_REGS[AI_CONTROL] |= AI_CONTROL_DSP_32KHZ;
            OSRestoreInterrupts(enabled);
        }
    }
}

BOOL AICheckInit(void) {
    return __AI_init_flag;
}

void AIInit(u8* stack) {
    u32 control;
    u32 clock;

    if (__AI_init_flag == TRUE) {
        return;
    }

    OSRegisterVersion(__AIVersion);

    clock = OS_TIMER_CLOCK;
    bound_32KHz = NSEC_TO_TICKS(31524, clock);
    bound_48KHz = NSEC_TO_TICKS(42024, clock);
    min_wait = NSEC_TO_TICKS(42000, clock);
    max_wait = NSEC_TO_TICKS(63000, clock);
    buffer = NSEC_TO_TICKS(3000, clock);

    control = AI_REGS[AI_CONTROL];
    control &= ~(AI_CONTROL_PLAY | AI_CONTROL_INTERRUPT_MASK | AI_CONTROL_INTERRUPT_VALID);
    AI_REGS[AI_CONTROL] = control;
    AI_REGS[AI_VOLUME] = 0;
    AI_REGS[AI_INTERRUPT_TIMING] = 0;
    SET_FIELD(AI_REGS[AI_CONTROL], 1, AI_CONTROL_RESET_COUNTER, 5);

    AISetDSPSampleRate(AI_SAMPLERATE_32KHZ);

    __AID_Callback = NULL;
    __CallbackStack = stack;
    __OSSetInterruptHandler(AI_INTERRUPT, __AIDHandler);
    __OSUnmaskInterrupts(AI_INTERRUPT_MASK);
    __AI_init_flag = TRUE;
}

static void __AIDHandler(__OSInterrupt interrupt, OSContext* context) {
    OSContext callbackContext;
    u16 control;

    // The interrupt flags are cleared by writing 1, so the ones of the others have to go as 0
    control = DSP_REGS[DSP_CONTROL];
    control = (control & ~(DSP_CONTROL_DSP_INTERRUPT | DSP_CONTROL_AR_INTERRUPT)) | DSP_CONTROL_AI_INTERRUPT;
    DSP_REGS[DSP_CONTROL] = control;

    OSClearContext(&callbackContext);
    OSSetCurrentContext(&callbackContext);

    if (__AID_Callback) {
        if (!__AID_Active) {
            __AID_Active = TRUE;
            if (__CallbackStack != NULL) {
                __AICallbackStackSwitch(__AID_Callback);
            } else {
                __AID_Callback();
            }
            __AID_Active = FALSE;
        }
    }

    OSClearContext(&callbackContext);
    OSSetCurrentContext(context);
}

// Calls the callback on the stack given to AIInit
static asm void __AICallbackStackSwitch(register void* callback) {
    // clang-format off
    fralloc

    lis r5, __OldStack@ha
    addi r5, r5, __OldStack@l
    stw r1, 0(r5)

    lis r5, __CallbackStack@ha
    addi r5, r5, __CallbackStack@l
    lwz r1, 0(r5)
    subi r1, r1, 8

    mtlr callback
    blrl

    lis r5, __OldStack@ha
    addi r5, r5, __OldStack@l
    lwz r1, 0(r5)

    frfree
    blr
    // clang-format on
}

// Starts the sample rate converter at the right moment. Measures how long one sample takes, tries again while the
// answer makes no sense, and then waits for a time that depends on it.
static void __AI_SRC_INIT(void) {
    OSTime start = 0;
    OSTime end = 0;
    OSTime elapsed = 0;
    OSTime wait;
    u32 firstCount;
    u32 secondCount;
    u32 done = FALSE;

    wait = 0;

    while (done == FALSE) {
        SET_FIELD(AI_REGS[AI_CONTROL], 1, AI_CONTROL_RESET_COUNTER, 5);
        SET_FIELD(AI_REGS[AI_CONTROL], 0, AI_CONTROL_STREAM_48KHZ, 1);
        SET_FIELD(AI_REGS[AI_CONTROL], 1, AI_CONTROL_PLAY, 0);

        firstCount = AI_REGS[AI_SAMPLE_COUNTER] & SAMPLE_COUNT_MASK;
        while (firstCount == (AI_REGS[AI_SAMPLE_COUNTER] & SAMPLE_COUNT_MASK)) {}
        start = OSGetTime();

        SET_FIELD(AI_REGS[AI_CONTROL], 1, AI_CONTROL_STREAM_48KHZ, 1);
        SET_FIELD(AI_REGS[AI_CONTROL], 1, AI_CONTROL_PLAY, 0);

        secondCount = AI_REGS[AI_SAMPLE_COUNTER] & SAMPLE_COUNT_MASK;
        while (secondCount == (AI_REGS[AI_SAMPLE_COUNTER] & SAMPLE_COUNT_MASK)) {}
        end = OSGetTime();

        elapsed = end - start;
        SET_FIELD(AI_REGS[AI_CONTROL], 0, AI_CONTROL_STREAM_48KHZ, 1);
        SET_FIELD(AI_REGS[AI_CONTROL], 0, AI_CONTROL_PLAY, 0);

        if (elapsed < bound_32KHz - buffer) {
            wait = min_wait;
            done = TRUE;
        } else if (elapsed >= bound_32KHz + buffer && elapsed < bound_48KHz - buffer) {
            wait = max_wait;
            done = TRUE;
        } else {
            done = FALSE;
        }
    }

    while (end + wait > OSGetTime()) {}
}
