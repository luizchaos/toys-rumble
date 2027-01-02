#ifndef NW4R_EF_EFFECT_H
#define NW4R_EF_EFFECT_H

#include "nw4r/ef_draw.h"
#include "nw4r/ef_emitform.h"
#include "nw4r/ef_res.h"

// An effect has emitters, each emitter has groups of particles (one for each resource and way to inherit the matrix),
// and each group has particles.

namespace nw4r {
namespace ef {

class Effect;
class EffectSystem;
class Emitter;
class Particle;

// What a new emitter takes from the particle that created it, as percentages
struct EmitterInheritSetting {
    enum Flag {
        FOLLOW_DIRECTION = 1 << 0,
        INHERIT_ROTATION = 1 << 1,
    };

    enum AlphaFlag {
        ALPHA_PRIMARY = 1 << 0,
        ALPHA_SECONDARY = 1 << 1,
        ALPHA_FLICK = 1 << 2,
    };

    s16 speed;
    u8 scale;
    u8 alpha;
    u8 color;
    u8 weight;
    u8 type;
    u8 flags;
    u8 alphaFlagsPrimary;
    u8 alphaFlagsSecondary;
};

// A group of particles that are drawn together
class ParticleManager : public ReferencedObject {
public:
    enum Flag {
        INHERIT_SCALE = 1 << 0,
        INHERIT_ROTATION = 1 << 1,
        INHERIT_PIVOT = 1 << 2,
    };

    struct ParticleModifier {
        struct SimpleLight {
            u8 type;
            GXColor ambient;
            GXColor diffuse;
            float radius;
            math::VEC3 position;
        };

        math::VEC2 scale;
        math::VEC3 rotation;
        SimpleLight light;
    };

    ParticleManager();
    ~ParticleManager();

    virtual void SendClosing();
    virtual void DestroyFunc();
    virtual bool Initialize(Emitter* emitter, EmitterResource* resource);
    virtual Particle* CreateParticle(u16 life, math::VEC3 position, math::VEC3 velocity, const math::MTX34* space,
                                     float momentum, const EmitterInheritSetting* inherit, Particle* reference,
                                     u16 remainingCalcs);
    virtual void Calc();
    virtual void Draw(const DrawInfo& info);

    bool Closing(Particle* particle);
    int RetireParticle(Particle* particle);
    int RetireParticleAll();
    math::MTX34* CalcGlobalMtx(math::MTX34* result);
    void BeginCalc(bool remainingOnly);
    void EndCalc();
    void BeginDraw();
    void EndDraw();
    const math::MTX34* Draw_GetMtxPMtoEM() const;
    void Draw_ModifyColor(Particle* particle, GXColor* primary, GXColor* secondary);

    float Draw_ModifyScaleX(Particle*, float scale) { return scale * modifier.scale.x; }
    float Draw_ModifyScaleY(Particle*, float scale) { return scale * modifier.scale.y; }
    void Draw_ModifyRotate(Particle*, math::VEC3* rotation) {
        rotation->x += modifier.rotation.x;
        rotation->y += modifier.rotation.y;
        rotation->z += modifier.rotation.z;
    }

    void Modifier_SetSimpleLightParameter(const EmitterDrawSetting& setting) {
        Modifier_SetSimpleLightParameter(setting.lighting.type, setting.lighting.ambient, setting.lighting.diffuse,
                                         setting.lighting.radius, setting.lighting.position);
    }

    void Modifier_SetSimpleLightParameter(u8 type, const GXColor& ambient, const GXColor& diffuse, float radius,
                                          const math::VEC3& position) {
        modifier.light.type = type;
        modifier.light.ambient = ambient;
        modifier.light.diffuse = diffuse;
        modifier.light.radius = radius;
        modifier.light.position = position;
    }

    ActivityList* GetParticleList() { return &activityList; }
    void ParticleToFree(Particle* particle) { activityList.ToFree(particle); }

    void SetMtxDirty() {
        isMtxDirty = true;
        if (smMtxInvId == static_cast<u16>(id)) {
            smMtxInvId = -1;
        }
    }

    Emitter* emitter;
    EmitterResource* resource;
    u32 flags;
    DrawStrategy* drawStrategy;
    ut::Link drawOrderLink;
    ActivityList activityList;
    Particle* lastCalculated;
    ParticleModifier modifier;
    s8 inheritTranslation; // A percentage
    u8 weight;
    bool isMtxDirty;
    math::MTX34 mtx;

