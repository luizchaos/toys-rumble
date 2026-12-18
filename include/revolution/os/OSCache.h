#ifndef REVOLUTION_OS_OSCACHE_H
#define REVOLUTION_OS_OSCACHE_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

void DCFlushRangeNoSync(void* addr, u32 nBytes);
void ICInvalidateRange(void* addr, u32 nBytes);

#ifdef __cplusplus
}
#endif

#endif
