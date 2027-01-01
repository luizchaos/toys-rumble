#include "nw4r/ef_drawstrategy.h"

namespace nw4r {
namespace ef {

static void DrawPolygon(const math::VEC3& start, const math::VEC3& end, bool hasTexture);
static void GXPosition(const math::VEC3& position);

DrawLineStrategy::DrawLineStrategy() {}

// From each particle to where it came from
void DrawLineStrategy::Draw(const DrawInfo& info, ParticleManager* manager) {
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
        float sizeY = particle->Draw_GetSizeY();
        if (sizeY < EF_EPSILON) {
            continue;
        }

        math::VEC3 start = particle->parameter.position;
        math::VEC3 end;
        particle->GetMoveDir(&end);
        if (!Normalize(&end)) {
            continue;
        }
        end *= sizeY;
        math::VEC3Sub(&end, &start, &end);

        u8 width = static_cast<u8>(6.0f * Min(42.5f, sizeX));
        if (width == 0) {
            continue;
        }

        if (previous != width) {
            previous = width;
            GXSetLineWidth(width, GX_TO_ONE);
            SetupGP(particle, setting, info, isFirst, true);
        } else {
            SetupGP(particle, setting, info, isFirst, false);
        }
        isFirst = false;
        DrawPolygon(start, end, hasTexture);
    }
}

void DrawLineStrategy::InitGraphics(const DrawInfo& info, ParticleManager* manager) {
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

static void DrawPolygon(const math::VEC3& start, const math::VEC3& end, bool hasTexture) {
    GXBegin(GX_LINES, GX_VTXFMT0, 2);
    GXPosition(start);
    if (hasTexture) {
        GXTexCoord2f32(0.0f, 0.0f);
    }
    GXPosition(end);
    if (hasTexture) {
        GXTexCoord2f32(0.0f, 1.0f);
    }
    GXEnd();
}

static void GXPosition(const math::VEC3& position) {
    GXPosition3f32(position.x, position.y, position.z);
}

} // namespace ef
} // namespace nw4r
