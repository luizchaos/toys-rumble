#ifndef GAME_WORLD_MAPDESC_H
#define GAME_WORLD_MAPDESC_H

#include "game/script/CPpuRegister.h"
#include "game/script/CValueTable.h"
#include "game/world/MapIndex.h"

// What the scripts say about a map
struct MapDesc {
    MapIndex index;
    CPpuRegister params;
    CValueTable enemies; // One group in each row
};

#endif
