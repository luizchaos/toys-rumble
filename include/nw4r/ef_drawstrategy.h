#ifndef NW4R_EF_DRAWSTRATEGY_H
#define NW4R_EF_DRAWSTRATEGY_H

#include "nw4r/ef.h"
#include "revolution/gx/GXVertex.h"

// The classes that draw the particles, one for each type

namespace nw4r {
namespace ef {

#define EF_LIST_LINK(list, object) reinterpret_cast<ut::Link*>(reinterpret_cast<u8*>(object) + (list).offset)

// What all of them have: the materials, the order of the particles and the direction of each one
class DrawStrategyImpl : public DrawStrategy {
public:
    typedef Particle* (*GetFirstDrawParticleFunc)(ParticleManager* manager);
    typedef Particle* (*GetNextDrawParticleFunc)(ParticleManager* manager, Particle* particle);

    enum ParticleDrawOrder {
        DRAW_ORDER_YOUNGEST_FIRST,
        DRAW_ORDER_OLDEST_FIRST,
    };

    // What the functions that give the direction of a particle need
    struct AheadContext {
        struct {
            ParticleManager* manager;
            const math::MTX34* viewMtx;
            math::MTX34 emitterMtx;
            math::MTX34 managerMtx;
            math::MTX34 inverseManagerMtx;
            math::VEC3 emitterAxisY;
            math::VEC3 emitterCenter;
        } common;

        struct {
            math::_VEC3 worldAxisY;
        } noDesign;

        AheadContext(const math::MTX34& viewMtx, ParticleManager* manager);
    };

    typedef void (*CalcAheadFunc)(math::VEC3* axisY, AheadContext* context, Particle* particle);

    // The texture of the last particle, to change it only when it is another
    struct PreviousTexture {
        const TextureData* data;
        float scaleS;
        float scaleT;
        float translationS;
        float translationT;
        GXTexWrapMode wrapS;
        GXTexWrapMode wrapT;
        math::VEC2 scale;
        float rotation;
        math::VEC2 translation;

        PreviousTexture() {
            data = NULL;
            scaleS = 1.0f;
            scaleT = 1.0f;
            translationS = 1.0f;
            translationT = 1.0f;
            wrapS = GX_CLAMP;
            wrapT = GX_CLAMP;
            scale.x = 1.0f;
            scale.y = 1.0f;
            rotation = 0.0f;
            translation.x = 0.0f;
            translation.y = 0.0f;
        }
    };

    DrawStrategyImpl();

    virtual GetFirstDrawParticleFunc GetGetFirstDrawParticleFunc(int drawOrder);
    virtual GetNextDrawParticleFunc GetGetNextDrawParticleFunc(int drawOrder);

protected:
    void Initialize(ParticleManager* manager, const EmitterDrawSetting& setting, const DrawInfo& info);
    void SetupGP(Particle* particle, const EmitterDrawSetting& setting, const DrawInfo& info, bool isFirst,
                 bool isChanged);

    static void CalcAhead_Speed(math::VEC3* axisY, AheadContext* context, Particle* particle) {
        particle->GetMoveDir(axisY);
        if (!Normalize(axisY)) {
            *axisY = context->common.emitterAxisY;
        }
    }

    static void CalcAhead_EmitterCenter(math::VEC3* axisY, AheadContext* context, Particle* particle) {
        math::VEC3Sub(axisY, &particle->parameter.position, &context->common.emitterCenter);
        if (!Normalize(axisY)) {
            *axisY = context->common.emitterAxisY;
        }
    }

    static void CalcAhead_EmitterDesign(math::VEC3* axisY, AheadContext* context, Particle* particle) {
        *axisY = context->common.emitterAxisY;
    }

    static void CalcAhead_Particle(math::VEC3* axisY, AheadContext* context, Particle* particle) {
        Particle* elder = GetElderDrawParticle(context->common.manager, particle);
        if (elder != NULL) {
            math::VEC3Sub(axisY, &elder->parameter.position, &particle->parameter.position);
        } else {
            math::VEC3Sub(axisY, &particle->parameter.position, &context->common.emitterCenter);
        }
        if (!Normalize(axisY)) {
            *axisY = context->common.emitterAxisY;
        }
    }

    static void CalcAhead_NoDesign(math::VEC3* axisY, AheadContext* context, Particle* particle) {
        *axisY = math::VEC3(context->noDesign.worldAxisY);
    }

