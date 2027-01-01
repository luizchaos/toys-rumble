#ifndef REVOLUTION_GX_GXFIFOPORT_H
#define REVOLUTION_GX_GXFIFOPORT_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// The write gather pipe: everything stored here goes to the graphics FIFO.

typedef union GXFifoPort {
    u8 b;
    u16 h;
    s16 s;
    u32 w;
    f32 f;
} GXFifoPort;

#define GX_FIFO_ADDRESS 0xCC008000

extern volatile GXFifoPort __GXFifoPort : GX_FIFO_ADDRESS;

#define GX_PUT8(value) (__GXFifoPort.b = (u8)(value))
#define GX_PUTS8(value) (__GXFifoPort.b = (s8)(value))
#define GX_PUT16(value) (__GXFifoPort.h = (u16)(value))
#define GX_PUTS16(value) (__GXFifoPort.s = (s16)(value))
#define GX_PUT32(value) (__GXFifoPort.w = (u32)(value))
#define GX_PUTF(value) (__GXFifoPort.f = (f32)(value))

#ifdef __cplusplus
}
#endif

#endif
