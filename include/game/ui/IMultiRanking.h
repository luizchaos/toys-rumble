#ifndef GAME_UI_IMULTIRANKING_H
#define GAME_UI_IMULTIRANKING_H

#include <memory>

#include "game/world/IGameMap.h"

// The order of the players at the end of a stage with several of them
class IMultiRanking : public IGameMap {
public:
    static std::tr1::shared_ptr<IMultiRanking> Create(const MapDesc& mapDesc, bool background);
};

#endif