    static void CalcAhead_ParticleBoth(math::VEC3* axisY, AheadContext* context, Particle* particle) {
        Particle* elder = GetElderDrawParticle(context->common.manager, particle);
        Particle* younger = GetYoungerDrawParticle(context->common.manager, particle);

        math::VEC3 toElder(0.0f, 0.0f, 0.0f);
        if (elder != NULL) {
            math::VEC3Sub(&toElder, &elder->parameter.position, &particle->parameter.position);
            if (!Normalize(&toElder)) {
                toElder = math::VEC3(0.0f, 0.0f, 0.0f);
            }
        }

        math::VEC3 toYounger(0.0f, 0.0f, 0.0f);
        if (younger != NULL) {
            math::VEC3Sub(&toYounger, &younger->parameter.position, &particle->parameter.position);
            if (!Normalize(&toYounger)) {
                toYounger = math::VEC3(0.0f, 0.0f, 0.0f);
            }
        }

        math::VEC3Sub(axisY, &toElder, &toYounger);
        if (!Normalize(axisY)) {
            *axisY = context->common.emitterAxisY;
        }
    }

    int GetNumDrawParticle(ParticleManager* manager) { return manager->activityList.activeCount; }

    static Particle* GetElderParticle(ParticleManager* manager, Particle* particle) {
        return static_cast<Particle*>(EF_LIST_LINK(manager->activityList.active, particle)->previous);
    }

    static Particle* GetYoungerParticle(ParticleManager* manager, Particle* particle) {
        return static_cast<Particle*>(EF_LIST_LINK(manager->activityList.active, particle)->next);
    }

    static Particle* GetElderParticle(const ParticleManager* manager, Particle* particle) {
        return GetElderParticle(const_cast<ParticleManager*>(manager), particle);
    }

    static Particle* GetYoungerParticle(const ParticleManager* manager, Particle* particle) {
        return GetYoungerParticle(const_cast<ParticleManager*>(manager), particle);
    }

    static Particle* GetOldestParticle(ParticleManager* manager) {
        return static_cast<Particle*>(manager->activityList.active.first);
    }

    static Particle* GetYoungestParticle(ParticleManager* manager) {
        return static_cast<Particle*>(manager->activityList.active.last);
    }

    // The ones with Draw skip the particles that ended
    static Particle* GetElderDrawParticle(const ParticleManager* manager, Particle* particle) {
        Particle* it = GetElderParticle(manager, particle);
        while (it != NULL && it->GetLifeStatus() != ReferencedObject::LIFE_ACTIVE) {
            it = GetElderParticle(manager, it);
        }
        return it;
    }

    static Particle* GetYoungerDrawParticle(const ParticleManager* manager, Particle* particle) {
        Particle* it = GetYoungerParticle(manager, particle);
        while (it != NULL && it->GetLifeStatus() != ReferencedObject::LIFE_ACTIVE) {
            it = GetYoungerParticle(manager, it);
        }
        return it;
    }

    static Particle* GetOldestDrawParticle(ParticleManager* manager) {
        Particle* it = GetOldestParticle(manager);
        while (it != NULL && it->GetLifeStatus() != ReferencedObject::LIFE_ACTIVE) {
            it = GetYoungerParticle(manager, it);
        }
        return it;
    }

    static Particle* GetYoungestDrawParticle(ParticleManager* manager) {
        Particle* it = GetYoungestParticle(manager);
        while (it != NULL && it->GetLifeStatus() != ReferencedObject::LIFE_ACTIVE) {
            it = GetElderDrawParticle(manager, it);
        }
        return it;
    }

    // Returns false when the vector has no length
    static bool Normalize(math::VEC3* v) {
        float lengthSq = math::VEC3Dot(v, v);
        if (lengthSq < EF_EPSILON) {
            return false;
        }
        *v *= math::FrSqrt(lengthSq);
        return true;
    }

    static const math::VEC3& GetXUnitVec() { return mXUnitVec; }
    static const math::VEC3& GetYUnitVec() { return mYUnitVec; }
    static const math::VEC3& GetZUnitVec() { return mZUnitVec; }

private:
    void _InitTexture(const EmitterDrawSetting& setting);
    void _InitTev(const EmitterDrawSetting& setting, const DrawInfo& info);
    void _InitColor(ParticleManager* manager, const EmitterDrawSetting& setting, const DrawInfo& info);

