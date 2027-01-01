#include "nw4r/ef_drawstrategy.h"

namespace nw4r {
namespace ef {

static void DrawPoint(const math::VEC3& position, bool hasTexture);
static void GXPosition(const math::VEC3& position);

DrawPointStrategy::DrawPointStrategy() {}

void DrawPointStrategy::Draw(const DrawInfo& info, ParticleManager* manager) {
    InitGraphics(info, manager);

    int hasTexture;
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    hasTexture = textureCount_ > 0;

    math::MTX34 globalMtx;
    math::MTX34 positionMtx;
    manager->CalcGlobalMtx(&globalMtx);
    info.GetViewMtxCooked(&positionMtx);
    math::MTX34Mult(&positionMtx, &positionMtx, &globalMtx);
    GXLoadPosMtxImm(positionMtx, GX_PNMTX0);

    GetFirstDrawParticleFunc getFirst =
        GetGetFirstDrawParticleFunc(setting.flags & EmitterDrawSetting::DRAW_ORDER);
    GetNextDrawParticleFunc getNext = GetGetNextDrawParticleFunc(setting.flags & EmitterDrawSetting::DRAW_ORDER);

    u8 previous = 0;
    bool isFirst = true;
    for (Particle* particle = getFirst(manager); particle != NULL; particle = getNext(manager, particle)) {
        float sizeX = particle->Draw_GetSizeX();
        if (sizeX < EF_EPSILON) {
            continue;
        }

        u8 size = static_cast<u8>(6.0f * Min(42.5f, sizeX));
        if (size == 0) {
            continue;
        }

        if (previous != size) {
            previous = size;
            GXSetPointSize(size, GX_TO_ONE);
            SetupGP(particle, setting, info, isFirst, true);
        } else {
            SetupGP(particle, setting, info, isFirst, false);
        }
        isFirst = false;
        DrawPoint(particle->parameter.position, hasTexture);
    }
}

static void DrawPoint(const math::VEC3& position, bool hasTexture) {
    GXBegin(GX_POINTS, GX_VTXFMT0, 1);
    GXPosition(position);
    if (hasTexture) {
        GXTexCoord2f32(0.0f, 0.0f);
    }
    GXEnd();
}

static void GXPosition(const math::VEC3& position) {
    GXPosition3f32(position.x, position.y, position.z);
}

void DrawPointStrategy::InitGraphics(const DrawInfo& info, ParticleManager* manager) {
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    Initialize(manager, setting, info);

    GXEnableTexOffsets(GX_TEXCOORD0, GX_TRUE, GX_TRUE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    if (textureCount_ > 0) {
        GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    }
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetCurrentMtx(GX_PNMTX0);
}

} // namespace ef
} // namespace nw4r
