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

static inline void GXPosition3u8(u8 x, u8 y, u8 z) {
    GX_PUT8(x);
    GX_PUT8(y);
    GX_PUT8(z);
}

static inline void GXPosition3s8(s8 x, s8 y, s8 z) {
    GX_PUTS8(x);
    GX_PUTS8(y);
    GX_PUTS8(z);
}

static inline void GXPosition3u16(u16 x, u16 y, u16 z) {
    GX_PUT16(x);
    GX_PUT16(y);
    GX_PUT16(z);
}

static inline void GXPosition3s16(s16 x, s16 y, s16 z) {
    GX_PUTS16(x);
    GX_PUTS16(y);
    GX_PUTS16(z);
}

static inline void GXPosition2u8(u8 x, u8 y) {
    GX_PUT8(x);
    GX_PUT8(y);
}

static inline void GXPosition2s8(s8 x, s8 y) {
    GX_PUTS8(x);
    GX_PUTS8(y);
}

static inline void GXPosition2u16(u16 x, u16 y) {
    GX_PUT16(x);
    GX_PUT16(y);
}

static inline void GXPosition1x8(u8 index) {
    GX_PUT8(index);
}

static inline void GXPosition1x16(u16 index) {
    GX_PUT16(index);
}

static inline void GXNormal3u8(u8 x, u8 y, u8 z) {
    GX_PUT8(x);
    GX_PUT8(y);
    GX_PUT8(z);
}

static inline void GXNormal3u16(u16 x, u16 y, u16 z) {
    GX_PUT16(x);
    GX_PUT16(y);
    GX_PUT16(z);
}

static inline void GXNormal3f32(f32 x, f32 y, f32 z) {
    GX_PUTF(x);
    GX_PUTF(y);
    GX_PUTF(z);
}

static inline void GXNormal1x8(u8 index) {
    GX_PUT8(index);
}

static inline void GXNormal1x16(u16 index) {
    GX_PUT16(index);
}

static inline void GXColor3u8(u8 r, u8 g, u8 b) {
    GX_PUT8(r);
    GX_PUT8(g);
    GX_PUT8(b);
}

static inline void GXColor4u8(u8 r, u8 g, u8 b, u8 a) {
    GX_PUT8(r);
    GX_PUT8(g);
    GX_PUT8(b);
    GX_PUT8(a);
}

static inline void GXColor1x8(u8 index) {
    GX_PUT8(index);
}

static inline void GXColor1x16(u16 index) {
    GX_PUT16(index);
}

static inline void GXTexCoord2s8(s8 s, s8 t) {
    GX_PUTS8(s);
    GX_PUTS8(t);
}

static inline void GXTexCoord1u8(u8 s) {
    GX_PUT8(s);
}

static inline void GXTexCoord1s8(s8 s) {
    GX_PUTS8(s);
}

static inline void GXTexCoord1u16(u16 s) {
    GX_PUT16(s);
}

static inline void GXTexCoord1s16(s16 s) {
    GX_PUTS16(s);
}

static inline void GXTexCoord1f32(f32 s) {
    GX_PUTF(s);
}

static inline void GXTexCoord1x8(u8 index) {
    GX_PUT8(index);
}

static inline void GXTexCoord1x16(u16 index) {
    GX_PUT16(index);
}

static inline void GXColor1u32(u32 color) {
    GX_PUT32(color);
}

static inline void GXEnd(void) {}

#ifdef __cplusplus
}
#endif

#endif
