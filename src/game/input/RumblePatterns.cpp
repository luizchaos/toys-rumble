#include "game/input/RumblePattern.h"

#pragma section sconst_type ".sdata"

extern const RumbleStep gShortRumbleWii[] = {{50}};
extern const RumbleStep gShortRumbleGameCube[] = {{50}};
extern const RumbleStep gLongRumbleWii[] = {{100}};
extern const RumbleStep gLongRumbleGameCube[] = {{100}};
extern const RumbleStep gPulseRumbleWii[] = {{50}};
extern const RumbleStep gPulseRumbleGameCube[] = {{50}};

extern const RumblePattern gRumblePatterns[RUMBLE_COUNT] = {
    {RUMBLE_SHORT, gShortRumbleWii, gShortRumbleGameCube},
    {RUMBLE_LONG, gLongRumbleWii, gLongRumbleGameCube},
    {RUMBLE_PULSE, gPulseRumbleWii, gPulseRumbleGameCube},
};