    bool _SetupACmp(Particle* particle, const EmitterDrawSetting& setting, bool isFirst);
    bool _SetupTevReg(Particle* particle, const EmitterDrawSetting& setting, bool isFirst);
    bool _SetupTexture(Particle* particle, const EmitterDrawSetting& setting, const DrawInfo& info, bool isFirst);

    static Particle* GetFirstDrawParticle_EldersFirst(ParticleManager* manager);
    static Particle* GetFirstDrawParticle_YoungersFirst(ParticleManager* manager);
    static Particle* GetNextDrawParticle_EldersFirst(ParticleManager* manager, Particle* particle);
    static Particle* GetNextDrawParticle_YoungersFirst(ParticleManager* manager, Particle* particle);

protected:
    PreviousTexture previousTextures_[TEXTURE_LAYER_COUNT];
    GXColor previousTevColors_[GX_MAX_TEVREG - 1];
    GXColor previousTevKColors_[GX_MAX_KCOLOR];
    int previousAlphaReference0_;
    int previousAlphaReference1_;
    bool usesColor_[COLOR_LAYER_COUNT][COLOR_COUNT];
    bool usesAlpha_[COLOR_LAYER_COUNT][COLOR_COUNT];
    GXColor colors_[COLOR_LAYER_COUNT][COLOR_COUNT];
    u8 textureCount_;
    int textureMaps_[TEXTURE_LAYER_COUNT]; // Less than 0 for the ones without use

    static const math::VEC3 mXUnitVec;
    static const math::VEC3 mYUnitVec;
    static const math::VEC3 mZUnitVec;
    static const math::VEC3 mZeroVec;
    static const math::MTX34 mIdentityMtx;
};

// Squares that look to the camera
class DrawBillboardStrategy : public DrawStrategyImpl {
public:
    DrawBillboardStrategy();

    virtual void Draw(const DrawInfo& info, ParticleManager* manager);
    virtual CalcAheadFunc GetCalcAheadFunc(ParticleManager* manager);

private:
    void InitGraphics(const DrawInfo& info, ParticleManager* manager);
    void DrawNormalBillboard(const DrawInfo& info, ParticleManager* manager);
    void DrawYBillboard(const DrawInfo& info, ParticleManager* manager);
    void DrawDirectionalBillboard(const DrawInfo& info, ParticleManager* manager);
};

// Squares that look to where the particle goes
class DrawDirectionalStrategy : public DrawStrategyImpl {
public:
    DrawDirectionalStrategy();

    virtual void Draw(const DrawInfo& info, ParticleManager* manager);
    virtual CalcAheadFunc GetCalcAheadFunc(ParticleManager* manager);

private:
    void InitGraphics(const DrawInfo& info, ParticleManager* manager);
    void DrawDirectional(const DrawInfo& info, ParticleManager* manager);
    void DrawDirectionalBillboard(const DrawInfo& info, ParticleManager* manager);
};

// Squares with any rotation
class DrawFreeStrategy : public DrawStrategyImpl {
public:
    DrawFreeStrategy();

    virtual void Draw(const DrawInfo& info, ParticleManager* manager);

private:
    void InitGraphics(const DrawInfo& info, ParticleManager* manager);
};

class DrawLineStrategy : public DrawStrategyImpl {
public:
    DrawLineStrategy();

    virtual void Draw(const DrawInfo& info, ParticleManager* manager);

private:
    void InitGraphics(const DrawInfo& info, ParticleManager* manager);
};

class DrawPointStrategy : public DrawStrategyImpl {
public:
    DrawPointStrategy();

    virtual void Draw(const DrawInfo& info, ParticleManager* manager);

private:
    void InitGraphics(const DrawInfo& info, ParticleManager* manager);
};

// A strip that goes from one particle to the next
class DrawStripeStrategy : public DrawStrategyImpl {
public:
    enum DrawFlag {
        DRAW_TEXTURE = 1 << 0,
        DRAW_TO_CAMERA = 1 << 3,
        DRAW_REVERSE = 1 << 4,
    };

    struct AheadContextStripe : AheadContext {
        math::VEC3 emitterAxisX;
        math::VEC3 viewAxisZ;
        float* sinCosTable;

        AheadContextStripe(const math::MTX34& viewMtx, ParticleManager* manager)
            : AheadContext(viewMtx, manager), sinCosTable(NULL) {
            math::VEC3 axisX(common.emitterMtx.m[0][0], common.emitterMtx.m[1][0], common.emitterMtx.m[2][0]);
            math::VEC3TransformNormal(&emitterAxisX, &common.inverseManagerMtx, &axisX);
        }
    };

