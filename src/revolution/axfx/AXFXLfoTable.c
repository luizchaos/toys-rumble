#include "revolution/axfx/AXFXInternal.h"

// Half a period of a sine, with 24 bits of fraction. Extracted from the DOL.
static s32 __SinTableFixedPoint[] = {
#include "assets/revolution/axfx/__SinTableFixedPoint.typed.inc"
};

s32* __AXFXGetLfoSinTable(void) {
    return __SinTableFixedPoint;
}
