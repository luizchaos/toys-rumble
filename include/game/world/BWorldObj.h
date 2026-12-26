#ifndef GAME_WORLD_BWORLDOBJ_H
#define GAME_WORLD_BWORLDOBJ_H

#include <memory>
#include <set>

#include "game/core/ICalcDraw.h"
#include "game/script/CPpuRegister.h"
#include "nw4r/math.h"
#include "types.h"

class BWorld;
class CMiniMapMarker;
class CPpuEngine;
class IWorldObjStat;

// What goes over an object
typedef std::set<std::tr1::shared_ptr<IWorldObjStat> > ObjectStatList;

// Incomplete. Something that a world has.
class BWorldObj : public ICalc, public std::tr1::enable_shared_from_this<BWorldObj> {
public:
    // Each class has a bit, and TYPE is the one of the class
    enum Type {
        TYPE_CAMERA = 1 << 1,
        TYPE_STAGE_CAMERA = 1 << 3,
        TYPE_LIGHT_SET = 1 << 4,
        TYPE_MODEL = 1 << 5,
        TYPE_TOY = 1 << 6,
        TYPE_PLAYER_TOY = 1 << 7,
        TYPE_ITEM = 1 << 11,
        TYPE_WARP_ZONE = 1 << 12,
        TYPE_FACILITY = 1 << 13,
        TYPE_SIMPLE_GROUND = 1 << 14,
        TYPE_DIVIDED_GROUND = 1 << 15,
        TYPE_ATTACK = 1 << 16,
        TYPE_NULL = 1 << 17,
    };

    virtual ~BWorldObj();
    virtual void Calc();
    virtual void CalcMtx();
    virtual void SetPosition(const nw4r::math::VEC3& position);
    virtual void SetScale(const nw4r::math::VEC3& scale);
    virtual void SetRotation(float rotation);
    virtual nw4r::math::VEC3 GetSize();
    virtual nw4r::math::VEC3 GetPosition();
    virtual void SetVisible(bool isVisible);
    virtual CPpuEngine* GetEngine() const;
    virtual CMiniMapMarker* GetMapMarker() const;
    virtual void SetMapMarkerEnabled(bool isEnabled);
    virtual ObjectStatList* GetStats();
    virtual void OnEnterWorld();
    virtual void OnLeaveWorld(BWorld* world);
    virtual void UpdateVisibility();

    u32 GetType() const { return type_; }
    bool IsVisible() const { return flags_ & FLAG_VISIBLE; }
    const nw4r::math::VEC3& GetCurrentPosition() const { return position_; }
    u32 GetID() const { return id_; }
    void SwapRegister(CPpuRegister* other);
    void SetParent(std::tr1::shared_ptr<BWorldObj> parent);

protected:
    enum Flags {
        FLAG_VISIBLE = 1 << 0,
    };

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
