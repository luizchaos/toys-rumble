#ifndef GAME_UI_CPIIINFOWORLDOBJSTAT_H
#define GAME_UI_CPIIINFOWORLDOBJSTAT_H

#include <memory>

#include "game/ui/CLayout.h"
#include "game/ui/IWorldObjStat.h"
#include "types.h"

class CPiiPersonalData;

// The name and the points of a toy, over the place where a player took it
class CPiiInfoWorldObjStat : public IWorldObjStat {
public:
    CPiiInfoWorldObjStat();
    virtual ~CPiiInfoWorldObjStat();
    virtual void Update(BWorldObj* object);
    virtual void CalcView(const nw4r::math::MTX34& view, const nw4r::math::MTX44& projection);
    virtual bool IsVisible() const;
    virtual void Draw();
    virtual int GetType() const;

    void Load(std::tr1::shared_ptr<CPiiPersonalData> toy, bool background);
    void Load(std::tr1::shared_ptr<CPiiPersonalData> toy) { Load(toy, false); }

private:
    enum { TYPE = 107 };
    enum Flags {
        FLAG_HAS_POSITION = 1 << 0,
        FLAG_VISIBLE = 1 << 2,
    };

    u32 flags_;
    nw4r::math::VEC3 position_;
    CLayout layout_;
    CLayout::MotionPtr motion_;
};

#endif
