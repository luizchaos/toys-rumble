#ifndef REVOLUTION_GX_GXVERTEX_H
#define REVOLUTION_GX_GXVERTEX_H

#include "revolution/gx/GXFifoPort.h"

#ifdef __cplusplus
extern "C" {
#endif

// The values of the vertices, to use after GXBegin in the order of the vertex description

static inline void GXPosition2f32(f32 x, f32 y) {
    GX_PUTF(x);
    GX_PUTF(y);
}

static inline void GXPosition3f32(f32 x, f32 y, f32 z) {
    GX_PUTF(x);
    GX_PUTF(y);
    GX_PUTF(z);
}

static inline void GXPosition2s16(s16 x, s16 y) {
    GX_PUTS16(x);
    GX_PUTS16(y);
}

static inline void GXTexCoord2u8(u8 s, u8 t) {
    GX_PUT8(s);
    GX_PUT8(t);
}

static inline void GXTexCoord2f32(f32 s, f32 t) {
    GX_PUTF(s);
    GX_PUTF(t);
}

static inline void GXTexCoord2u16(u16 s, u16 t) {
    GX_PUT16(s);
    GX_PUT16(t);
}

static inline void GXTexCoord2s16(s16 s, s16 t) {
    GX_PUTS16(s);
    GX_PUTS16(t);
}

static inline void GXColor1u32(u32 color) {
    GX_PUT32(color);
}

static inline void GXEnd(void) {}

#ifdef __cplusplus
}
#endif

#endif
