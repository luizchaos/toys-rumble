#ifndef REVOLUTION_NDEV_H
#define REVOLUTION_NDEV_H

#include "revolution/os/OSInterrupt.h"

// The communication of the development hardware (NDEV) with the computer, by the channel 2 of the EXI

#ifdef __cplusplus
extern "C" {
#endif

// `*hasInput` becomes 1 when the computer sends something. `callback` runs in its interrupt.
void NdevInit(u8** hasInput, __OSInterruptHandler callback);
void NdevInitInterrupts(void);
void NdevOpen(void);
void NdevClose(void);

// How many bytes the computer sent
u32 NdevQuery(void);

// These give FALSE always
BOOL NdevRead(void* data, u32 size);
BOOL NdevWrite(const void* data, u32 size);

// The registers and the memory of the device. These give FALSE when there is an error.
void NdevExiInit(void);
BOOL NdevExiReadRegister(u32 command, void* data, s32 size);
BOOL NdevExiWriteRegister(u32 command, const void* data, s32 size);
BOOL NdevExiReadMemory(u32 command, void* data, s32 size);
BOOL NdevExiWriteMemory(u32 command, const void* data, s32 size);

#ifdef __cplusplus
}
#endif

#endif
