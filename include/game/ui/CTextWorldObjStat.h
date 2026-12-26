#ifndef GAME_UI_CTEXTWORLDOBJSTAT_H
#define GAME_UI_CTEXTWORLDOBJSTAT_H

#include <memory>

#include "game/ui/CLayout.h"
#include "game/ui/IWorldObjStat.h"
#include "nw4r/math.h"
#include "types.h"

// A text that goes up from an object, like the money that the player gets.
class CTextWorldObjStat : public IWorldObjStat {
public:
    enum Kind {
        KIND_MONEY,
        KIND_STAT,
        KIND_TICKET,
        KIND_TIME,
        KIND_COUNT,
    };

    CTextWorldObjStat();
    virtual ~CTextWorldObjStat();
    virtual void Update(BWorldObj* object);
    virtual void CalcView(const nw4r::math::MTX34& view, const nw4r::math::MTX44& projection);
    virtual bool IsVisible() const;
    virtual void Draw();
    virtual int GetType() const;

    void Load(int kind, const wchar_t* text, bool background);

private:
    enum Flags {
        FLAG_HAS_POSITION = 1 << 0,
        FLAG_VISIBLE = 1 << 2,
    };

    enum { FIRST_TYPE = 6 }; // The type of an IWorldObjStat with the first kind

    u32 flags_;
    u32 type_;
    nw4r::math::VEC3 position_;
    CLayout layout_;
    CLayout::MotionPtr motion_;
};

#endif
