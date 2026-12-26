#ifndef GAME_WORLD_IGAMERESULT_H
#define GAME_WORLD_IGAMERESULT_H

#include <memory>

#include "game/world/IGameMap.h"

// The map with the toys that the players found in a stage
class IGameResult : public IGameMap {
public:
    virtual ~IGameResult() {}

    static std::tr1::shared_ptr<IGameResult> Create(const MapDesc& mapDesc, bool background);
};

#endif
