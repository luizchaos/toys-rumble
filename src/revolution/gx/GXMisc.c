#include "revolution/base/PPCArch.h"
#include "revolution/gx/GXInternal.h"
#include "revolution/hw_regs.h"
#include "revolution/os/OSContext.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSThread.h"
#include "revolution/os/OSTime.h"

#define INTERRUPT_PE_TOKEN 18
#define INTERRUPT_PE_FINISH 19
#define INTERRUPT_MASK(interrupt) (0x80000000 >> (interrupt))

static GXDrawSyncCallback TokenCB;
static GXDrawDoneCallback DrawDoneCB;
static volatile GXBool DrawDone;
static OSThreadQueue FinishQueue;

void GXSetMisc(GXMiscToken token, u32 value) {
    switch (token) {
        case GX_MT_NULL:
            break;
        case GX_MT_XF_FLUSH:
            gx->flushVertexCount = value;
            gx->noFlush = !gx->flushVertexCount;
            gx->lastWasXF = GX_TRUE;
            if (gx->flushVertexCount > 0) {
                gx->dirtyState |= GX_DIRTY_VTX_DESC;
            }
            break;
        case GX_MT_DL_SAVE_CONTEXT:
            gx->saveDisplayListContext = value != 0;
            break;
        case GX_MT_ABORT_WAIT_COPYOUT:
            gx->abortWaitCopy = value != 0;
            break;
    }
}

// 32 bytes of padding are enough to push what is in the write gather pipe out to memory.
void GXFlush(void) {
    if (gx->dirtyState) {
        __GXSetDirtyState();
    }
    GX_PUT32(0);
    GX_PUT32(0);
    GX_PUT32(0);
    GX_PUT32(0);
    GX_PUT32(0);
    GX_PUT32(0);
    GX_PUT32(0);
    GX_PUT32(0);
    PPCSync();
}

static void AbortWait(u32 clocks) {
    OSTime start;
    OSTime now;

    start = OSGetTime();
    do {
        now = OSGetTime();
    } while (now - start <= clocks / 4);
}

// A copy in progress is over once the pixel engine stops asking for memory.
static void AbortWaitCopyDone(void) {
    u32 requests;
    u32 previous;

    requests = GX_PE_REQUESTS();
    do {
        previous = requests;
        AbortWait(32);
        requests = GX_PE_REQUESTS();
    } while (requests != previous);
}

void __GXAbort(void) {
    if (gx->abortWaitCopy && __GXIsGPFifoReady()) {
        AbortWaitCopyDone();
    }
    PI_REGS[PI_FIFO_RESET] = 1;
    AbortWait(200);
    PI_REGS[PI_FIFO_RESET] = 0;
    AbortWait(20);
}

void GXAbortFrame(void) {
    __GXAbort();
    if (__GXIsGPFifoReady()) {
        __GXCleanGPFifo();
        __GXInitRevisionBits();
        gx->dirtyState = 0;
        GXFlush();
    }
}

void GXSetDrawDone(void) {
    u32 reg;
    BOOL enabled;

    enabled = OSDisableInterrupts();
    reg = 2 | GX_BITS(BP_ID, BP_DRAW_DONE);
    GX_LOAD_BP(reg);
    GXFlush();
    DrawDone = GX_FALSE;
    OSRestoreInterrupts(enabled);
    GX_SENT_BP();
}

void GXWaitDrawDone(void) {
    BOOL enabled = OSDisableInterrupts();
    while (!DrawDone) {
        OSSleepThread(&FinishQueue);
    }
    OSRestoreInterrupts(enabled);
}

void GXDrawDone(void) {
    GXSetDrawDone();
    GXWaitDrawDone();
}

void GXPixModeSync(void) {
    GX_LOAD_BP(gx->pixelCtrl);
    GX_SENT_BP();
}

// The Poke functions change how the processor itself writes and reads the embedded framebuffer.

void GXPokeAlphaMode(GXCompare func, u8 threshold) {
    u32 reg = func << 8 | threshold;
    GX_PE_REG(PE_ALPHA_MODE) = reg;
}

void GXPokeAlphaRead(GXAlphaReadMode mode) {
    u32 reg = 0;
    GX_SET(reg, PEREAD_ALPHA, mode);
    GX_SET(reg, PEREAD_Z24, 1);
    GX_PE_REG(PE_READ_MODE) = reg;
}

void GXPokeAlphaUpdate(GXBool enable) {
    u32 reg = GX_PE_REG(PE_BLEND);
    GX_SET(reg, BLEND_ALPHA_UPDATE, enable);
    GX_PE_REG(PE_BLEND) = reg;
}

