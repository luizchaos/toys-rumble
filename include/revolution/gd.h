#ifndef REVOLUTION_GD_H
#define REVOLUTION_GD_H

#include "revolution/gx.h"
#include "types.h"

// Writes display lists by the CPU, without the hardware

#ifdef __cplusplus
extern "C" {
#endif

typedef struct GDLObj {
    u8* start;
    u32 length;
    u8* ptr;
    u8* top;
} GDLObj;

extern GDLObj* __GDCurrentDL;

void GDInitGDLObj(GDLObj* list, void* start, u32 length);
void GDFlushCurrToMem(void);
void GDPadCurr32(void); // Up to a whole cache line
void GDOverflowed(void);

static inline void GDSetCurrent(GDLObj* list) {
    __GDCurrentDL = list;
}

static inline void GDSetCurrOffset(u32 offset) {
    __GDCurrentDL->ptr = __GDCurrentDL->start + offset;
}

static inline void GDOverflowCheck(u32 size) {
    if (__GDCurrentDL->ptr + size > __GDCurrentDL->top) {
        GDOverflowed();
    }
}

static inline void __GDWrite(u8 data) {
    *__GDCurrentDL->ptr++ = data;
}

static inline void GDWrite_u8(u8 data) {
    GDOverflowCheck(1);
    __GDWrite(data);
}

static inline void GDWrite_u16(u16 data) {
    GDOverflowCheck(2);
    __GDWrite((u8)(data >> 8));
    __GDWrite((u8)(data & 0xFF));
}

static inline void GDWrite_u32(u32 data) {
    GDOverflowCheck(4);
    __GDWrite((u8)((data >> 24) & 0xFF));
    __GDWrite((u8)((data >> 16) & 0xFF));
    __GDWrite((u8)((data >> 8) & 0xFF));
    __GDWrite((u8)((data >> 0) & 0xFF));
}

static inline void GDWrite_f32(f32 data) {
    union {
        f32 f;
        u32 u;
    } value;

    value.f = data;
    GDWrite_u32(value.u);
}

#define GD_LOAD_BP_REG 0x61

// A register of the blitting processor: its number is in the highest byte
static inline void GDWriteBPCmd(u32 value) {
    GDWrite_u8(GD_LOAD_BP_REG);
    GDWrite_u32(value);
}

inline void GDBegin(GXPrimitive type, GXVtxFmt format, u16 vertexCount) {
    GDWrite_u8(format | type);
    GDWrite_u16(vertexCount);
}

inline void GDPosition3f32(f32 x, f32 y, f32 z) {
    GDWrite_f32(x);
    GDWrite_f32(y);
    GDWrite_f32(z);
}

inline void GDColor1u32(u32 color) {
    GDWrite_u32(color);
}

inline void GDTexCoord2u16(u16 s, u16 t) {
    GDWrite_u16(s);
    GDWrite_u16(t);
}

inline void GDEnd(void) {}

void GDSetTexLookupMode(GXTexMapID map, GXTexWrapMode wrapS, GXTexWrapMode wrapT, GXTexFilter minFilter,
                        GXTexFilter magFilter, f32 minLod, f32 maxLod, f32 lodBias, GXBool biasClamp, GXBool edgeLod,
                        GXAnisotropy maxAnisotropy);
void GDSetTexImgAttr(GXTexMapID map, u16 width, u16 height, GXTexFmt format);
void GDSetTexImgPtr(GXTexMapID map, void* image);
void GDSetTexCached(GXTexMapID map, u32 tmemEven, GXTexCacheSize sizeEven, u32 tmemOdd, GXTexCacheSize sizeOdd);
void GDSetTexCoordScale(GXTexCoordID coord, u16 scaleS, u16 scaleT);

#ifdef __cplusplus
}
#endif

#endif
