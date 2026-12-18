#ifndef REVOLUTION_OS_OSERROR_H
#define REVOLUTION_OS_OSERROR_H

#include "revolution/os/OSContext.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef u16 OSError;
typedef void (*OSErrorHandler)(OSError error, OSContext* context, ...);

#define OS_ERROR_MACHINE_CHECK 1

OSErrorHandler OSSetErrorHandler(OSError error, OSErrorHandler handler);

#ifdef __cplusplus
}
#endif

#endif
