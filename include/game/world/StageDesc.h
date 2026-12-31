#ifndef GAME_WORLD_STAGEDESC_H
#define GAME_WORLD_STAGEDESC_H

#include <memory>
#include <vector>

#include "game/script/CPpuRegister.h"
#include "game/world/MapDesc.h"
#include "game/world/MapIndex.h"

// What the scripts say about a stage
struct StageDesc {
    void Init(MapIndex newIndex);

    MapIndex index; // Without the map
    CPpuRegister params;
    std::vector<std::tr1::shared_ptr<MapDesc> > maps;
};

struct StageArea {
    int id;
    const char* name;
    int message; // The name for the player
};

struct StageRank {
    const char* name;
    int message;
};

extern const int gModeMessages[]; // The names of the modes
extern const StageRank gStageRanks[];
extern const StageArea gStageAreas[];

#endif
