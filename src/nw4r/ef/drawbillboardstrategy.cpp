#include "nw4r/ef_drawstrategy.h"

namespace nw4r {
namespace ef {

static u8 sBillboardTextureCoords[] __attribute__((aligned(32))) = {0, 1, 0, 0, 1, 0, 1, 1};

static inline void GXPosition(const math::VEC3& position) {
    GXPosition3f32(position.x, position.y, position.z);
}

static inline void DispPolygon(const math::VEC3& center, const math::VEC3& diagonal0, const math::VEC3& diagonal1,
                               int hasTexture) {
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition(center - diagonal0);
    if (hasTexture) {
        GXTexCoord1x8(0);
    }
    GXPosition(center - diagonal1);
    if (hasTexture) {
        GXTexCoord1x8(1);
    }
    GXPosition(center + diagonal0);
    if (hasTexture) {
        GXTexCoord1x8(2);
    }
    GXPosition(center + diagonal1);
    if (hasTexture) {
        GXTexCoord1x8(3);
    }
    GXEnd();
}

static inline void DispPolygon(const math::VEC3* corners, int hasTexture) {
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition(corners[0]);
    if (hasTexture) {
        GXTexCoord1x8(0);
    }
    GXPosition(corners[1]);
    if (hasTexture) {
        GXTexCoord1x8(1);
    }
    GXPosition(corners[2]);
    if (hasTexture) {
        GXTexCoord1x8(2);
    }
    GXPosition(corners[3]);
    if (hasTexture) {
        GXTexCoord1x8(3);
    }
    GXEnd();
}

// The corners of a square without rotation
static inline void CalcNormalPolygon(register math::VEC3* corners, register const Particle* particle,
                                     register const math::MTX34* mtx, register const math::VEC2* pivot,
                                     register float scaleX, register float scaleY, register float cos,
                                     register float sin, register float sizeX, register float sizeY) {
    register float work0, work1, work2, work3, work4, work5, work6, work7;
    // clang-format off
    asm {
        psq_l f0, Particle.parameter.position.x(particle), 0, 0
        psq_l f2, 0x00(mtx), 0, 0
        psq_l f1, Particle.parameter.position.z(particle), 1, 0
        ps_mul f4, f2, f0
        psq_l f3, 0x08(mtx), 0, 0
        ps_madd f5, f3, f1, f4
        psq_l f8, 0x10(mtx), 0, 0
        ps_sum0 f6, f5, f6, f5
        psq_l f9, 0x18(mtx), 0, 0
        ps_mul f10, f8, f0
        ps_madd f11, f9, f1, f10
        psq_l f2, 0x20(mtx), 0, 0
        ps_sum0 f12, f11, f12, f11
        psq_l f3, 0x28(mtx), 0, 0
        ps_mul f4, f2, f0
        ps_merge00 work2, f6, f12
        ps_madd f5, f3, f1, f4
        ps_merge00 work1, sin, cos
        ps_merge00 work0, sizeX, sizeY
        ps_muls0 work5, work1, scaleX
        ps_merge10 work5, work5, work5
        ps_muls0 work4, work1, scaleY
        ps_neg work3, work4
        ps_merge01 work4, work4, work3
        psq_l work1, 0(pivot), 0, 0
        ps_nmsub work6, work0, work1, work1
        ps_madds0 work3, work5, work6, work2
        ps_madds1 work7, work4, work6, work3
        ps_muls0 work1, work5, work0
        ps_muls1 work0, work4, work0
        ps_add work2, work1, work0
        ps_neg work0, work0
        ps_add work1, work1, work0
        ps_sum0 work0, f5, f6, f5
        psq_st work0, 0x08(corners), 1, 0
        psq_st work0, 0x14(corners), 1, 0
        psq_st work0, 0x20(corners), 1, 0
        psq_st work0, 0x2C(corners), 1, 0
        ps_sub work3, work7, work1
        psq_st work3, 0x00(corners), 0, 0
        ps_sub work3, work7, work2
        psq_st work3, 0x0C(corners), 0, 0
        ps_add work3, work7, work1
        psq_st work3, 0x18(corners), 0, 0
        ps_add work3, work7, work2
        psq_st work3, 0x24(corners), 0, 0
    }
    // clang-format on
}

static inline void DispParticle_Normal(Particle* particle, const math::MTX34& mtx, float scaleX, float scaleY,
                                       float cos, float sin, float sizeX, float sizeY, const math::VEC2& pivot,
                                       int hasTexture) {
    math::VEC3 corners[4];
    math::VEC3* firstCorner = corners;
    math::VEC3 rotation;
    particle->Draw_GetRotate(&rotation);

    if (rotation.z != 0.0f) {
        math::VEC3 position;
        math::VEC3 center;
        math::VEC3 diagonal0;
        math::VEC3 diagonal1;
        math::VEC3TransformCoord(&position, &mtx, &particle->parameter.position);

        float pivotX = pivot.x;
        float pivotY = pivot.y;
        float scaleXcos = scaleX * cos;
        float scaleXsin = scaleX * sin;
        float scaleYcos = scaleY * cos;
        float scaleYsin = scaleY * sin;

        float turnCos, turnSin;
        PSSinCosRad(&turnSin, &turnCos, -rotation.z);
        float cosX = turnCos * sizeX;
        float sinX = turnSin * sizeX;
        float cosY = turnCos * sizeY;
        float sinY = turnSin * sizeY;

        float offsetX = pivotX - cosX * pivotX - sinY * pivotY;
        float offsetY = pivotY + sinX * pivotX - cosY * pivotY;
        center.x = position.x + (scaleXcos * offsetX + scaleYsin * offsetY);
        center.y = position.y + (scaleXsin * offsetX - scaleYcos * offsetY);
        center.z = position.z;

        float xCosCosX = scaleXcos * cosX;
        float xCosSinY = scaleXcos * sinY;
        float ySinSinX = scaleYsin * sinX;
        float ySinCosY = scaleYsin * cosY;
        float xSinCosX = scaleXsin * cosX;
        float xSinSinY = scaleXsin * sinY;
        float yCosSinX = scaleYcos * sinX;
        float yCosCosY = scaleYcos * cosY;
        diagonal0.x = xCosCosX - xCosSinY - ySinSinX - ySinCosY;
        diagonal0.y = yCosCosY + (yCosSinX + (xSinCosX - xSinSinY));
        diagonal0.z = 0.0f;
        diagonal1.x = ySinCosY + (xCosCosX + xCosSinY - ySinSinX);
        diagonal1.y = (yCosSinX + (xSinCosX + xSinSinY)) - yCosCosY;
        diagonal1.z = 0.0f;
        DispPolygon(center, diagonal0, diagonal1, hasTexture);
    } else {
        CalcNormalPolygon(firstCorner, particle, &mtx, &pivot, scaleX, scaleY, cos, sin, sizeX, sizeY);
        DispPolygon(firstCorner, hasTexture);
    }
}

// Turns only around the Y axis
static inline void DispParticle_YBillboard(Particle* particle, const math::MTX34& mtx, float scaleX, float scaleY,
                                           float cos, float sin, float sizeX, float sizeY, const math::VEC2& pivot,
                                           int hasTexture) {
    math::VEC3 rotation;
    particle->Draw_GetRotate(&rotation);
    math::VEC3 position;
    math::VEC3TransformCoord(&position, &mtx, &particle->parameter.position);

    float scaleYsin = scaleY * sin;
    float scaleYcos = scaleY * cos;
    float pivotX = pivot.x;
    float pivotY = pivot.y;
    math::VEC3 center;
    math::VEC3 diagonal0;
    math::VEC3 diagonal1;

    if (rotation.z != 0.0f) {
        float turnSin, turnCos;
        PSSinCosRad(&turnSin, &turnCos, -rotation.z);
        float cosX = turnCos * sizeX;
        float sinX = turnSin * sizeX;
        float cosY = turnCos * sizeY;
        float sinY = turnSin * sizeY;

        float offsetY = -pivotY - sinX * pivotX + cosY * pivotY;
        float offsetX = pivotX - cosX * pivotX - sinY * pivotY;
        center.x = position.x + scaleX * offsetX;
        center.y = position.y + scaleYsin * offsetY;
        center.z = position.z + scaleYcos * offsetY;
        diagonal0.x = scaleX * (cosX - sinY);
        diagonal0.y = scaleYsin * (sinX + cosY);
        diagonal0.z = scaleYcos * (sinX + cosY);
        diagonal1.x = scaleX * (cosX + sinY);
        diagonal1.y = scaleYsin * (sinX - cosY);
        diagonal1.z = scaleYcos * (sinX - cosY);
    } else {
        center.x = position.x + scaleX * (pivotX - pivotX * sizeX);
        center.y = position.y + scaleYsin * (pivotY * sizeY - pivotY);
        center.z = position.z + scaleYcos * (pivotY * sizeY - pivotY);
        diagonal0.x = scaleX * sizeX;
        diagonal0.y = scaleYsin * sizeY;
        diagonal0.z = scaleYcos * sizeY;
        diagonal1.x = scaleX * sizeX;
        diagonal1.y = -scaleYsin * sizeY;
        diagonal1.z = -scaleYcos * sizeY;
    }
    DispPolygon(center, diagonal0, diagonal1, hasTexture);
}

static inline void DispParticle_Directional(Particle* particle, const math::MTX34& mtx, float scaleX, float scaleY,
                                            float cos, float sin, float sizeX, float sizeY, float stretch,
                                            const math::VEC2& pivot, int hasTexture) {
    math::VEC3 position;
    math::VEC3TransformCoord(&position, &mtx, &particle->parameter.position);

    float pivotX = pivot.x;
    float pivotY = pivot.y;
    float scaleXcos = scaleX * cos;
    float scaleXsin = scaleX * sin;
    float scaleYcos = scaleY * cos;
    float scaleYsin = scaleY * sin;
    float offsetX = pivotX - sizeX * pivotX;
    float offsetY = sizeY * (stretch + pivotY - 1.0f) - pivotY;
    math::VEC3 center(position.x + (scaleXcos * offsetX + scaleYsin * offsetY),
                      position.y + (scaleXsin * offsetX - scaleYcos * offsetY), position.z);

    float cosX = scaleXcos * sizeX;
    float sinX = scaleXsin * sizeX;
    float sinY = stretch * (scaleYsin * sizeY);
    float cosY = stretch * (scaleYcos * sizeY);
    math::VEC3 diagonal0(cosX - sinY, sinX + cosY, 0.0f);
    math::VEC3 diagonal1(cosX + sinY, sinX - cosY, 0.0f);
    DispPolygon(center, diagonal0, diagonal1, hasTexture);
}

DrawBillboardStrategy::DrawBillboardStrategy() {}

void DrawBillboardStrategy::Draw(const DrawInfo& info, ParticleManager* manager) {
    switch (manager->resource->GetEmitterDrawSetting()->assist) {
    case EmitterDrawSetting::ASSIST_BILLBOARD_NORMAL:
    case EmitterDrawSetting::ASSIST_BILLBOARD_NO_ROLL:
        DrawNormalBillboard(info, manager);
        break;
    case EmitterDrawSetting::ASSIST_BILLBOARD_Y:
        DrawYBillboard(info, manager);
        break;
    case EmitterDrawSetting::ASSIST_BILLBOARD_DIRECTIONAL:
        DrawDirectionalBillboard(info, manager);
        break;
    }
}

void DrawBillboardStrategy::DrawNormalBillboard(const DrawInfo& info, ParticleManager* manager) {
    math::MTX34 viewMtx;
    info.GetViewMtxCooked(&viewMtx);
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    InitGraphics(info, manager);

    bool hasTexture = textureCount_ > 0;
    math::VEC2 pivot;
    pivot.x = setting.pivotX / 100.0f;
    pivot.y = setting.pivotY / 100.0f;

    math::MTX34 mtx;
    manager->CalcGlobalMtx(&mtx);
    math::MTX34Mult(&mtx, &viewMtx, &mtx);
    float scaleX = MTXColLen(&mtx, 0);
    float scaleY = MTXColLen(&mtx, 1);

    float cos, sin;
    float length = math::FSqrt(viewMtx.m[0][1] * viewMtx.m[0][1] + viewMtx.m[1][1] * viewMtx.m[1][1]);
    if (setting.assist == EmitterDrawSetting::ASSIST_BILLBOARD_NO_ROLL || length == 0.0f) {
        sin = 0.0f;
        cos = 1.0f;
    } else {
        float inverse = math::FInv(length);
        sin = -viewMtx.m[0][1] * inverse;
        cos = viewMtx.m[1][1] * inverse;
    }

    GetFirstDrawParticleFunc getFirst =
        GetGetFirstDrawParticleFunc(setting.flags & EmitterDrawSetting::DRAW_ORDER);
    GetNextDrawParticleFunc getNext = GetGetNextDrawParticleFunc(setting.flags & EmitterDrawSetting::DRAW_ORDER);

    bool isFirst = true;
    for (Particle* particle = getFirst(manager); particle != NULL; particle = getNext(manager, particle)) {
        float sizeX = particle->Draw_GetSizeX();
        if (sizeX < EF_EPSILON) {
            continue;
        }
        float sizeY = particle->Draw_GetSizeY();
        if (sizeY < EF_EPSILON) {
            continue;
        }
        SetupGP(particle, setting, info, isFirst, false);
        isFirst = false;
        DispParticle_Normal(particle, mtx, scaleX, scaleY, cos, sin, sizeX, sizeY, pivot, hasTexture);
    }
}

void DrawBillboardStrategy::DrawYBillboard(const DrawInfo& info, ParticleManager* manager) {
    math::MTX34 viewMtx;
    info.GetViewMtxCooked(&viewMtx);
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    InitGraphics(info, manager);

    bool hasTexture = textureCount_ > 0;
    math::VEC2 pivot(setting.pivotX / 100.0f, setting.pivotY / 100.0f);

    math::MTX34 mtx;
    manager->CalcGlobalMtx(&mtx);
    math::MTX34Mult(&mtx, &viewMtx, &mtx);
    float scaleX = MTXColLen(&mtx, 0);
    float scaleY = MTXColLen(&mtx, 1);

    float sin, cos;
    float length = math::FSqrt(viewMtx.m[1][1] * viewMtx.m[1][1] + viewMtx.m[2][1] * viewMtx.m[2][1]);
    if (length == 0.0f) {
        sin = 0.0f;
        cos = 1.0f;
    } else {
        float inverse = math::FInv(length);
        cos = viewMtx.m[2][1] * inverse;
        sin = viewMtx.m[1][1] * inverse;
    }

    GetFirstDrawParticleFunc getFirst =
        GetGetFirstDrawParticleFunc(setting.flags & EmitterDrawSetting::DRAW_ORDER);
    GetNextDrawParticleFunc getNext = GetGetNextDrawParticleFunc(setting.flags & EmitterDrawSetting::DRAW_ORDER);

    bool isFirst = true;
    for (Particle* particle = getFirst(manager); particle != NULL; particle = getNext(manager, particle)) {
        if (particle->GetLifeStatus() != ReferencedObject::LIFE_ACTIVE) {
            continue;
        }
        float sizeX = particle->Draw_GetSizeX();
        if (sizeX < EF_EPSILON) {
            continue;
        }
        float sizeY = particle->Draw_GetSizeY();
        if (sizeY < EF_EPSILON) {
            continue;
        }
        SetupGP(particle, setting, info, isFirst, false);
        isFirst = false;
        DispParticle_YBillboard(particle, mtx, scaleX, scaleY, cos, sin, sizeX, sizeY, pivot, hasTexture);
    }
}

void DrawBillboardStrategy::DrawDirectionalBillboard(const DrawInfo& info, ParticleManager* manager) {
    math::MTX34 viewMtx;
    info.GetViewMtxCooked(&viewMtx);
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    InitGraphics(info, manager);

    int hasTexture = textureCount_ > 0;
    math::VEC2 pivot;
    pivot.x = setting.pivotX / 100.0f;
    pivot.y = setting.pivotY / 100.0f;

    math::MTX34 mtx;
    manager->CalcGlobalMtx(&mtx);
    math::MTX34Mult(&mtx, &viewMtx, &mtx);
    float scaleX = MTXColLen(&mtx, 0);
    float scaleY = MTXColLen(&mtx, 1);
    AheadContext context(viewMtx, manager);
    CalcAheadFunc calcAhead = GetCalcAheadFunc(manager);

    GetFirstDrawParticleFunc getFirst =
        GetGetFirstDrawParticleFunc(setting.flags & EmitterDrawSetting::DRAW_ORDER);
    GetNextDrawParticleFunc getNext = GetGetNextDrawParticleFunc(setting.flags & EmitterDrawSetting::DRAW_ORDER);

    bool isFirst = true;
    for (Particle* particle = getFirst(manager); particle != NULL; particle = getNext(manager, particle)) {
        if (particle->GetLifeStatus() != ReferencedObject::LIFE_ACTIVE) {
            continue;
        }
        float sizeX = particle->Draw_GetSizeX();
        if (sizeX < EF_EPSILON) {
            continue;
        }
        float sizeY = particle->Draw_GetSizeY();
        if (sizeY < EF_EPSILON) {
            continue;
        }
        SetupGP(particle, setting, info, isFirst, false);
        isFirst = false;

        math::VEC3 direction;
        calcAhead(&direction, &context, particle);
        math::VEC3TransformNormal(&direction, &mtx, &direction);

        float cos, sin;
        float length = math::FSqrt(direction.x * direction.x + direction.y * direction.y);
        if (length == 0.0f) {
            sin = 0.0f;
            cos = 1.0f;
        } else {
            float inverse = math::FInv(length);
            sin = -direction.x * inverse;
            cos = direction.y * inverse;
        }

        float stretch = 1.0f;
        if (setting.option0 != 0) {
            math::VEC3 move;
            particle->GetMoveDir(&move);
            stretch += 0.5f * math::FSqrt(math::VEC3Dot(&move, &move)) / sizeY;
        }
        DispParticle_Directional(particle, mtx, scaleX, scaleY, cos, sin, sizeX, sizeY, stretch, pivot, hasTexture);
    }
}

void DrawBillboardStrategy::InitGraphics(const DrawInfo& info, ParticleManager* manager) {
    ((void)0); // A check of the debug library was here, and it counts for the inlining
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    Initialize(manager, setting, info);

    GXEnableTexOffsets(GX_TEXCOORD0, GX_TRUE, GX_TRUE);
    GXSetArray(GX_VA_TEX0, sBillboardTextureCoords, 2);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    if (textureCount_ > 0) {
        GXSetVtxDesc(GX_VA_TEX0, GX_INDEX8);
    }
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U8, 0);

    math::MTX34 identity;
    math::MTX34Identity(&identity);
    GXLoadPosMtxImm(identity, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
}

DrawStrategyImpl::CalcAheadFunc DrawBillboardStrategy::GetCalcAheadFunc(ParticleManager* manager) {
    switch (manager->resource->GetEmitterDrawSetting()->ahead) {
    case EmitterDrawSetting::AHEAD_SPEED:
        return CalcAhead_Speed;
    case EmitterDrawSetting::AHEAD_EMITTER_CENTER:
        return CalcAhead_EmitterCenter;
    case EmitterDrawSetting::AHEAD_EMITTER_DESIGN:
        return CalcAhead_EmitterDesign;
    case EmitterDrawSetting::AHEAD_PARTICLE:
        return CalcAhead_Particle;
    case EmitterDrawSetting::AHEAD_PARTICLE_BOTH:
        return CalcAhead_ParticleBoth;
    default:
        return CalcAhead_Speed;
    }
}

} // namespace ef
} // namespace nw4r
