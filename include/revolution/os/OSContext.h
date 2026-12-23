#ifndef REVOLUTION_OS_OSCONTEXT_H
#define REVOLUTION_OS_OSCONTEXT_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OSContext {
    u32 gpr[32];
    u32 cr;
    u32 lr;
    u32 ctr;
    u32 xer;
    f64 fpr[32];
    u32 fpscr_pad;
    u32 fpscr;
    u32 srr0;
    u32 srr1;
    u16 mode;
    u16 state;
    u32 gqr[8];
    u32 psf_pad;
    f64 psf[32];
} OSContext;

#define OS_CONTEXT_STATE_FPSAVED 0x1
#define OS_CONTEXT_STATE_EXC 0x2

void OSDumpContext(OSContext* context);
void OSSaveFPUContext(OSContext* context);
u32 OSSaveContext(OSContext* context);
void OSInitContext(OSContext* context, u32 pc, u32 newsp);
OSContext* OSGetCurrentContext(void);
u32 OSGetStackPointer(void);
u32 OSSwitchFiber(u32 pc, u32 newsp);
u32 OSSwitchFiberEx(u32 arg0, u32 arg1, u32 arg2, u32 arg3, u32 pc, u32 newsp);
void __OSContextInit(void);

#ifdef __cplusplus
}
#endif

#endif
