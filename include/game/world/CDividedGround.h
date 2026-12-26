#ifndef GAME_WORLD_CDIVIDEDGROUND_H
#define GAME_WORLD_CDIVIDEDGROUND_H

#include <memory>

#include "game/world/BModelObj.h"

class CPpuEngine;
class CPpuEnv;

// Incomplete. A ground in many parts, so that the game draws only the visible ones.
class CDividedGround : public BModelObj {
public:
    enum { TYPE = TYPE_DIVIDED_GROUND };

    virtual ~CDividedGround();

    bool LoadAttributes(const char* name, bool background); // What each place of the ground does
};

#endif
