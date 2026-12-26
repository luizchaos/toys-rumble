#ifndef GAME_UI_IWORLDOBJSTATDISPLAY_H
#define GAME_UI_IWORLDOBJSTATDISPLAY_H

#include <memory>

#include "game/core/ICalcDraw.h"

class BWorld;
class BWorldObj;

// Draws what the objects have over them
class IWorldObjStatDisplay : public ICalcDraw {
public:
    virtual ~IWorldObjStatDisplay() {}
    virtual void Add(BWorldObj* object) = 0;

    static std::tr1::shared_ptr<IWorldObjStatDisplay> Create(BWorld* world);
};

#endif
