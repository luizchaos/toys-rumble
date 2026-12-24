#ifndef REVOLUTION_GX_GXVERTEX_H
#define REVOLUTION_GX_GXVERTEX_H

#include "revolution/gx/GXFifoPort.h"

#ifdef __cplusplus
extern "C" {
#endif

// The values of the vertices, to use after GXBegin in the order of the vertex description

static inline void GXPosition3f32(f32 x, f32 y, f32 z) {
    GX_PUTF(x);
    GX_PUTF(y);
    GX_PUTF(z);
}

static inline void GXColor1u32(u32 color) {
    GX_PUT32(color);
}

static inline void GXEnd(void) {}

#ifdef __cplusplus
}
#endif

#endif
