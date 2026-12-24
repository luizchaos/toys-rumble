#ifndef GAME_CORE_RANDOM_H
#define GAME_CORE_RANDOM_H

#include "types.h"

namespace Random {

void Init();
void Quit();

// Both ends are included
int GetInt(int min, int max);
u32 GetBits();

float GetFloat(float min, float max);
bool GetChance(float chance);

} // namespace Random

#endif
