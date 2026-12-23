#ifndef REVOLUTION_AXFX_AXFXINTERNAL_H
#define REVOLUTION_AXFX_AXFXINTERNAL_H

#include "revolution/axfx.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SAMPLES_PER_FRAME 96
#define SAMPLE_RATE 32000
#define SAMPLES_PER_MSEC 32.0f

extern AXFXAllocHook __AXFXAlloc;
extern AXFXFreeHook __AXFXFree;

s32* __AXFXGetLfoSinTable(void);
f32* __AXFXGetSrcCoef(u32 index);

#ifdef __cplusplus
}
#endif

#endif
