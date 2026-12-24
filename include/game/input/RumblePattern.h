#ifndef GAME_INPUT_RUMBLEPATTERN_H
#define GAME_INPUT_RUMBLEPATTERN_H

#include "game/input/Pad.h"

struct RumblePattern {
    int id;
    const RumbleStep* wiiSteps;
    const RumbleStep* gameCubeSteps;
};

#endif