    static math::MTX34 smDrawMtxPMtoEM;
    static math::MTX34 smMtxInv;
    static s32 smMtxInvId;
};

class ParticleParameter {
public:
    void Initialize(ParticleParameterDesc* desc, ParticleManager* manager);

    GXColor colors[COLOR_LAYER_COUNT][COLOR_COUNT];
    math::VEC2 size;
    math::VEC2 scale;
    math::VEC3 rotation;
    math::VEC2 textureScales[TEXTURE_LAYER_COUNT];
    float textureRotations[TEXTURE_LAYER_COUNT];
    math::VEC2 textureTranslations[TEXTURE_LAYER_COUNT];
    TextureData* textures[TEXTURE_LAYER_COUNT];
    u16 textureWrap;
    u8 textureReverse;
    u8 alphaReference0;
    u8 alphaReference1;
    s8 alphaFlickRandom;
    u8 rotationOffset[AXIS_COUNT];
    u8 collisionStatus;
    math::VEC3 velocity;
    math::VEC3 position;
    math::VEC3 previousPosition;
    float momentum;
};

class Particle : public ReferencedObject {
public:
    ParticleParameter parameter;
    ParticleManager* manager;
    math::VEC3 previousAxis;
    EvaluateStatus evaluateStatus;
    u16 tick;
    u16 randomSeed;
    u16 life;
    u16 remainingCalcs;

    Particle();
    ~Particle();

    virtual void SendClosing();
    virtual void DestroyFunc();
    virtual bool Initialize(u16 life, math::VEC3 position, math::VEC3 velocity, ParticleManager* manager,
                            const math::MTX34* space, float momentum, const EmitterInheritSetting* inherit,
                            Particle* reference);

    u8 GetAlphaFlick() const;
    void Draw_GetColor(int layer, GXColor* primary, GXColor* secondary);

    void GetColor(int layer, int index, GXColor* color) {
        color->r = parameter.colors[layer][index].r;
        color->g = parameter.colors[layer][index].g;
        color->b = parameter.colors[layer][index].b;
        color->a = parameter.colors[layer][index].a;
    }

    float Draw_GetSizeX() {
        float size = parameter.size.x * parameter.scale.x;
        return manager->Draw_ModifyScaleX(this, size);
    }

    float Draw_GetSizeY() {
        float size;
        switch (manager->resource->GetEmitterDrawSetting()->flags &
                (EmitterDrawSetting::SAME_SIZE | EmitterDrawSetting::SAME_SCALE)) {
        case EmitterDrawSetting::SAME_SCALE:
            size = parameter.size.y * parameter.scale.x;
            break;
        case EmitterDrawSetting::SAME_SIZE:
            size = parameter.size.x * parameter.scale.y;
            break;
        case EmitterDrawSetting::SAME_SIZE | EmitterDrawSetting::SAME_SCALE:
            size = parameter.size.x * parameter.scale.x;
            break;
        default:
            size = parameter.size.y * parameter.scale.y;
            break;
        }
        return manager->Draw_ModifyScaleY(this, size);
    }

    void Draw_GetRotate(math::VEC3* rotation) {
        *rotation = parameter.rotation;
        if (parameter.rotationOffset[AXIS_X] > 0) {
            rotation->x += EF_INDEX_TO_RADIANS(parameter.rotationOffset[AXIS_X]);
        }
        if (parameter.rotationOffset[AXIS_Y] > 0) {
            rotation->y += EF_INDEX_TO_RADIANS(parameter.rotationOffset[AXIS_Y]);
        }
        if (parameter.rotationOffset[AXIS_Z] > 0) {
            rotation->z += EF_INDEX_TO_RADIANS(parameter.rotationOffset[AXIS_Z]);
        }
        manager->Draw_ModifyRotate(this, rotation);
    }

    int Draw_GetTextureScaleS(int layer) const {
        int scale = 1;
        if (GetTextureWrapS(layer) == GX_MIRROR) {
            scale = 2;
        }
        u8 reverse = (parameter.textureReverse >> (layer * REVERSE_BITS) & REVERSE_ST);
        if (static_cast<u32>(reverse) == REVERSE_S || static_cast<u32>(reverse) == REVERSE_ST) {
            scale -= scale * 2;
        }
        return scale;
    }

    int Draw_GetTextureScaleT(int layer) const {
        int scale = 1;
        if (GetTextureWrapT(layer) == GX_MIRROR) {
            scale = 2;
        }
        u8 reverse = (parameter.textureReverse >> (layer * REVERSE_BITS) & REVERSE_ST);
        if (reverse >= REVERSE_T && reverse <= REVERSE_ST) {
            scale = -scale;
        }
        return scale;
    }

