#ifndef GAME_WORLD_BWORLDOBJ_H
#define GAME_WORLD_BWORLDOBJ_H

#include <memory>

#include "game/core/ICalcDraw.h"
#include "types.h"

// Incomplete. Something that a world has.
class BWorldObj : public ICalc, public std::tr1::enable_shared_from_this<BWorldObj> {
public:
    // Each class has a bit, and TYPE is the one of the class
    enum Type {
        TYPE_CAMERA = 1 << 1,
        TYPE_LIGHT_SET = 1 << 4,
    };

    virtual ~BWorldObj();

    u32 GetType() const { return type_; }

protected:
    u32 flags_;
    u32 type_;
};

template <typename T, typename U> inline bool IsKindOf(const U* object) {
    return object != NULL && (object->GetType() & T::TYPE);
}
// Without RTTI. NULL when the object is of another class.
template <typename T, typename U> inline T* DynamicCast(U* object) {
    return IsKindOf<T>(object) ? static_cast<T*>(object) : NULL;
}

#endif
