#ifndef REVOLUTION_WENC_H
#define REVOLUTION_WENC_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// Continue from the state left by the previous block
#define WENC_FLAG_CONTINUE 1

typedef struct WENCState {
    s32 predictor;
    s32 step;
    s32 delta;
    s32 remainder;
    s32 halfStep;
    s32 quarterStep;
    u8 reserved[8];
} WENCState;

s32 WENCGetEncodeData(WENCState* state, u32 flags, const s16* pcm, s32 sampleCount, u8* adpcm);

#ifdef __cplusplus
}
#endif

#endif