    int Draw_GetTextureTransS(int layer) const {
        int translation = 0;
        u8 reverse = (parameter.textureReverse >> (layer * REVERSE_BITS) & REVERSE_ST);
        if (static_cast<u32>(reverse) == REVERSE_S || static_cast<u32>(reverse) == REVERSE_ST) {
            translation = 1;
        }
        if (GetTextureWrapS(layer) == GX_MIRROR) {
            translation *= 2;
        }
        return translation;
    }

    int Draw_GetTextureTransT(int layer) const {
        int translation = 0;
        u8 reverse = (parameter.textureReverse >> (layer * REVERSE_BITS) & REVERSE_ST);
        if (reverse >= REVERSE_T && reverse <= REVERSE_ST) {
            translation = 1;
        }
        if (GetTextureWrapT(layer) == GX_MIRROR) {
            translation *= 2;
        }
        return translation;
    }

    GXTexWrapMode GetTextureWrapS(int layer) const {
        return static_cast<GXTexWrapMode>(parameter.textureWrap >> (layer * WRAP_ST_BITS + 0) & WRAP_MASK);
    }

    GXTexWrapMode GetTextureWrapT(int layer) const {
        return static_cast<GXTexWrapMode>(parameter.textureWrap >> (layer * WRAP_ST_BITS + WRAP_S_BITS) & WRAP_MASK);
    }

    math::VEC3& GetMoveDir(math::VEC3* direction) {
        *direction = parameter.position - parameter.previousPosition;
        return *direction;
    }

    math::VEC3& AddPosition(const math::VEC3* delta) {
        parameter.position.x += delta->x * parameter.momentum;
        parameter.position.y += delta->y * parameter.momentum;
        parameter.position.z += delta->z * parameter.momentum;
        return parameter.position;
    }

private:
    enum {
        REVERSE_S = 1 << 0,
        REVERSE_T = 1 << 1,
        REVERSE_ST = REVERSE_S | REVERSE_T,
        REVERSE_BITS = 2,
    };

    enum {
        WRAP_MASK = (1 << 0) | (1 << 1),
        WRAP_S_BITS = 2,
        WRAP_ST_BITS = 4,
    };
};

class EmitterParameter {
public:
    enum InheritFlag {
        INHERIT_SCALE = 1 << 0,
        INHERIT_ROTATION = 1 << 1,
        INHERIT_PIVOT = 1 << 2,
    };

    u32 commonFlags;
    u32 emitFlags;
    float emitRatio;
    float emitRandom;
    u16 emitInterval;
    u16 emitDivision;
    float emitIntervalRandom;
    float emitCount;
    u16 life;
    float lodNear;
    float lodFar;
    float lodMinEmit;
    float formParameters[FORM_PARAMETER_COUNT];
    u8 inheritFlags;
    s8 inheritTranslation;
    s8 velocityRandom;
    s8 momentumRandom;
    float speedFromOrigin;
    float speedFromYAxis;
    float speedRandom;
    float speedNormal;
    float normalDiffusion;
    float speedDirection;
    float directionDiffusion;
    math::VEC3 direction;
    math::VEC3 translation;
    math::VEC3 scale;
    math::VEC3 rotation;
};

class Emitter : public ReferencedObject {
public:
    EmitterParameter parameter;
    EvaluateStatus evaluateStatus;
    EmitterResource* resource;
    Effect* effect;
    ActivityList activityList;
    bool isFirstEmission;
    u16 waitTime;
    u16 remainingInterval;
    u32 tick;
    u16 remainingCalcs;
    u16 randomSeed;
    Random random;
    EmitterForm* form;
    Emitter* parent;
    Particle* referenceParticle;
    EmitterInheritSetting inherit;
    math::VEC3 globalTranslation;
    math::VEC3 previousGlobalTranslation;
    bool isMtxDirty;
    math::MTX34 mtx;

    Emitter();
    ~Emitter();

    virtual void SendClosing();
    virtual void DestroyFunc();
    virtual bool Initialize(Effect* effect, EmitterResource* resource, u8 weight);
    virtual Emitter* CreateEmitter(EmitterResource* resource, EmitterInheritSetting* inherit, Particle* particle,
                                   u16 remainingCalcs, math::VEC3* translation);
    virtual void CalcEmitter();
    virtual void CalcParticle();
    virtual void CalcEmission();
    virtual void CalcBillboard();

