#include "revolution/base/PPCArch.h"
#include "revolution/gx/GXInternal.h"
#include "revolution/os.h"
#include "revolution/os/OSAddress.h"
#include "revolution/os/OSContext.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSThread.h"
#include <string.h>

#define INTERRUPT_PI_CP 17
#define INTERRUPT_MASK(interrupt) (0x80000000 >> (interrupt))

// Bytes left free when the overflow interrupt suspends the thread
#define HI_WATERMARK_MARGIN 0x4000

// The processor writes to one FIFO and the graphics processor reads from another. They are linked when both are the
// same memory, and then the hardware moves the write pointer by itself.
static GXFifoObjData CPUFifo;
static GXFifoObjData GPFifo;
static GXBool CPUFifoReady = GX_FALSE;
static GXBool GPFifoReady = GX_FALSE;

static GXBool CPGPLinked;
static OSThread* __GXCurrentThread;
static volatile BOOL GXOverflowSuspendInProgress;
static GXBreakPtCallback BreakPointCB;
volatile void* __GXCurrentBP;
static volatile u32 __GXOverflowCount;

static void __GXWriteFifoIntEnable(GXBool overflow, GXBool underflow);
static void __GXWriteFifoIntReset(GXBool overflow, GXBool underflow);
static void GXInitFifoPtrs(GXFifoObj* fifo, void* readPtr, void* writePtr);

// A full FIFO stops the thread that draws until the graphics processor has read enough of it.

static void GXOverflowHandler(__OSInterrupt interrupt, OSContext* context) {
    __GXOverflowCount++;
    __GXWriteFifoIntEnable(GX_FALSE, GX_TRUE);
    __GXWriteFifoIntReset(GX_TRUE, GX_FALSE);
    GXOverflowSuspendInProgress = TRUE;
    OSSuspendThread(__GXCurrentThread);
}

static void GXUnderflowHandler(__OSInterrupt interrupt, OSContext* context) {
    OSResumeThread(__GXCurrentThread);
    GXOverflowSuspendInProgress = FALSE;
    __GXWriteFifoIntReset(GX_TRUE, GX_TRUE);
    __GXWriteFifoIntEnable(GX_TRUE, GX_FALSE);
}

static void __GXFifoReadEnable(void) {
    GX_SET(gx->cpControl, CP_CONTROL_READ, 1);
    GX_CP_REG(CP_CONTROL) = gx->cpControl;
}

static void __GXFifoReadDisable(void) {
    GX_SET(gx->cpControl, CP_CONTROL_READ, 0);
    GX_CP_REG(CP_CONTROL) = gx->cpControl;
}

static void __GXFifoLink(GXBool linked) {
    GX_SET(gx->cpControl, CP_CONTROL_LINK, linked ? 1 : 0);
    GX_CP_REG(CP_CONTROL) = gx->cpControl;
}

static void GXBreakPointHandler(__OSInterrupt interrupt, OSContext* context) {
    OSContext callbackContext;

    GX_SET(gx->cpControl, CP_CONTROL_BREAKPOINT_INT, 0);
    GX_CP_REG(CP_CONTROL) = gx->cpControl;

    if (BreakPointCB) {
        OSClearContext(&callbackContext);
        OSSetCurrentContext(&callbackContext);
        BreakPointCB();
        OSClearContext(&callbackContext);
        OSSetCurrentContext(context);
    }
}

void GXCPInterruptHandler(__OSInterrupt interrupt, OSContext* context) {
    gx->cpStatus = GX_CP_REG(CP_STATUS);

    if (GX_GET(gx->cpControl, CP_CONTROL_UNDERFLOW_INT) && GX_GET(gx->cpStatus, CP_STATUS_UNDERFLOW)) {
        GXUnderflowHandler(interrupt, context);
    }
    if (GX_GET(gx->cpControl, CP_CONTROL_OVERFLOW_INT) && GX_GET(gx->cpStatus, CP_STATUS_OVERFLOW)) {
        GXOverflowHandler(interrupt, context);
    }
    if (GX_GET(gx->cpControl, CP_CONTROL_BREAKPOINT_INT) && GX_GET(gx->cpStatus, CP_STATUS_BREAKPOINT)) {
        GXBreakPointHandler(interrupt, context);
    }
}

