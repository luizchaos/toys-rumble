#ifndef GAME_WORLD_MAPINDEX_H
#define GAME_WORLD_MAPINDEX_H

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

#endif
