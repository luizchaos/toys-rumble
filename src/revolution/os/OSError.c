#include "revolution/base/PPCArch.h"
#include "revolution/hw_regs.h"
#include "revolution/os/OSContext.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSException.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSThread.h"
#include "revolution/os/OSTime.h"
#include "stdarg.h"

#define OS_FPU_CONTEXT (*(OSContext**)0x800000D8)
#define OS_ACTIVE_THREADS (*(OSThreadQueue*)0x800000DC)

#define MSR_FP 0x2000
#define MSR_FE0_FE1 0x900
#define SRR1_RECOVERABLE 0x2
#define SRR1_FP_EXCEPTION 0x100000

#define FPSCR_ENABLE_BITS 0xF8
#define FPSCR_CLEAR_MASK 0x6005F8FF

int vprintf(const char* format, struct __va_list* args);

extern s16 __OSLastInterrupt;
extern u32 __OSLastInterruptSrr0;
extern OSTime __OSLastInterruptTime;

OSErrorHandler __OSErrorTable[OS_ERROR_MAX];
u32 __OSFpscrEnableBits = FPSCR_ENABLE_BITS;

__declspec(weak) void OSReport(const char* msg, ...) {
    va_list args;

    va_start(args, msg);
    vprintf(msg, args);
    va_end(args);
}

__declspec(weak) void OSPanic(const char* file, int line, const char* msg, ...) {
    va_list args;
    u32 depth;
    u32* frame;

    OSDisableInterrupts();
    va_start(args, msg);
    vprintf(msg, args);
    va_end(args);
    OSReport(" in \"%s\" on line %d.\n", file, line);

    OSReport("\nAddress:      Back Chain    LR Save\n");
    for (depth = 0, frame = (u32*)OSGetStackPointer(); frame != NULL && (u32)frame != 0xFFFFFFFF && depth++ < 16;
         frame = (u32*)*frame) {
        OSReport("0x%08x:   0x%08x    0x%08x\n", frame, frame[0], frame[1]);
    }

    PPCHalt();
}

OSErrorHandler OSSetErrorHandler(OSError error, OSErrorHandler handler) {
    OSErrorHandler previous;
    BOOL level;

    level = OSDisableInterrupts();
    previous = __OSErrorTable[error];
    __OSErrorTable[error] = handler;

    if (error == OS_ERROR_FLOATING_POINT) {
        OSThread* thread;
        u32 msr;
        u32 fpscr;

        msr = PPCMfmsr();
        PPCMtmsr(msr | MSR_FP);
        fpscr = PPCMffpscr();

        if (handler != NULL) {
            for (thread = OS_ACTIVE_THREADS.head; thread != NULL; thread = thread->linkActive.next) {
                thread->context.srr1 |= MSR_FE0_FE1;
                if (!(thread->context.state & OS_CONTEXT_STATE_FPSAVED)) {
                    int i;

                    thread->context.state |= OS_CONTEXT_STATE_FPSAVED;
                    for (i = 0; i < 32; i++) {
                        *(u64*)&thread->context.fpr[i] = 0xFFFFFFFFFFFFFFFFLL;
                        *(u64*)&thread->context.psf[i] = 0xFFFFFFFFFFFFFFFFLL;
                    }
                    thread->context.fpscr = 4;
                }
                thread->context.fpscr |= __OSFpscrEnableBits & FPSCR_ENABLE_BITS;
                thread->context.fpscr &= FPSCR_CLEAR_MASK;
            }
            fpscr |= __OSFpscrEnableBits & FPSCR_ENABLE_BITS;
            msr |= MSR_FE0_FE1;
        } else {
            for (thread = OS_ACTIVE_THREADS.head; thread != NULL; thread = thread->linkActive.next) {
                thread->context.srr1 &= ~MSR_FE0_FE1;
                thread->context.fpscr &= ~FPSCR_ENABLE_BITS;
                thread->context.fpscr &= FPSCR_CLEAR_MASK;
            }
            fpscr &= ~FPSCR_ENABLE_BITS;
            msr &= ~MSR_FE0_FE1;
        }

        PPCMtfpscr(fpscr & FPSCR_CLEAR_MASK);
        PPCMtmsr(msr);
    }

    OSRestoreInterrupts(level);
    return previous;
}

