#ifndef GAME_WORLD_BWORLD_H
#define GAME_WORLD_BWORLD_H

#include <memory>
#include <vector>

#include "game/graphics/CEffect.h"
#include "nw4r/g3d.h"
#include "nw4r/math.h"

class BWorldCamera;
class BWorldObj;
class CShadowCamera;

// Incomplete. It has the objects, the cameras and the lights of a scene.
class BWorld : public ICalcDraw, public std::tr1::enable_shared_from_this<BWorld> {
public:
    enum Flags {
        FLAG_CALC_DISABLED = 1 << 1,
    };

    virtual ~BWorld();
    virtual void Calc();
    virtual void CalcMtx();
    virtual void CalcView();
    virtual void Draw();

    // Gives an ID to the object. False when the world has no space for it.
    bool Add(std::tr1::shared_ptr<BWorldObj> object);
    bool AddGround(std::tr1::shared_ptr<BWorldObj> ground);
    std::vector<BWorldObj*> GetObjects(u32 type);
    BWorldObj* GetGround() { return ground_.lock().get(); }
    BWorldCamera* GetCamera(int index);
    BWorldCamera* GetCurrentCamera();

    // They return NULL when there is no space for more effects
    CEffect* AddEffect(const CEffect::Param& param, const nw4r::math::VEC3& position, float angle);
    CEffect* AddEffect(const CEffect::Param& param, BWorldObj* object);
    CEffect* AddEffect(const CEffect::Param& param, BWorldObj* object, float angle);
    CEffect* AddEffectWithObjectAngle(const CEffect::Param& param, BWorldObj* object, float angle);
    CEffect* AddEffect(const CEffect::Param& param, BWorldObj* object, BWorldObj* target);
    nw4r::g3d::ScnRoot* GetScene() const { return scene_.get(); }
    CShadowCamera* GetShadowCamera();

    void FinishEffects(BOOL now);

    void SetCalcEnabled(bool isEnabled);
    bool IsCalcEnabled() const { return !(flags_ & FLAG_CALC_DISABLED); }

private:
    u32 flags_;
    u8 unk10[0xC];
    std::tr1::shared_ptr<nw4r::g3d::ScnRoot> scene_;
    u8 unk24[0x2C];
    std::tr1::weak_ptr<BWorldObj> ground_;
};

#endif
