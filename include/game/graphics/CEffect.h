#ifndef GAME_GRAPHICS_CEFFECT_H
#define GAME_GRAPHICS_CEFFECT_H

#include <memory>

#include "game/core/ICalcDraw.h"
#include "game/graphics/EffectInfo.h"
#include "nw4r/ef.h"
#include "nw4r/math.h"
#include "types.h"

class BWorld;
class BWorldObj;

// Particles in a world
class CEffect : public ICalc, public std::tr1::enable_shared_from_this<CEffect> {
public:
    // How the parameters change the effect
    enum Shape {
        SHAPE_NORMAL,
        SHAPE_LINE,
        SHAPE_CIRCLE,
        SHAPE_LONG_FAN,
        SHAPE_SHOT,
        SHAPE_FAN,
        SHAPE_SCALED,
    };

    CEffect();
    virtual ~CEffect();
    virtual void Calc();
    virtual void CalcMtx();

    bool Create(BWorld* world, const EffectParam& param);
    bool Create(BWorld* world, const EffectParam& param, const nw4r::math::VEC3& position, float angle);
    // The effect follows the object. With `target`, it goes from one to the other.
    bool Create(BWorld* world, const EffectParam& param, BWorldObj* object);
    bool Create(BWorld* world, const EffectParam& param, BWorldObj* object, float angle);
    bool CreateWithObjectAngle(BWorld* world, const EffectParam& param, BWorldObj* object, float angle);
    bool Create(BWorld* world, const EffectParam& param, BWorldObj* object, BWorldObj* target);

    // Without new particles. The old ones also go away when `now` is true.
    void Finish(BOOL now);
    u32 GetID() const { return id_; }
    void SetID(u32 id) { id_ = id; }
    bool IsFinished() const { return (flags_ & FLAG_FINISHED) || param_.info == NULL; }
    bool IsEndless() const { return flags_ & FLAG_ENDLESS; }

private:
    void SetAngle(float angle) {
        float sin;
        float cos;
        nw4r::math::SinCosDeg(&sin, &cos, angle);
        mtx_ = nw4r::math::MTX34(cos, 0.0f, sin, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, -sin, 0.0f, cos, 0.0f);
    }

    enum Flags {
        FLAG_FINISHED = 1 << 0,
        FLAG_HAS_MTX = 1 << 1,
        FLAG_USES_OBJECT_ANGLE = 1 << 2,
        FLAG_HAS_OBJECT = 1 << 3,
        FLAG_HAS_TARGET = 1 << 4,
        FLAG_ENDLESS = 1 << 5,
    };

    u32 flags_;
    BWorld* world_;
    u32 id_; // In the world
    EffectParam param_;
    nw4r::ef::Handle<nw4r::ef::Effect> effect_;
    nw4r::math::MTX34 mtx_;
    nw4r::math::VEC3 position_;
    std::tr1::weak_ptr<BWorldObj> object_;
    nw4r::math::VEC3 targetPosition_;
    std::tr1::weak_ptr<BWorldObj> target_;
};

// Creates the memory of the library of particles. The counts are the largest ones at the same time.
void InitEffects(u32 effectCount, u16 emitterCount, u16 particleManagerCount, u32 particleCount, u32 groupCount);
void QuitEffects();

#endif
