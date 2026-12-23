#include "revolution/axfx/AXFXInternal.h"

// Weights of four samples in a row, for each of 128 positions between two of them. Extracted from the DOL.
static f32 __SrcTab12khz[] = {
#include "assets/revolution/axfx/__SrcTab12khz.typed.inc"
};

f32* __AXFXGetSrcCoef(u32 index) {
    return &__SrcTab12khz[index * 4];
}
