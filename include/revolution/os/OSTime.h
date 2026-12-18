#ifndef REVOLUTION_OS_OSTIME_H
#define REVOLUTION_OS_OSTIME_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef s64 OSTime;
typedef u32 OSTick;

OSTime OSGetTime(void);
OSTick OSGetTick(void);

#ifdef __cplusplus
}
#endif

#endif
