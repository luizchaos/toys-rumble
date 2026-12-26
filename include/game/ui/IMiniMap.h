#ifndef GAME_UI_IMINIMAP_H
#define GAME_UI_IMINIMAP_H

#include <memory>

#include "game/core/ICalcDraw.h"

class BWorld;
struct MapDesc;

// The small map of the stage
class IMiniMap : public ICalcDraw {
public:
    virtual ~IMiniMap() {}
    virtual void Show() = 0;
    virtual void Hide() = 0;

    static std::tr1::shared_ptr<IMiniMap> Create(MapDesc* mapDesc, BWorld* world, float scale, bool background);
};

#endif