    bool Closing(ParticleManager* manager);
    u32 RetireParticleAll();
    u32 RetireParticleManager(ParticleManager* manager);
    u32 RetireParticleManagerAll();
    bool InitializeDatas(EmitterResource* resource, Effect* effect);
    bool CreateEmitterTmp(EmitterResource* resource, EmitterInheritSetting* inherit, Particle* particle,
                          u16 remainingCalcs, math::VEC3* translation);
    ParticleManager* FindParticleManager(EmitterResource* resource, bool inheritScale, bool inheritRotation,
                                         s8 inheritTranslation, bool inheritPivot, u8 weight);
    void Emission(ParticleManager* manager, const math::MTX34* space);
    math::MTX34* CalcGlobalMtx(math::MTX34* result);
    void SetMtxDirty();

    static math::MTX34* RestructMatrix(math::MTX34* result, math::MTX34* original, bool inheritScale,
                                       bool inheritRotation, s8 inheritTranslation, bool inheritPivot);

    bool GetFlagDisableCalc() const { return parameter.commonFlags & EmitterDesc::DISABLE_CALC; }
};

class Effect : public ReferencedObject {
public:
    enum CalcFlag {
        CALC_ONLY_BILLBOARD = 1 << 0,
        CALC_SKIP_PREPARE = 1 << 1,
    };

    enum Flag {
        DISABLE_CALC = 1 << 0,
        DISABLE_DRAW = 1 << 1,
        HAS_REMAINING_CALCS = 1 << 16,
    };

    struct Callbacks {
        typedef void (*PreviousEmissionFunc)(Emitter* emitter, ParticleManager* manager, int* count, u32* flags,
                                             float (*parameters)[FORM_PARAMETER_COUNT], u16* life, float* lifeRandom,
                                             math::MTX34* space);
        typedef void (*ParticleCalcFunc)(ParticleManager* manager, ut::List* particles, Particle* particle);

        PreviousEmissionFunc previousEmission;
        ParticleCalcFunc previousParticleCalc;
        ParticleCalcFunc postParticleCalc;
    };

    EffectSystem* system;
    ActivityList activityList;
    u32 group;
    Callbacks callbacks;
    u32 flags;
    math::MTX34 rootMtx;
    math::VEC3 velocity;
    ut::List particleManagers;
    DrawOrderBase* drawOrder;

    Effect();
    ~Effect();

    virtual void SendClosing();
    virtual void DestroyFunc();
    virtual bool Initialize(EffectSystem* system, EmitterResource* resource, u16 remainingCalcs);
    virtual Emitter* CreateEmitter(ResEmitter resource, u8 weight, u16 remainingCalcs) {
        return CreateEmitter(resource.ptr(), weight, remainingCalcs);
    }
    virtual void Calc(u32 calcFlags);
    virtual void Draw(const DrawInfo& info);

    bool Closing(Emitter* emitter);
    Emitter* CreateEmitter(EmitterResource* resource, u8 weight, u16 remainingCalcs);
    u32 RetireEmitter(Emitter* emitter);
    u32 RetireEmitterAll();
    u32 RetireParticleAll();
    Emitter* GetFirstEmitter();
    void SetRootMtx(const math::MTX34& mtx);

    void ParticleManagerAdd(ParticleManager* manager) { drawOrder->Add(this, manager); }
    void ParticleManagerRemove(ParticleManager* manager) { drawOrder->Remove(this, manager); }

    bool GetFlagDisableCalc() const { return flags & DISABLE_CALC; }
    bool GetFlagDisableDraw() const { return flags & DISABLE_DRAW; }
    bool GetFlagExistCalcRemain() const { return flags & HAS_REMAINING_CALCS; }
    void SetFlagDisableDraw(bool isDisabled) {
        if (isDisabled) {
            flags |= DISABLE_DRAW;
        } else {
            flags &= ~DISABLE_DRAW;
        }
    }
    void SetFlagExistCalcRemain(bool hasRemainingCalcs) {
        if (hasRemainingCalcs) {
            flags |= HAS_REMAINING_CALCS;
        } else {
            flags &= ~HAS_REMAINING_CALCS;
        }
    }

    const math::MTX34* GetRootMtx() const { return &rootMtx; }
    const math::VEC3* GetVelocity() const { return &velocity; }
};

} // namespace ef
} // namespace nw4r

#endif
