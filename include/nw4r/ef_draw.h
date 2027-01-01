#ifndef NW4R_EF_DRAW_H
#define NW4R_EF_DRAW_H

#include "nw4r/ef_base.h"
#include "revolution/gx.h"

namespace nw4r {
namespace ef {

class Effect;
class ParticleManager;

// How to draw the particles
class DrawInfo {
public:
    DrawInfo() {
        math::MTX34Identity(&viewMtx_);
        math::MTX34Identity(&projectionMtx_);
        hasLight_ = false;
        lightMask_ = GX_LIGHT_NULL;
        alphaLightMask_ = GX_LIGHT_NULL;
        isSpotLight_ = true;
        fogType_ = GX_FOG_NONE;
        fogStart_ = 0.0f;
        fogEnd_ = 1.0f;
        fogNear_ = 0.0f;
        fogFar_ = 1.0f;
        depthOffset_ = 0.0f;
        depthOffsetOrigin_.x = 0.0f;
        depthOffsetOrigin_.y = 0.0f;
        depthOffsetOrigin_.z = 0.0f;
        materialColor_.r = materialColor_.g = materialColor_.b = 255;
        materialColor_.a = 255;
        ambientColor_.r = ambientColor_.g = ambientColor_.b = 0;
        ambientColor_.a = 255;
    }

    const math::MTX34* GetViewMtx() const { return &viewMtx_; }
    void SetViewMtx(const math::MTX34& mtx) { viewMtx_ = mtx; }

    // With the particles nearer to the camera, or farther from it
    const math::MTX34& GetViewMtxCooked(math::MTX34* mtx) const {
        *mtx = viewMtx_;

        if (depthOffset_ != 0.0f) {
            float projection[GX_PROJECTION_SZ];
            GXGetProjectionv(projection);

            switch (static_cast<int>(projection[0])) {
            case GX_PERSPECTIVE: {
                math::VEC3 direction;
                math::VEC3Transform(&direction, &viewMtx_, &depthOffsetOrigin_);
                if (Normalize(&direction, &direction)) {
                    if (direction.z >= 0.0f) {
                        mtx->m[0][3] += direction.x * depthOffset_;
                        mtx->m[1][3] += direction.y * depthOffset_;
                        mtx->m[2][3] += direction.z * depthOffset_;
                    } else {
                        mtx->m[0][3] -= direction.x * depthOffset_;
                        mtx->m[1][3] -= direction.y * depthOffset_;
                        mtx->m[2][3] -= direction.z * depthOffset_;
                    }
                } else {
                    mtx->m[2][3] += depthOffset_;
                }
                break;
            }

            case GX_ORTHOGRAPHIC:
                mtx->m[2][3] += depthOffset_;
                break;
            }
        }
        return *mtx;
    }

    const math::MTX34* GetProjMtx() const { return &projectionMtx_; }
    void SetProjMtx(const math::MTX34& mtx) { projectionMtx_ = mtx; }

    bool IsLightEnable() const { return hasLight_; }
    GXLightID GetLightMask() const { return lightMask_; }
    GXLightID GetAlphaLightMask() const { return alphaLightMask_; }
    bool IsSpotLight() const { return isSpotLight_; }

    void GetFog(GXFogType* type, float* start, float* end, float* near, float* far, GXColor* color) const {
        *type = fogType_;
        *start = fogStart_;
        *end = fogEnd_;
        *near = fogNear_;
        *far = fogFar_;
        *color = fogColor_;
    }

    void SetZOffset(float offset, const math::VEC3& origin) {
        depthOffset_ = offset;
        depthOffsetOrigin_ = origin;
    }

    const GXColor& GetChanMatColor() const { return materialColor_; }
    const GXColor& GetChanAmbColor() const { return ambientColor_; }

private:
    math::MTX34 viewMtx_;
    math::MTX34 projectionMtx_;
    bool hasLight_;
    GXLightID lightMask_;
    GXLightID alphaLightMask_;
    bool isSpotLight_;
    GXFogType fogType_;
    float fogStart_;
    float fogEnd_;
    float fogNear_;
    float fogFar_;
    GXColor fogColor_;
    float depthOffset_;
    math::VEC3 depthOffsetOrigin_;
    GXColor materialColor_;
    GXColor ambientColor_;
};

// In which order an effect draws its groups of particles
class DrawOrderBase {
public:
    DrawOrderBase() {}

    virtual void Add(Effect* effect, ParticleManager* manager) = 0;
    virtual void Remove(Effect* effect, ParticleManager* manager) = 0;
    virtual void Draw(Effect* effect, const DrawInfo& info) = 0;

    static ut::List* GetPMList(Effect* effect);
};

class DrawOrder : public DrawOrderBase {
public:
    virtual void Add(Effect* effect, ParticleManager* manager);
    virtual void Remove(Effect* effect, ParticleManager* manager);
    virtual void Draw(Effect* effect, const DrawInfo& info);
};

// Draws one type of particles
class DrawStrategy {
public:
    DrawStrategy() {}
    virtual ~DrawStrategy() {}

    virtual void Draw(const DrawInfo& info, ParticleManager* manager) = 0;
};

enum ParticleType {
    PARTICLE_POINT,
    PARTICLE_LINE,
    PARTICLE_FREE,
    PARTICLE_BILLBOARD,
    PARTICLE_DIRECTIONAL,
    PARTICLE_STRIPE,
    PARTICLE_SMOOTH_STRIPE,
};

class DrawStrategyBuilder {
public:
    virtual DrawStrategy* Create(u32 type);
};

} // namespace ef
} // namespace nw4r

#endif