static void GXInitFifoLimits(GXFifoObj* fifo, u32 hiWatermark, u32 loWatermark) {
    GXFifoObjData* data = (GXFifoObjData*)fifo;
    data->hiWatermark = hiWatermark;
    data->loWatermark = loWatermark;
}

void GXInitFifoBase(GXFifoObj* fifo, void* base, u32 size) {
    GXFifoObjData* data = (GXFifoObjData*)fifo;
    data->base = base;
    data->top = (u8*)base + size - 4;
    data->size = size;
    data->count = 0;
    GXInitFifoLimits(fifo, size - HI_WATERMARK_MARGIN, OSRoundDown32B(size / 2));
    GXInitFifoPtrs(fifo, base, base);
}

static void GXInitFifoPtrs(GXFifoObj* fifo, void* readPtr, void* writePtr) {
    GXFifoObjData* data = (GXFifoObjData*)fifo;
    BOOL enabled = OSDisableInterrupts();

    data->readPtr = readPtr;
    data->writePtr = writePtr;
    data->count = (u8*)writePtr - (u8*)readPtr;
    if (data->count < 0) {
        data->count += data->size;
    }
    OSRestoreInterrupts(enabled);
}

GXBool CPGPLinkCheck(void) {
    u32 equal = 0;
    s32 cpuAfterGp;
    s32 gpAfterCpu;
    s32 overlap;

    if (!CPUFifoReady || !GPFifoReady) {
        return GX_FALSE;
    }

    if (CPUFifo.base == GPFifo.base) {
        equal++;
    }
    if (CPUFifo.top == GPFifo.top) {
        equal++;
    }
    if (equal == 2) {
        if (CPUFifo.hiWatermark == GPFifo.hiWatermark) {
            equal++;
        }
        if (CPUFifo.loWatermark == GPFifo.loWatermark) {
            equal++;
        }
        return GX_TRUE;
    }

    cpuAfterGp = CPUFifo.top - GPFifo.base;
    gpAfterCpu = GPFifo.top - CPUFifo.base;
    overlap = (cpuAfterGp > 0 && gpAfterCpu > 0) || (cpuAfterGp < 0 && gpAfterCpu < 0);
    if (overlap) {
        OSReport("CPUFifo: %08X - %08X\n", (u32)CPUFifo.base, (u32)CPUFifo.top);
        OSReport("GP Fifo: %08X - %08X\n", (u32)GPFifo.base, (u32)GPFifo.top);
    }
    return GX_FALSE;
}

#define SET_CPU_WRITE_POINTER(reg)                                                                                     \
    do {                                                                                                               \
        GX_SET(reg, PIFIFO_WRITE_ADDR, GX_PHYSICAL(CPUFifo.writePtr) >> 5);                                            \
        GX_SET(reg, PIFIFO_WRITE_WRAP, 0);                                                                             \
        GX_PI_REG(PI_FIFO_WRITE) = reg;                                                                                \
    } while (0)

void GXSetCPUFifo(const GXFifoObj* fifo) {
    const GXFifoObjData* data = (const GXFifoObjData*)fifo;
    BOOL enabled = OSDisableInterrupts();
    u32 reg;

    if (fifo == NULL) {
        CPUFifoReady = GX_FALSE;
        CPGPLinked = GX_FALSE;
        CPUFifo.cpuBound = CPUFifo.gpBound = GX_FALSE;
        OSRestoreInterrupts(enabled);
        return;
    }

    CPUFifo = *data;
    CPUFifoReady = GX_TRUE;
    CPUFifo.cpuBound = GX_TRUE;

    if (CPGPLinkCheck()) {
        CPGPLinked = GX_TRUE;
        CPUFifo.gpBound = GX_TRUE;
        reg = 0;
        GX_PI_REG(PI_FIFO_BASE) = GX_PHYSICAL(CPUFifo.base);
        GX_PI_REG(PI_FIFO_TOP) = GX_PHYSICAL(CPUFifo.top);
        SET_CPU_WRITE_POINTER(reg);
        __GXWriteFifoIntReset(GX_TRUE, GX_TRUE);
        __GXWriteFifoIntEnable(GX_TRUE, GX_FALSE);
        __GXFifoLink(GX_TRUE);
    } else {
        CPUFifo.gpBound = GX_FALSE;
        if (CPGPLinked) {
            __GXFifoLink(GX_FALSE);
            CPGPLinked = GX_FALSE;
        }
        __GXWriteFifoIntEnable(GX_FALSE, GX_FALSE);
        reg = 0;
        GX_PI_REG(PI_FIFO_BASE) = GX_PHYSICAL(CPUFifo.base);
        GX_PI_REG(PI_FIFO_TOP) = GX_PHYSICAL(CPUFifo.top);
        SET_CPU_WRITE_POINTER(reg);
    }
    PPCSync();
    OSRestoreInterrupts(enabled);
}

