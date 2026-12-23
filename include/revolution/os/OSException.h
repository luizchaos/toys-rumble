#ifndef REVOLUTION_OS_OSEXCEPTION_H
#define REVOLUTION_OS_OSEXCEPTION_H

#include "revolution/os/OSContext.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef u8 __OSException;
typedef void (*__OSExceptionHandler)(__OSException exception, OSContext* context);

#define OS_EXCEPTION_DSI 2
#define OS_EXCEPTION_ISI 3
#define OS_EXCEPTION_EXTERNAL_INTERRUPT 4
#define OS_EXCEPTION_ALIGNMENT 5
#define OS_EXCEPTION_PROGRAM 6
#define OS_EXCEPTION_DECREMENTER 8

__OSExceptionHandler __OSSetExceptionHandler(__OSException exception, __OSExceptionHandler handler);
__OSExceptionHandler __OSGetExceptionHandler(__OSException exception);
void OSLoadContext(OSContext* context);
void OSClearContext(OSContext* context);
void OSSetCurrentContext(OSContext* context);

#ifdef __cplusplus
}
#endif

#endif
