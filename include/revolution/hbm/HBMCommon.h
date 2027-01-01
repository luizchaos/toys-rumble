#ifndef REVOLUTION_HBM_HBMCOMMON_H
#define REVOLUTION_HBM_HBMCOMMON_H

#include "revolution/mem.h"
#include "types.h"

// The memory of the menu: the one of the game, or a heap in the buffer that the game gives
extern "C" MEMAllocator* spAllocator;

void* HBMAllocMem(u32 size);
void HBMFreeMem(void* memory);

#endif
