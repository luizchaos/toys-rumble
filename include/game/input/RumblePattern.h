#ifndef GAME_INPUT_RUMBLEPATTERN_H
#define GAME_INPUT_RUMBLEPATTERN_H

#include "game/input/Pad.h"

enum RumbleId {
    RUMBLE_SHORT,
    RUMBLE_LONG,
    RUMBLE_PULSE,
    RUMBLE_COUNT,
};

struct RumblePattern {
    int id;
    const RumbleStep* wiiSteps;
    const RumbleStep* gameCubeSteps;
};

extern const RumblePattern gRumblePatterns[RUMBLE_COUNT];

#endif
