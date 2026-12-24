#include "game/core/Random.h"

#include "revolution/os/OSTime.h"
#include <stdlib.h>

// rand() gives 15 bits
#define RAND_BITS 15

namespace Random {

void Init() {
    srand(OSGetTime());
}

void Quit() {}

int GetInt(int min, int max) {
    u32 count = max - min + 1;
    if (count == 0) {
        // The range has every 32-bit value
        return GetBits();
    }

    u32 value;
    if (count <= (1 << RAND_BITS) - 1) {
        value = rand();
    } else if (count <= (1 << 2 * RAND_BITS) - 1) {
        value = (rand() << RAND_BITS) + rand();
    } else {
        value = GetBits();
    }
    return min + value % count;
}

u32 GetBits() {
    return (rand() << 2 * RAND_BITS) + (rand() << RAND_BITS) + rand();
}

// From 0 up to 1, not included: random bits in the fraction of a number between 1 and 2
static inline float GetFraction() {
    union {
        u32 bits;
        float value;
    } number;

    number.bits = (((rand() << RAND_BITS) + rand()) & 0x7FFFFF) | 0x3F800000;
    return number.value - 1.0f;
}

float GetFloat(float min, float max) {
    return min + (max - min) * GetFraction();
}

bool GetChance(float chance) {
    return GetFraction() < chance;
}

} // namespace Random
