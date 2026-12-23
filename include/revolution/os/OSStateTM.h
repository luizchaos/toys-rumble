#ifndef REVOLUTION_OS_OSSTATETM_H
#define REVOLUTION_OS_OSSTATETM_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*OSStateCallback)(void);

OSStateCallback OSSetResetCallback(OSStateCallback callback);
OSStateCallback OSSetPowerCallback(OSStateCallback callback);
BOOL __OSInitSTM(void);
void __OSShutdownToSBY(void);
void __OSHotReset(void);
s32 __OSSetVIForceDimming(BOOL enable, u32 luma, u32 chroma);
s32 __OSUnRegisterStateEvent(void);

#ifdef __cplusplus
}
#endif

#endif
