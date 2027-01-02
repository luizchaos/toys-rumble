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

// Something that a world has.
class BWorldObj : public ICalc, public std::tr1::enable_shared_from_this<BWorldObj> {
    friend class BWorld;

public:
    // Each class has a bit, and TYPE is the one of the class
    enum Type {
        TYPE_ANY = 1 << 0,
        TYPE_CAMERA = 1 << 1,
        TYPE_SHADOW_CAMERA = 1 << 2,
        TYPE_STAGE_CAMERA = 1 << 3,
        TYPE_LIGHT_SET = 1 << 4,
        TYPE_MODEL = 1 << 5,
        TYPE_TOY = 1 << 6,
        TYPE_PLAYER_TOY = 1 << 7,
        TYPE_ENEMY_TOY = 1 << 8,
        TYPE_BOSS_TOY = 1 << 9,
        TYPE_DROPPED_TOY = 1 << 10,
        TYPE_ITEM = 1 << 11,
        TYPE_WARP_ZONE = 1 << 12,
        TYPE_FACILITY = 1 << 13,
        TYPE_SIMPLE_GROUND = 1 << 14,
        TYPE_DIVIDED_GROUND = 1 << 15,
        TYPE_ATTACK = 1 << 16,
        TYPE_NULL = 1 << 17,
    };

    explicit BWorldObj(u32 type);
    virtual ~BWorldObj();
    virtual void Calc() {}
    virtual void CalcMtx() {}
    virtual void SetPosition(const nw4r::math::VEC3& position) { position_ = position; }
    virtual void SetScale(const nw4r::math::VEC3& scale) { scale_ = scale; }
    virtual void SetRotation(float rotation) { rotation_ = rotation; }
    virtual nw4r::math::VEC3 GetSize() { return nw4r::math::VEC3(0.0f, 0.0f, 0.0f); }
    virtual nw4r::math::VEC3 GetPosition() { return position_; }
    virtual void SetVisible(bool isVisible) {
        if (isVisible) {
            flags_ |= FLAG_VISIBLE;
        } else {
            flags_ &= ~FLAG_VISIBLE;
        }
    }
    virtual CPpuEngine* GetEngine() const { return NULL; }
    virtual CMiniMapMarker* GetMapMarker() const { return NULL; }
    virtual void SetMapMarkerEnabled(bool isEnabled) {}
    virtual ObjectStatList* GetStats() { return NULL; }
    virtual void OnEnterWorld() {}
    virtual void OnLeaveWorld(BWorld* world) {}
    virtual void UpdateVisibility() {}

    u32 GetType() const { return type_; }
    bool IsVisible() const { return GetFlags(FLAG_VISIBLE); }
    const nw4r::math::VEC3& GetCurrentPosition() const { return position_; }
    u32 GetID() const { return id_; }
    void SwapRegister(CPpuRegister* other);
    float GetRotation() const { return rotation_; }
    BWorld* GetWorld() const { return world_; }
    bool IsInWorld() const { return world_ != NULL; }
    // The register is a list of variables for the scripts
    NPpu::CValue GetRegister(u32 index);
    void SetRegister(u32 index, const NPpu::CValue& value);
    void SetParent(std::tr1::shared_ptr<BWorldObj> parent);
    BWorldObj* GetParent(); // NULL when it left the world
    void SetWaitsForScreens(bool waits) { SetFlag(FLAG_WAITS_FOR_SCREENS, waits); }
    bool WaitsForScreens() const { return HasFlag(FLAG_WAITS_FOR_SCREENS); }
    void SetStopsWithHits(bool stops) { SetFlag(FLAG_STOPS_WITH_HITS, stops); }
    bool StopsWithHits() const { return HasFlag(FLAG_STOPS_WITH_HITS); }
    void SetNeverPauses(bool neverPauses) { SetFlag(FLAG_NEVER_PAUSES, neverPauses); }
    bool NeverPauses() const { return HasFlag(FLAG_NEVER_PAUSES); }
    void Pause(); // Also hides it
    void Resume();

protected:
    enum Flags {
        FLAG_VISIBLE = 1 << 0,
        FLAG_WAITS_FOR_SCREENS = 1 << 1, // Stops when a screen of the game asks for it
        FLAG_STOPS_WITH_HITS = 1 << 2,
        FLAG_NEVER_PAUSES = 1 << 3,
        FLAG_PAUSED = 1 << 4,
        FLAG_VISIBLE_BEFORE_PAUSE = 1 << 5,
    };

    u32 GetFlags(u32 flags) const { return flags_ & flags; }
    bool HasFlag(u32 flag) const { return (flags_ & flag) != 0; }
    void SetFlag(u32 flag, bool isSet) {
        if (isSet) {
            flags_ |= flag;
        } else {
            flags_ &= ~flag;
        }
    }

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

// Empty when the object left the world
std::tr1::shared_ptr<BWorldObj> LockInWorld(std::tr1::weak_ptr<BWorldObj> object);

template <typename T, typename U> inline bool IsKindOf(const U* object) {
    return object != NULL && (object->GetType() & T::TYPE);
}
// Without RTTI. NULL when the object is of another class.
template <typename T, typename U> inline T* DynamicCast(U* object) {
    return IsKindOf<T>(object) ? static_cast<T*>(object) : NULL;
}
// The same for a shared object
template <typename T, typename U> inline bool IsKindOf(const std::tr1::shared_ptr<U>& object) {
    return object && (object->GetType() & T::TYPE);
}
template <typename T, typename U>
inline std::tr1::shared_ptr<T> DynamicCast(const std::tr1::shared_ptr<U>& object) {
    return IsKindOf<T>(object) ? std::tr1::static_pointer_cast<T>(object) : std::tr1::shared_ptr<T>();
}

#endif
