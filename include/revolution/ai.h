#ifndef REVOLUTION_AI_H
#define REVOLUTION_AI_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define AI_SAMPLERATE_48KHZ 1
#define AI_SAMPLERATE_32KHZ 0

typedef void (*AIDCallback)(void);

AIDCallback AIRegisterDMACallback(AIDCallback callback);
void AIInitDMA(u32 addr, u32 length);
void AIStartDMA(void);
u32 AIGetDMABytesLeft(void);
u32 AIGetDMAStartAddr(void);
u32 AIGetDMALength(void);
BOOL AICheckInit(void);
void AIInit(u8* stack);

#ifdef __cplusplus
}
#endif

#endif
