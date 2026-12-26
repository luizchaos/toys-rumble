#ifndef GAME_WORLD_MAPINDEX_H
#define GAME_WORLD_MAPINDEX_H

#include "types.h"

// The place of a map in the game
struct MapIndex {
    int mode : 8;
    int area : 8;
    int stage : 8;
    int map : 8;

    bool operator==(const MapIndex& other) const {
        return *reinterpret_cast<const unsigned int*>(this) == *reinterpret_cast<const unsigned int*>(&other);
    }
};

bool IsBattleRoyalMap(MapIndex index);
bool IsFirstBattleRoyalMap(MapIndex index);
bool IsLobbyMap(MapIndex index); // Where the players wait for a battle royal

// The same without the map
struct StageID {
    union {
        struct {
            int mode : 8;
            int area : 8;
            int stage : 8;
            int unused : 8;
        };
        u32 value;
    };
};

#endif