void GXSetGPFifo(const GXFifoObj* fifo) {
    const GXFifoObjData* data = (const GXFifoObjData*)fifo;
    BOOL enabled;
    u32 control;

    enabled = OSDisableInterrupts();
    __GXFifoReadDisable();
    __GXWriteFifoIntEnable(GX_FALSE, GX_FALSE);

    if (fifo == NULL) {
        GPFifoReady = GX_FALSE;
        CPGPLinked = GX_FALSE;
        __GXFifoLink(GX_FALSE);
        GPFifo.gpBound = GPFifo.cpuBound = GX_FALSE;
        OSRestoreInterrupts(enabled);
        return;
    }

    GPFifo = *data;
    GPFifoReady = GX_TRUE;
    GPFifo.gpBound = GX_TRUE;

    // All the low halves first
    GX_CP_REG(CP_FIFO_BASE) = GX_PHYSICAL(GPFifo.base);
    GX_CP_REG(CP_FIFO_TOP) = GX_PHYSICAL(GPFifo.top);
    GX_CP_REG(CP_FIFO_COUNT) = GPFifo.count;
    GX_CP_REG(CP_FIFO_WRITE) = GX_PHYSICAL(GPFifo.writePtr);
    GX_CP_REG(CP_FIFO_READ) = GX_PHYSICAL(GPFifo.readPtr);
    GX_CP_REG(CP_FIFO_HI_WATER) = GPFifo.hiWatermark;
    GX_CP_REG(CP_FIFO_LO_WATER) = GPFifo.loWatermark;
    GX_CP_REG(CP_FIFO_BASE + 1) = GX_PHYSICAL(GPFifo.base) >> 16;
    GX_CP_REG(CP_FIFO_TOP + 1) = GX_PHYSICAL(GPFifo.top) >> 16;
    GX_CP_REG(CP_FIFO_COUNT + 1) = GPFifo.count >> 16;
    GX_CP_REG(CP_FIFO_WRITE + 1) = GX_PHYSICAL(GPFifo.writePtr) >> 16;
    GX_CP_REG(CP_FIFO_READ + 1) = GX_PHYSICAL(GPFifo.readPtr) >> 16;
    GX_CP_REG(CP_FIFO_HI_WATER + 1) = GPFifo.hiWatermark >> 16;
    GX_CP_REG(CP_FIFO_LO_WATER + 1) = GPFifo.loWatermark >> 16;
    PPCSync();

    if (CPGPLinkCheck()) {
        CPGPLinked = GX_TRUE;
        GPFifo.cpuBound = GX_TRUE;
        __GXWriteFifoIntEnable(GX_TRUE, GX_FALSE);
        __GXFifoLink(GX_TRUE);
    } else {
        CPGPLinked = GX_FALSE;
        GPFifo.cpuBound = GX_FALSE;
        __GXWriteFifoIntEnable(GX_FALSE, GX_FALSE);
        __GXFifoLink(GX_FALSE);
    }

    // Turning the break point off for a moment forgets the one of the previous FIFO.
    control = gx->cpControl;
    GX_SET(control, CP_CONTROL_BREAKPOINT, 0);
    GX_SET(control, CP_CONTROL_BREAKPOINT_INT, 0);
    GX_CP_REG(CP_CONTROL) = control;
    GX_CP_REG(CP_CONTROL) = gx->cpControl;

    __GXWriteFifoIntReset(GX_TRUE, GX_TRUE);
    __GXFifoReadEnable();
    OSRestoreInterrupts(enabled);
}

