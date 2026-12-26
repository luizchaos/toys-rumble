#ifndef GAME_WORLD_BWORLDOBJ_H
#define GAME_WORLD_BWORLDOBJ_H

#include <memory>

#include "game/core/ICalcDraw.h"
#include "game/script/CPpuRegister.h"
#include "nw4r/math.h"
#include "types.h"

class BWorld;

// Incomplete. Something that a world has.
class BWorldObj : public ICalc, public std::tr1::enable_shared_from_this<BWorldObj> {
public:
    // Each class has a bit, and TYPE is the one of the class
    enum Type {
        TYPE_CAMERA = 1 << 1,
        TYPE_LIGHT_SET = 1 << 4,
        TYPE_MODEL = 1 << 5,
        TYPE_TOY = 1 << 6,
        TYPE_PLAYER_TOY = 1 << 7,
        TYPE_NULL = 1 << 17,
    };

    virtual ~BWorldObj();
    virtual void Calc();

    u32 GetType() const { return type_; }
    u32 GetID() const { return id_; }
    void SwapRegister(CPpuRegister* other);

protected:
    u32 flags_;
    u32 type_;
    BWorld* world_;
    u32 id_;
    std::tr1::weak_ptr<BWorldObj> parent_;
    CPpuRegister register_; // The variables of the scripts of the object
    float rotation_;
    nw4r::math::VEC3 position_;
    nw4r::math::VEC3 scale_;
};

template <typename T, typename U> inline bool IsKindOf(const U* object) {
    return object != NULL && (object->GetType() & T::TYPE);
}
// Without RTTI. NULL when the object is of another class.
template <typename T, typename U> inline T* DynamicCast(U* object) {
    return IsKindOf<T>(object) ? static_cast<T*>(object) : NULL;
}

#endif
