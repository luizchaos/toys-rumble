#include "nw4r/ef_drawstrategy.h"

namespace nw4r {
namespace ef {

static math::MTX34 CalcLocalTransform(float pivotX, float pivotY, float sizeX, float sizeY,
                                      const math::MTX34& rotation);
static inline math::MTX34 CalcRotate(Particle* particle, u8 axis);

static u8 sFreeTextureCoords[] __attribute__((aligned(32))) = {0, 1, 0, 0, 1, 0, 1, 1};

static void GXPosition(const math::VEC3& position) {
    GXPosition3f32(position.x, position.y, position.z);
}

DrawFreeStrategy::DrawFreeStrategy() {}

void DrawQuad(const math::MTX34& mtx, const math::_VEC3* positions, int hasTexture) {
    math::VEC3 corner0;
    math::VEC3 corner1;
    math::VEC3 corner2;
    math::VEC3 corner3;
    math::VEC3TransformCoord(&corner0, &mtx, static_cast<const math::VEC3*>(&positions[0]));
    math::VEC3TransformCoord(&corner1, &mtx, static_cast<const math::VEC3*>(&positions[1]));
    math::VEC3TransformCoord(&corner2, &mtx, static_cast<const math::VEC3*>(&positions[2]));
    math::VEC3TransformCoord(&corner3, &mtx, static_cast<const math::VEC3*>(&positions[3]));

    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition(corner0);
    if (hasTexture & 1) {
        GXTexCoord1x8(0);
    }
    GXPosition(corner1);
    if (hasTexture & 1) {
        GXTexCoord1x8(1);
    }
    GXPosition(corner2);
    if (hasTexture & 1) {
        GXTexCoord1x8(2);
    }
    GXPosition(corner3);
    if (hasTexture & 1) {
        GXTexCoord1x8(3);
    }
    GXEnd();
}

// This part was compiled with less optimizations
#pragma push
#pragma opt_optimizecontrolflow off
#pragma opt_rebuildconditionals off
#pragma opt_generateconditionalassignments off
#pragma opt_common_subs off
#pragma opt_propagation off
void DrawFreeStrategy::Draw(const DrawInfo& info, ParticleManager* manager) {
    InitGraphics(info, manager);

    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    int hasTexture;
    if (textureCount_ > 0) {
        hasTexture = 1;
    } else {
        hasTexture = 0;
    }

    math::MTX34 globalMtx;
    math::MTX34 positionMtx;
    manager->CalcGlobalMtx(&globalMtx);
    info.GetViewMtxCooked(&positionMtx);
    math::MTX34Mult(&positionMtx, &positionMtx, &globalMtx);
    GXLoadPosMtxImm(positionMtx, GX_PNMTX0);

    float pivotX = setting.pivotX / 100.0f;
    float pivotY = setting.pivotY / 100.0f;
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

        math::MTX34 rotation = CalcRotate(particle, setting.axis);
        math::MTX34 mtx = CalcLocalTransform(pivotX, pivotY, sizeX, sizeY, rotation);
        mtx.m[0][3] += particle->parameter.position.x;
        mtx.m[1][3] += particle->parameter.position.y;
        mtx.m[2][3] += particle->parameter.position.z;

        static const math::_VEC3 sQuad[4] = {
            {-1.0f, -1.0f, 0.0f},
            {-1.0f, 1.0f, 0.0f},
            {1.0f, 1.0f, 0.0f},
            {1.0f, -1.0f, 0.0f},
        };
        DrawQuad(mtx, sQuad, hasTexture);
        if (setting.assist == EmitterDrawSetting::ASSIST_CROSS) {
            static const math::_VEC3 sCross[4] = {
                {0.0f, -1.0f, 1.0f},
                {0.0f, 1.0f, 1.0f},
                {0.0f, 1.0f, -1.0f},
                {0.0f, -1.0f, -1.0f},
            };
            DrawQuad(mtx, sCross, hasTexture);
        }
    }
}
#pragma pop

void DrawFreeStrategy::InitGraphics(const DrawInfo& info, ParticleManager* manager) {
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    Initialize(manager, setting, info);

    GXEnableTexOffsets(GX_TEXCOORD0, GX_TRUE, GX_TRUE);
    GXSetArray(GX_VA_TEX0, sFreeTextureCoords, 2);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    if (textureCount_ > 0) {
        GXSetVtxDesc(GX_VA_TEX0, GX_INDEX8);
    }
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U8, 0);
    GXSetCurrentMtx(GX_PNMTX0);
}

static math::MTX34 CalcLocalTransform(float pivotX, float pivotY, float sizeX, float sizeY,
                                      const math::MTX34& rotation) {
    float pivotSizeX = sizeX * pivotX;
    float pivotSizeY = sizeY * pivotY;
    // clang-format off
    return math::MTX34(
        rotation.m[0][0] * sizeX, rotation.m[0][1] * sizeY, rotation.m[0][2] * sizeX,
        -rotation.m[0][0] * pivotSizeX - rotation.m[0][1] * pivotSizeY + pivotX,
        rotation.m[1][0] * sizeX, rotation.m[1][1] * sizeY, rotation.m[1][2] * sizeX,
        -rotation.m[1][0] * pivotSizeX - rotation.m[1][1] * pivotSizeY + pivotY,
        rotation.m[2][0] * sizeX, rotation.m[2][1] * sizeY, rotation.m[2][2] * sizeX,
        -rotation.m[2][0] * pivotSizeX - rotation.m[2][1] * pivotSizeY);
    // clang-format on
}

static inline math::MTX34 CalcRotate(Particle* particle, u8 axis) {
    math::VEC3 rotation;
    particle->Draw_GetRotate(&rotation);
    float sinX, cosX;
    float sinY, cosY;
    float sinZ, cosZ;

    switch (axis) {
    case AXIS_X:
        PSSinCosRad(&sinX, &cosX, rotation.x);
        // clang-format off
        return math::MTX34(
            1.0f, 0.0f, 0.0f, 0.0f,
            0.0f, cosX, -sinX, 0.0f,
            0.0f, sinX, cosX, 0.0f);
        // clang-format on
    case AXIS_Y:
        PSSinCosRad(&sinY, &cosY, rotation.y);
        // clang-format off
        return math::MTX34(
            cosY, 0.0f, sinY, 0.0f,
            0.0f, 1.0f, 0.0f, 0.0f,
            -sinY, 0.0f, cosY, 0.0f);
        // clang-format on
    case AXIS_Z:
        PSSinCosRad(&sinZ, &cosZ, rotation.z);
        // clang-format off
        return math::MTX34(
            cosZ, -sinZ, 0.0f, 0.0f,
            sinZ, cosZ, 0.0f, 0.0f,
            0.0f, 0.0f, 1.0f, 0.0f);
        // clang-format on
    case AXIS_COUNT:
    default: {
        PSSinCosRad(&sinX, &cosX, rotation.x);
        PSSinCosRad(&sinY, &cosY, rotation.y);
        PSSinCosRad(&sinZ, &cosZ, rotation.z);
        float sinXsinY = sinX * sinY;
        float cosXsinY = cosX * sinY;
        // clang-format off
        return math::MTX34(
            cosY * cosZ, sinXsinY * cosZ - cosX * sinZ, cosXsinY * cosZ + sinX * sinZ, 0.0f,
            cosY * sinZ, sinXsinY * sinZ + cosX * cosZ, cosXsinY * sinZ - sinX * cosZ, 0.0f,
            -sinY, cosY * sinX, cosX * cosY, 0.0f);
        // clang-format on
    }
    }
}

} // namespace ef
} // namespace nw4r
