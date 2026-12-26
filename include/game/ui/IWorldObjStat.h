#ifndef GAME_UI_IWORLDOBJSTAT_H
#define GAME_UI_IWORLDOBJSTAT_H

#include "nw4r/math.h"

class BWorldObj;

// Something that goes over an object, like its health
class IWorldObjStat {
public:
    virtual ~IWorldObjStat() {}
    virtual void Update(BWorldObj* object) = 0;
    virtual void CalcView(const nw4r::math::MTX34& view, const nw4r::math::MTX44& projection) = 0;
    virtual bool IsVisible() const = 0;
    virtual void Draw() = 0;
    virtual int GetType() const = 0;
};

#endif