void GXPokeBlendMode(GXBlendMode type, GXBlendFactor src, GXBlendFactor dst, GXLogicOp op) {
    u32 reg = GX_PE_REG(PE_BLEND);
    GX_SET(reg, BLEND_ENABLE, type == GX_BM_BLEND || type == GX_BM_SUBTRACT);
    GX_SET(reg, BLEND_SUBTRACT, type == GX_BM_SUBTRACT);
    GX_SET(reg, BLEND_LOGIC_ENABLE, type == GX_BM_LOGIC);
    GX_SET(reg, BLEND_LOGIC_OP, op);
    GX_SET(reg, BLEND_SRC_FACTOR, src);
    GX_SET(reg, BLEND_DST_FACTOR, dst);
    GX_SET(reg, BP_ID, BP_BLEND);
    GX_PE_REG(PE_BLEND) = reg;
}

void GXPokeColorUpdate(GXBool enable) {
    u32 reg = GX_PE_REG(PE_BLEND);
    GX_SET(reg, BLEND_COLOR_UPDATE, enable);
    GX_PE_REG(PE_BLEND) = reg;
}

void GXPokeDstAlpha(GXBool enable, u8 alpha) {
    u32 reg = 0;
    GX_SET(reg, DSTALPHA_VALUE, alpha);
    GX_SET(reg, DSTALPHA_ENABLE, enable);
    GX_PE_REG(PE_DST_ALPHA) = reg;
}

void GXPokeDither(GXBool enable) {
    u32 reg = GX_PE_REG(PE_BLEND);
    GX_SET(reg, BLEND_DITHER, enable);
    GX_PE_REG(PE_BLEND) = reg;
}

void GXPokeZMode(GXBool compare, GXCompare func, GXBool update) {
    u32 reg = 0;
    GX_SET(reg, ZMODE_COMPARE, compare);
    GX_SET(reg, ZMODE_FUNC, func);
    GX_SET(reg, ZMODE_UPDATE, update);
    GX_PE_REG(PE_ZMODE) = reg;
}

GXDrawSyncCallback GXSetDrawSyncCallback(GXDrawSyncCallback callback) {
    GXDrawSyncCallback previous = TokenCB;
    BOOL enabled = OSDisableInterrupts();
    TokenCB = callback;
    OSRestoreInterrupts(enabled);
    return previous;
}

static void GXTokenInterruptHandler(__OSInterrupt interrupt, OSContext* context) {
    u16 token;
    OSContext callbackContext;
    u32 reg;

    token = GX_PE_REG(PE_TOKEN);
    if (TokenCB) {
        OSClearContext(&callbackContext);
        OSSetCurrentContext(&callbackContext);
        TokenCB(token);
        OSClearContext(&callbackContext);
        OSSetCurrentContext(context);
    }
    reg = GX_PE_REG(PE_INTERRUPT);
    GX_SET(reg, PEINT_TOKEN_CLEAR, 1);
    GX_PE_REG(PE_INTERRUPT) = reg;
}

GXDrawDoneCallback GXSetDrawDoneCallback(GXDrawDoneCallback callback) {
    GXDrawDoneCallback previous = DrawDoneCB;
    BOOL enabled = OSDisableInterrupts();
    DrawDoneCB = callback;
    OSRestoreInterrupts(enabled);
    return previous;
}

static void GXFinishInterruptHandler(__OSInterrupt interrupt, OSContext* context) {
    OSContext callbackContext;
    u32 reg;

    reg = GX_PE_REG(PE_INTERRUPT);
    GX_SET(reg, PEINT_DONE_CLEAR, 1);
    GX_PE_REG(PE_INTERRUPT) = reg;
    DrawDone = GX_TRUE;

    if (DrawDoneCB) {
        OSClearContext(&callbackContext);
        OSSetCurrentContext(&callbackContext);
        DrawDoneCB();
        OSClearContext(&callbackContext);
        OSSetCurrentContext(context);
    }
    OSWakeupThread(&FinishQueue);
}

void __GXPEInit(void) {
    u32 reg;

    __OSSetInterruptHandler(INTERRUPT_PE_TOKEN, GXTokenInterruptHandler);
    __OSSetInterruptHandler(INTERRUPT_PE_FINISH, GXFinishInterruptHandler);
    OSInitThreadQueue(&FinishQueue);
    __OSUnmaskInterrupts(INTERRUPT_MASK(INTERRUPT_PE_TOKEN));
    __OSUnmaskInterrupts(INTERRUPT_MASK(INTERRUPT_PE_FINISH));

    reg = GX_PE_REG(PE_INTERRUPT);
    GX_SET(reg, PEINT_TOKEN_CLEAR, 1);
    GX_SET(reg, PEINT_DONE_CLEAR, 1);
    GX_SET(reg, PEINT_TOKEN_ENABLE, 1);
    GX_SET(reg, PEINT_DONE_ENABLE, 1);
    GX_PE_REG(PE_INTERRUPT) = reg;
}
