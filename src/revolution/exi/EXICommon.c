#include "revolution/exi.h"

static u32 SwapBytes(u32 value) {
    return (value >> 24 & 0x000000FF) | (value >> 8 & 0x0000FF00) | (value << 8 & 0x00FF0000) |
           (value << 24 & 0xFF000000);
}

BOOL EXIWriteReg(s32 chan, u32 dev, u32 command, void* reg, s32 size) {
    BOOL error = FALSE;
    u32 value;

    switch (size) {
        case 1:
            value = (u32)((*(u8*)reg & 0xFF) << 24);
            break;
        case 2:
            value = (u32)(((*(u16*)reg & 0xFF) << 24) | ((*(u16*)reg & 0xFF00) << 8));
            break;
        default:
            value = SwapBytes(*(u32*)reg);
            break;
    }

    error |= !EXILock(chan, dev, NULL);
    if (error) {
        return FALSE;
    }
    error |= !EXISelect(chan, dev, EXI_FREQ_16MHZ);
    if (error) {
        EXIUnlock(chan);
        return FALSE;
    }
    error |= !EXIImm(chan, &command, 4, EXI_WRITE, NULL);
    error |= !EXISync(chan);
    error |= !EXIImm(chan, &value, 4, EXI_WRITE, NULL);
    error |= !EXISync(chan);
    error |= !EXIDeselect(chan);
    error |= !EXIUnlock(chan);
    return !error;
}
