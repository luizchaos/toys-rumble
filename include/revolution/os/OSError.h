#ifndef REVOLUTION_OS_OSERROR_H
#define REVOLUTION_OS_OSERROR_H

#include "revolution/os/OSContext.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef u16 OSError;
typedef void (*OSErrorHandler)(OSError error, OSContext* context, ...);

#define OS_ERROR_MACHINE_CHECK 1
#define OS_ERROR_PROTECTION 15
#define OS_ERROR_FLOATING_POINT 16
#define OS_ERROR_MAX 17

extern OSErrorHandler __OSErrorTable[OS_ERROR_MAX];
extern u32 __OSFpscrEnableBits;

void OSReport(const char* msg, ...);
void OSPanic(const char* file, int line, const char* msg, ...);
void __OSUnhandledException(u8 exception, OSContext* context, u32 dsisr, u32 dar);

OSErrorHandler OSSetErrorHandler(OSError error, OSErrorHandler handler);

#ifdef __cplusplus
}
#endif

#endif
