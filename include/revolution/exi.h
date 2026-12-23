#ifndef REVOLUTION_EXI_H
#define REVOLUTION_EXI_H

#include "revolution/os/OSContext.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EXI_READ 0
#define EXI_WRITE 1

#define EXI_CHAN_0 0
#define EXI_CHAN_1 1
#define EXI_CHAN_2 2
#define EXI_MAX_CHAN 3

#define EXI_DEV_RTC 1

#define EXI_FREQ_1MHZ 0
#define EXI_FREQ_8MHZ 3
#define EXI_FREQ_16MHZ 4

typedef void (*EXICallback)(s32 chan, OSContext* context);

void EXIInit(void);
u32 EXIClearInterrupts(s32 chan, BOOL exi, BOOL tc, BOOL ext);
EXICallback EXISetExiCallback(s32 chan, EXICallback callback);
BOOL EXIImm(s32 chan, void* buffer, s32 length, u32 type, EXICallback callback);
BOOL EXIImmEx(s32 chan, void* buffer, s32 length, u32 type);
BOOL EXIDma(s32 chan, void* buffer, s32 length, u32 type, EXICallback callback);
BOOL EXISync(s32 chan);
BOOL EXISelect(s32 chan, u32 dev, u32 freq);
BOOL EXIDeselect(s32 chan);
BOOL EXILock(s32 chan, u32 dev, EXICallback callback);
BOOL EXIUnlock(s32 chan);
void EXIProbeReset(void);
BOOL EXIProbe(s32 chan);
BOOL EXIAttach(s32 chan, EXICallback callback);
BOOL EXIDetach(s32 chan);
s32 EXIGetID(s32 chan, u32 dev, u32* id);
BOOL EXIWriteReg(s32 chan, u32 dev, u32 command, void* reg, s32 size);

void __OSEnableBarnacle(s32 chan, u32 dev);

#ifdef __cplusplus
}
#endif

#endif
