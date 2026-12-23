#ifndef REVOLUTION_VI_I2C_H
#define REVOLUTION_VI_I2C_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

void WaitMicroTime(s32 usec);
BOOL __VISendI2CData(u8 address, u8* data, s32 size);

#ifdef __cplusplus
}
#endif

#endif
