#ifndef GAME_GRAPHICS_EFFECTGROUPID_H
#define GAME_GRAPHICS_EFFECTGROUPID_H

#include "types.h"

// The groups of the library of particles. Each world has its own.
static const u32 NO_EFFECT_GROUP = 0xFFFFFFFF;

u32 AllocEffectGroupID(); // NO_EFFECT_GROUP when there are no more
void FreeEffectGroupID(u32 id);

#endif