GXBool __GXIsGPFifoReady(void) {
    return GPFifoReady;
}

GXBreakPtCallback GXSetBreakPtCallback(GXBreakPtCallback callback) {
    GXBreakPtCallback previous = BreakPointCB;
    BOOL enabled = OSDisableInterrupts();
    BreakPointCB = callback;
    OSRestoreInterrupts(enabled);
    return previous;
}

void __GXFifoInit(void) {
    __OSSetInterruptHandler(INTERRUPT_PI_CP, GXCPInterruptHandler);
    __OSUnmaskInterrupts(INTERRUPT_MASK(INTERRUPT_PI_CP));
    __GXCurrentThread = OSGetCurrentThread();
    GXOverflowSuspendInProgress = FALSE;
    memset(&CPUFifo, 0, sizeof(CPUFifo));
    memset(&GPFifo, 0, sizeof(GPFifo));
    CPUFifoReady = GX_FALSE;
    GPFifoReady = GX_FALSE;
}

// Throws away what the graphics processor has not read yet.
void __GXCleanGPFifo(void) {
    BOOL enabled;

    if (!GPFifoReady) {
        return;
    }

    enabled = OSDisableInterrupts();
    __GXFifoReadDisable();
    __GXWriteFifoIntEnable(GX_FALSE, GX_FALSE);

    GPFifo.readPtr = GPFifo.writePtr;
    GPFifo.count = 0;
    GX_CP_REG(CP_FIFO_COUNT) = GPFifo.count;
    GX_CP_REG(CP_FIFO_WRITE) = GX_PHYSICAL(GPFifo.writePtr);
    GX_CP_REG(CP_FIFO_READ) = GX_PHYSICAL(GPFifo.readPtr);
    GX_CP_REG(CP_FIFO_COUNT + 1) = GPFifo.count >> 16;
    GX_CP_REG(CP_FIFO_WRITE + 1) = GX_PHYSICAL(GPFifo.writePtr) >> 16;
    GX_CP_REG(CP_FIFO_READ + 1) = GX_PHYSICAL(GPFifo.readPtr) >> 16;
    PPCSync();

    if (CPGPLinked) {
        u32 reg = 0;
        CPUFifo.readPtr = GPFifo.readPtr;
        CPUFifo.writePtr = GPFifo.writePtr;
        CPUFifo.count = GPFifo.count;
        SET_CPU_WRITE_POINTER(reg);
        __GXWriteFifoIntEnable(GX_TRUE, GX_FALSE);
        __GXFifoLink(GX_TRUE);
    }

    GX_SET(gx->cpControl, CP_CONTROL_BREAKPOINT, 0);
    GX_SET(gx->cpControl, CP_CONTROL_BREAKPOINT_INT, 0);
    GX_CP_REG(CP_CONTROL) = gx->cpControl;
    __GXCurrentBP = 0;

    __GXWriteFifoIntReset(GX_TRUE, GX_TRUE);
    __GXFifoReadEnable();
    OSRestoreInterrupts(enabled);
}

static void __GXWriteFifoIntEnable(GXBool overflow, GXBool underflow) {
    GX_SET(gx->cpControl, CP_CONTROL_OVERFLOW_INT, overflow);
    GX_SET(gx->cpControl, CP_CONTROL_UNDERFLOW_INT, underflow);
    GX_CP_REG(CP_CONTROL) = gx->cpControl;
}

static void __GXWriteFifoIntReset(GXBool overflow, GXBool underflow) {
    GX_SET(gx->cpClear, CP_CLEAR_OVERFLOW, overflow);
    GX_SET(gx->cpClear, CP_CLEAR_UNDERFLOW, underflow);
    GX_CP_REG(CP_CLEAR) = gx->cpClear;
}
