#ifndef REVOLUTION_OS_OSALLOC_H
#define REVOLUTION_OS_OSALLOC_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern volatile int __OSCurrHeap;

void* OSAllocFromHeap(int heap, u32 size);
void OSFreeToHeap(int heap, void* block);

#define OSAlloc(size) OSAllocFromHeap(__OSCurrHeap, size)

#ifdef __cplusplus
}
#endif

#endif
