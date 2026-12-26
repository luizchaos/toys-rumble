#ifndef GAME_UI_IMSGBALLOON_H
#define GAME_UI_IMSGBALLOON_H

#include <memory>
#include <wchar.h>

#include "game/ui/IDlg.h"
#include "game/world/MapIndex.h"
#include "nw4r/math.h"

class BWorldObj;

// The balloons with what the characters say
class IMsgBalloon : public IDlg {
public:
    IMsgBalloon() {}
    virtual ~IMsgBalloon() {}
    virtual void Show(bool isShown) = 0;
    virtual void Add(const wchar_t* text, float z, float x) = 0;
    virtual void Register(BWorldObj* object, const wchar_t* text, float radius) = 0;
    virtual void RegisterWarpZone(BWorldObj* object, float radius, const StageID& stage) = 0;
    virtual bool IsShown(int index) = 0;
    virtual void SetOffset(BWorldObj* object, const nw4r::math::VEC3& offset) = 0;

    static std::tr1::shared_ptr<IMsgBalloon> Create(bool background);
};

#endif