void __OSUnhandledException(u8 exception, OSContext* context, u32 dsisr, u32 dar) {
    OSTime now;

    now = OSGetTime();

    if (!(context->srr1 & SRR1_RECOVERABLE)) {
        OSReport("Non-recoverable Exception %d", exception);
    } else {
        if (exception == OS_EXCEPTION_PROGRAM && (context->srr1 & SRR1_FP_EXCEPTION) &&
            __OSErrorTable[OS_ERROR_FLOATING_POINT] != NULL) {
            u32 fpscr;
            u32 msr;

            exception = OS_ERROR_FLOATING_POINT;

            msr = PPCMfmsr();
            PPCMtmsr(msr | MSR_FP);
            if (OS_FPU_CONTEXT != NULL) {
                OSSaveFPUContext(OS_FPU_CONTEXT);
            }
            fpscr = PPCMffpscr();
            fpscr &= FPSCR_CLEAR_MASK;
            PPCMtfpscr(fpscr);
            PPCMtmsr(msr);

            if (OS_FPU_CONTEXT == context) {
                OSDisableScheduler();
                __OSErrorTable[OS_ERROR_FLOATING_POINT](exception, context, dsisr, dar);
                context->srr1 &= ~MSR_FP;
                OS_FPU_CONTEXT = NULL;
                context->fpscr &= FPSCR_CLEAR_MASK;
                OSEnableScheduler();
                __OSReschedule();
            } else {
                context->srr1 &= ~MSR_FP;
                OS_FPU_CONTEXT = NULL;
            }
            OSLoadContext(context);
        }

        if (__OSErrorTable[exception] != NULL) {
            OSDisableScheduler();
            __OSErrorTable[exception](exception, context, dsisr, dar);
            OSEnableScheduler();
            __OSReschedule();
            OSLoadContext(context);
        }

        if (exception == OS_EXCEPTION_DECREMENTER) {
            OSLoadContext(context);
        }

        OSReport("Unhandled Exception %d", exception);
    }

    OSReport("\n");
    OSDumpContext(context);
    OSReport("\nDSISR = 0x%08x                   DAR  = 0x%08x\n", dsisr, dar);
    OSReport("TB = 0x%016llx\n", now);

    switch (exception) {
    case OS_EXCEPTION_DSI:
        OSReport("\nInstruction at 0x%x (read from SRR0) attempted to access invalid address 0x%x (read from DAR)\n",
                 context->srr0, dar);
        break;
    case OS_EXCEPTION_ISI:
        OSReport("\nAttempted to fetch instruction from invalid address 0x%x (read from SRR0)\n", context->srr0);
        break;
    case OS_EXCEPTION_ALIGNMENT:
        OSReport("\nInstruction at 0x%x (read from SRR0) attempted to access unaligned address 0x%x (read from DAR)\n",
                 context->srr0, dar);
        break;
    case OS_EXCEPTION_PROGRAM:
        OSReport("\nProgram exception : Possible illegal instruction/operation at or around 0x%x (read from SRR0)\n",
                 context->srr0, dar);
        break;
    case OS_ERROR_PROTECTION:
        OSReport("\n");
        OSReport("AI DMA Address =   0x%04x%04x\n", DSP_REGS[24], DSP_REGS[25]);
        OSReport("ARAM DMA Address = 0x%04x%04x\n", DSP_REGS[16], DSP_REGS[17]);
        OSReport("DI DMA Address =   0x%08x\n", DI_REGS[5]);
        break;
    }

    OSReport("\nLast interrupt (%d): SRR0 = 0x%08x  TB = 0x%016llx\n", __OSLastInterrupt, __OSLastInterruptSrr0,
             __OSLastInterruptTime);
    PPCHalt();
}
