#ifndef GAME_CORE_MEMORY_H
#define GAME_CORE_MEMORY_H

#include "revolution/mem.h"

// The two heaps of the game, one for each memory of the console
namespace Memory {

#define MEMORY_ALIGNMENT 32

void Init() throw();

// Uses MEM1, then MEM2 when it is full
void* Alloc(u32 size, int alignment = MEMORY_ALIGNMENT) throw();
void Free(void* memory) throw();

void* AllocFromMEM1(u32 size, int alignment = MEMORY_ALIGNMENT) throw();
void* TryAllocFromMEM1(u32 size, int alignment = MEMORY_ALIGNMENT) throw();
void* AllocFromMEM2(u32 size, int alignment = MEMORY_ALIGNMENT) throw();
void* TryAllocFromMEM2(u32 size, int alignment = MEMORY_ALIGNMENT) throw();

} // namespace Memory

// Alloc and Free for the libraries that receive an allocator
MEMAllocator* GetGameAllocator();

#endif