    typedef void (*CalcAheadStripeFunc)(math::VEC3* axisY, AheadContextStripe* context, Particle* particle);

    // A ring of the tube
    struct VertexTube {
        math::VEC3 center;
        math::VEC3 axisX;
        math::VEC3 axisZ;
        float textureT;
    };

    DrawStripeStrategy();

    virtual void Draw(const DrawInfo& info, ParticleManager* manager);
    virtual CalcAheadFunc GetCalcAheadFunc(ParticleManager* manager);

    void DrawStripe(AheadContextStripe* context, int flags, const math::VEC3& right, const math::VEC3& left);
    inline void DrawParticle(AheadContextStripe* context, int flags, Particle* particle, CalcAheadStripeFunc calcAhead,
                             const math::VEC3& position, const math::VEC3& right, const math::VEC3& left, float pivot,
                             float textureT);
    void CalcVertexTube(VertexTube* vertex, AheadContextStripe* context, int flags, Particle* particle,
                        CalcAheadStripeFunc calcAhead, float pivotX, float pivotY, float textureT);
    void DrawStripeTube_ConnectNone(AheadContextStripe* context, int flags);
    void DrawStripeTube_ConnectRing(AheadContextStripe* context, int flags);
    void DrawStripeTube_ConnectEmitter(AheadContextStripe* context, int flags);
    void DrawStripeTube(AheadContextStripe* context, int flags, bool mustFlush);
    static inline void BeginDrawSide(GXCullMode cull, bool mustFlush, int flags);
    math::VEC3 GetInitialPrevAxis(const EmitterDrawSetting& setting, const AheadContextStripe& context);
    inline void InitGraphics(const DrawInfo& info, ParticleManager* manager);
    void DrawTubeSegment(const VertexTube& first, const VertexTube& second, int flags, int sideCount,
                         const float* sinCos);

    int GetStripeTubeDivide(const EmitterDrawSetting& setting) const { return setting.option0; }
    int GetStripeTexmapType(const EmitterDrawSetting& setting) const {
        return setting.option2 & EmitterDrawSetting::STRIPE_TEXTURE_MASK;
    }

    inline math::MTX34 CalcAxisMtx(AheadContextStripe* context, int flags, Particle* particle,
                                   const math::VEC3& direction, const math::VEC3& position);
    inline math::MTX34 CalcRotateMtx(Particle* particle, float pivot);

    static void CalcAhead_Particle_Stripe(math::VEC3* axisY, AheadContext* context, Particle* particle);
    static void CalcAhead_ParticleBoth_Stripe(math::VEC3* axisY, AheadContext* context, Particle* particle);
    static void CalcAhead_ParticleBoth_Ring(math::VEC3* axisY, AheadContext* context, Particle* particle);
    static void CalcAhead_ParticleBoth_Origin(math::VEC3* axisY, AheadContext* context, Particle* particle);
};

// The same strip, with a curve (a quadratic B-spline) between the particles
class DrawSmoothStripeStrategy : public DrawStrategyImpl {
public:
    enum DrawFlag {
        DRAW_TEXTURE = 1 << 0,
        DRAW_TO_CAMERA = 1 << 3,
        DRAW_REVERSE = 1 << 4,
    };

    struct SinCos {
        float cos;
        float sin;
    };

    struct AheadContextStripe : AheadContext {
        math::VEC3 emitterAxisX;
        math::VEC3 viewAxisZ;
        const SinCos* sinCosTable;

        AheadContextStripe(const math::MTX34& viewMtx, ParticleManager* manager) : AheadContext(viewMtx, manager) {
            math::VEC3 axisX(common.emitterMtx.m[0][0], common.emitterMtx.m[1][0], common.emitterMtx.m[2][0]);
            math::VEC3TransformNormal(&emitterAxisX, &common.inverseManagerMtx, &axisX);
        }
    };

    typedef void (*CalcAheadStripeFunc)(math::VEC3* axisY, AheadContextStripe* context, Particle* particle);

    struct Vertex {
        math::VEC3 right;
        math::VEC3 left;
        float textureT;

        Vertex();
        Vertex(const math::VEC3& right, const math::VEC3& left, float textureT)
            : right(right), left(left), textureT(textureT) {}
    };

