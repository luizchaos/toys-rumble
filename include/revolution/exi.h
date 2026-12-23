#ifndef REVOLUTION_EXI_H
#define REVOLUTION_EXI_H

#include "revolution/os/OSContext.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EXI_READ 0
#define EXI_WRITE 1

#define EXI_CHAN_0 0
#define EXI_DEV_RTC 1
#define EXI_FREQ_8MHZ 3

typedef void (*EXICallback)(s32 chan, OSContext* context);

EXICallback EXISetExiCallback(s32 chan, EXICallback callback);
BOOL EXIImm(s32 chan, void* buffer, s32 length, u32 type, EXICallback callback);
BOOL EXIImmEx(s32 chan, void* buffer, s32 length, u32 type);
BOOL EXIDma(s32 chan, void* buffer, s32 length, u32 type, EXICallback callback);
BOOL EXISync(s32 chan);
BOOL EXISelect(s32 chan, u32 dev, u32 freq);
BOOL EXIDeselect(s32 chan);
BOOL EXILock(s32 chan, u32 dev, EXICallback callback);
BOOL EXIUnlock(s32 chan);

#ifdef __cplusplus
}
#endif

#endif
