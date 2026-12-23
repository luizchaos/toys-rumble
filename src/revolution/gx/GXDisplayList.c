#include "revolution/gx/GXInternal.h"

void GXCallDisplayList(const void* list, u32 size) {
    if (gx->dirtyState) {
        __GXSetDirtyState();
    }
    if (GX_NEEDS_FLUSH()) {
        __GXSendFlushPrim();
    }
    GX_PUT8(FIFO_CMD_CALL_LIST);
    GX_PUT32(list);
    GX_PUT32(size);
}