    // A ring of the tube
    struct VertexTube {
        math::VEC3 center;
        math::VEC3 axisX;
        math::VEC3 axisZ;
        float textureT;

        VertexTube() {}
        VertexTube(const math::VEC3& center, const math::VEC3& axisX, const math::VEC3& axisZ, float textureT)
            : center(center), axisX(axisX), axisZ(axisZ), textureT(textureT) {}
    };

    DrawSmoothStripeStrategy();

    virtual void Draw(const DrawInfo& info, ParticleManager* manager);
    virtual CalcAheadFunc GetCalcAheadFunc(ParticleManager* manager);

private:
    inline void InitGraphics(const DrawInfo& info, ParticleManager* manager);
    inline math::MTX34 CalcAxisMtx(AheadContextStripe* context, int flags, Particle* particle,
                                   const math::VEC3& direction, const math::VEC3& position);
    inline math::MTX34 CalcRotateMtx(Particle* particle, float pivot);
    void CalcVertex(Vertex* vertex, AheadContextStripe* context, int flags, Particle* particle,
                    CalcAheadStripeFunc calcAhead, const math::VEC3& position, const math::VEC3& right,
                    const math::VEC3& left, float pivot, float textureT);
    void CalcVertexTube(VertexTube* vertex, AheadContextStripe* context, int flags, Particle* particle,
                        CalcAheadStripeFunc calcAhead, float pivotX, float pivotY, float textureT);

    void DrawSection_BSpline(int divisions, const Vertex& v0, const Vertex& v1, const Vertex& v2, int flags);
    void DrawSectionEnd_BSpline(const Vertex& v0, const Vertex& v1, const Vertex& v2, int flags);
    void DrawSectionTube_BSpline(int divisions, int sideCount, const VertexTube& v0, const VertexTube& v1,
                                 const VertexTube& v2, int flags, const SinCos* sinCos);

    void DrawSmoothStripe_BSpline_ConnectNone(AheadContextStripe* context, int divisions, int flags,
                                                const math::VEC3& right, const math::VEC3& left);
    void DrawSmoothStripe_BSpline_ConnectRing(AheadContextStripe* context, int divisions, int flags,
                                                const math::VEC3& right, const math::VEC3& left);
    void DrawSmoothStripe_BSpline_ConnectEmitter(AheadContextStripe* context, int divisions, int flags,
                                                   const math::VEC3& right, const math::VEC3& left);
    void DrawSmoothStripeTube_BSpline_ConnectNone(AheadContextStripe* context, int divisions, int flags);
    void DrawSmoothStripeTube_BSpline_ConnectRing(AheadContextStripe* context, int divisions, int flags);
    void DrawSmoothStripeTube_BSpline_ConnectEmitter(AheadContextStripe* context, int divisions, int flags);
    void DrawSmoothStripeTube(AheadContextStripe* context, int divisions, int flags, bool mustFlush);
    inline void DrawSmoothStripe(AheadContextStripe* context, int divisions, int flags, const math::VEC3& right,
                                 const math::VEC3& left);
    math::VEC3 GetInitialPrevAxis(const EmitterDrawSetting& setting, AheadContextStripe* context);

    static void CalcAhead_Particle_Stripe(math::VEC3* axisY, AheadContext* context, Particle* particle);
    static void CalcAhead_ParticleBoth_Stripe(math::VEC3* axisY, AheadContext* context, Particle* particle);
    static void CalcAhead_ParticleBoth_Ring(math::VEC3* axisY, AheadContext* context, Particle* particle);
    static void CalcAhead_ParticleBoth_Origin(math::VEC3* axisY, AheadContext* context, Particle* particle);

    int GetDrawOrder(const EmitterDrawSetting& setting) const { return setting.flags & EmitterDrawSetting::DRAW_ORDER; }
    int GetStripeTexmapType(const EmitterDrawSetting& setting) const {
        return setting.option2 & EmitterDrawSetting::STRIPE_TEXTURE_MASK;
    }
    int GetTubeDivide(const EmitterDrawSetting& setting) const { return setting.option0; }
    int GetStripeConnectType(const EmitterDrawSetting& setting) const {
        return setting.option2 & EmitterDrawSetting::STRIPE_CONNECT_MASK;
    }
    int GetPrevAxisType(const EmitterDrawSetting& setting) const {
        return setting.option2 & EmitterDrawSetting::STRIPE_AXIS_MASK;
    }
};

} // namespace ef
} // namespace nw4r

#endif
