#ifndef REVOLUTION_OS_OSADDRESS_H
#define REVOLUTION_OS_OSADDRESS_H

#include "types.h"

#define OSPhysicalToCached(paddr) ((void*)((u32)(paddr) + 0x80000000))
#define OSCachedToPhysical(ptr) ((u32)((u8*)(ptr)-0x80000000))
#define OSRoundUp32B(x) (((u32)(x) + 31) & ~31)
#define OSRoundDown32B(x) ((u32)(x) & ~31)

#endif
