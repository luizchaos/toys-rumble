#include "nw4r/ef_drawstrategy.h"

namespace nw4r {
namespace ef {

static u8 sDirectionalTextureCoords[] __attribute__((aligned(32))) = {0, 1, 0, 0, 1, 0, 1, 1};

static inline void GXPosition(const math::VEC3& position) {
    GXPosition3f32(position.x, position.y, position.z);
}

DrawDirectionalStrategy::DrawDirectionalStrategy() {}

static void DrawQuad(const math::MTX34& mtx, const math::_VEC3* positions, int hasTexture) {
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

static void DrawQuad(const math::VEC3& center, const math::VEC3& diagonal0, const math::VEC3& diagonal1,
                     int hasTexture) {
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition(center - diagonal0);
    if (hasTexture & 1) {
        GXTexCoord1x8(0);
    }
    GXPosition(center - diagonal1);
    if (hasTexture & 1) {
        GXTexCoord1x8(1);
    }
    GXPosition(center + diagonal0);
    if (hasTexture & 1) {
        GXTexCoord1x8(2);
    }
    GXPosition(center + diagonal1);
    if (hasTexture & 1) {
        GXTexCoord1x8(3);
    }
    GXEnd();
}

void DrawDirectionalStrategy::Draw(const DrawInfo& info, ParticleManager* manager) {
    InitGraphics(info, manager);
    if ((manager->resource->GetEmitterDrawSetting()->option2 & 3) != 1) {
        DrawDirectional(info, manager);
    } else {
        DrawDirectionalBillboard(info, manager);
    }
}

static inline math::MTX34 CalcRotate(Particle* particle, u8 axis) {
    math::VEC3 rotation;
    particle->Draw_GetRotate(&rotation);
    float sinX = 0.0f, cosX = 1.0f;
    float sinY = 0.0f, cosY = 1.0f;
    float sinZ = 0.0f, cosZ = 1.0f;

    switch (axis) {
    case AXIS_X:
        if (rotation.x != 0.0f) {
            PSSinCosRad(&sinX, &cosX, -rotation.x);
        }
        // clang-format off
        return math::MTX34(
            1.0f, 0.0f, 0.0f, 0.0f,
            0.0f, cosX, -sinX, 0.0f,
            0.0f, sinX, cosX, 0.0f);
        // clang-format on
    case AXIS_Y:
        if (rotation.y != 0.0f) {
            PSSinCosRad(&sinY, &cosY, -rotation.y);
        }
        // clang-format off
        return math::MTX34(
            cosY, 0.0f, sinY, 0.0f,
            0.0f, 1.0f, 0.0f, 0.0f,
            -sinY, 0.0f, cosY, 0.0f);
        // clang-format on
    case AXIS_Z:
        if (rotation.z != 0.0f) {
            PSSinCosRad(&sinZ, &cosZ, -rotation.z);
        }
        // clang-format off
        return math::MTX34(
            cosZ, -sinZ, 0.0f, 0.0f,
            sinZ, cosZ, 0.0f, 0.0f,
            0.0f, 0.0f, 1.0f, 0.0f);
        // clang-format on
    case AXIS_COUNT:
    default: {
        if (rotation.x != 0.0f) {
            PSSinCosRad(&sinX, &cosX, -rotation.x);
        }
        if (rotation.y != 0.0f) {
            PSSinCosRad(&sinY, &cosY, -rotation.y);
        }
        if (rotation.z != 0.0f) {
            PSSinCosRad(&sinZ, &cosZ, -rotation.z);
        }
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

static inline math::MTX34 CalcLocalTransform(u8 plane, float pivotX, float pivotY, float sizeX, float sizeY,
                                             float stretch, const math::MTX34& rotation) {
    switch (plane) {
    case 0: { // XY
        float pivotSizeX = sizeX * pivotX;
        float stretchedY = sizeY * stretch;
        float pivotSizeY = sizeY * (pivotY + stretch - 1.0f);
        // clang-format off
        return math::MTX34(
            rotation.m[0][0] * sizeX, rotation.m[0][1] * stretchedY, rotation.m[0][2] * sizeX,
            pivotX + (-rotation.m[0][0] * pivotSizeX - rotation.m[0][1] * pivotSizeY),
            rotation.m[1][0] * sizeX, rotation.m[1][1] * stretchedY, rotation.m[1][2] * sizeX,
            pivotY + (-rotation.m[1][0] * pivotSizeX - rotation.m[1][1] * pivotSizeY),
            rotation.m[2][0] * sizeX, rotation.m[2][1] * stretchedY, rotation.m[2][2] * sizeX,
            -rotation.m[2][0] * pivotSizeX - rotation.m[2][1] * pivotSizeY);
        // clang-format on
    }
    case 1: // XZ
    default: {
        float pivotSizeX = sizeX * pivotX;
        float pivotSizeY = sizeY * pivotY;
        // clang-format off
        return math::MTX34(
            rotation.m[0][0] * sizeX, rotation.m[0][2] * sizeY, rotation.m[0][1] * sizeX,
            pivotX + (-rotation.m[0][0] * pivotSizeX - rotation.m[0][2] * pivotSizeY),
            rotation.m[1][0] * sizeX, rotation.m[1][2] * sizeY, rotation.m[1][1] * sizeX,
            -rotation.m[1][0] * pivotSizeX - rotation.m[1][2] * pivotSizeY,
            rotation.m[2][0] * sizeX, rotation.m[2][2] * sizeY, rotation.m[2][1] * sizeX,
            (-rotation.m[2][0] * pivotSizeX - rotation.m[2][2] * pivotSizeY) - pivotY);
        // clang-format on
    }
    }
}

// This part was compiled with less optimizations
#pragma push
#pragma opt_optimizecontrolflow off
#pragma opt_rebuildconditionals off
#pragma opt_generateconditionalassignments off
#pragma opt_common_subs off
#pragma opt_propagation off
#pragma opt_dead_assignments off
void DrawDirectionalStrategy::DrawDirectional(const DrawInfo& info, ParticleManager* manager) {
    InitGraphics(info, manager);

    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    math::MTX34 viewMtx;
    info.GetViewMtxCooked(&viewMtx);
    AheadContext context(viewMtx, manager);
    CalcAheadFunc calcAhead = GetCalcAheadFunc(manager);

    int hasTexture;
    if (textureCount_ > 0) {
        hasTexture = 1;
    } else {
        hasTexture = 0;
    }

    math::VEC3 emitterAxisY;
    math::VEC3 emitterAxisZ;
    if (setting.ahead == EmitterDrawSetting::AHEAD_7) {
        math::MTX34 positionMtx;
        const math::MTX34& managerMtx = context.common.managerMtx;
        math::MTX34Mult(&positionMtx, &viewMtx, &managerMtx);
        GXLoadPosMtxImm(positionMtx, GX_PNMTX0);

        const math::MTX34& inverse = context.common.inverseManagerMtx;
        emitterAxisY = math::VEC3(inverse.m[0][1], inverse.m[1][1], inverse.m[2][1]);
        emitterAxisZ = math::VEC3(inverse.m[0][2], inverse.m[1][2], inverse.m[2][2]);
        Normalize(&emitterAxisZ);
    } else {
        math::MTX34 positionMtx;
        const math::MTX34& managerMtx = context.common.managerMtx;
        math::MTX34Mult(&positionMtx, &viewMtx, &managerMtx);
        GXLoadPosMtxImm(positionMtx, GX_PNMTX0);

        math::MTX34 emitterMtx;
        manager->emitter->CalcGlobalMtx(&emitterMtx);
        math::MTX34Mult(&emitterMtx, &context.common.inverseManagerMtx, &emitterMtx);
        emitterAxisY = math::VEC3(emitterMtx.m[0][1], emitterMtx.m[1][1], emitterMtx.m[2][1]);
        emitterAxisZ = math::VEC3(emitterMtx.m[0][2], emitterMtx.m[1][2], emitterMtx.m[2][2]);
        Normalize(&emitterAxisZ);
    }

    for (Particle* particle = GetYoungestParticle(manager); particle != NULL && particle->previousAxis.x > 1.0f;
         particle = GetElderParticle(manager, particle)) {
        particle->previousAxis = emitterAxisY;
    }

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

        float stretch = 1.0f;
        if (setting.option0 != 0) {
            math::VEC3 move;
            particle->GetMoveDir(&move);
            stretch += 0.5f * math::FSqrt(math::VEC3Dot(&move, &move)) / sizeY;
        }
        SetupGP(particle, setting, info, isFirst, false);
        isFirst = false;

        math::MTX34 rotation = CalcRotate(particle, setting.axis);
        math::MTX34 localMtx =
            CalcLocalTransform(setting.option1, pivotX, pivotY, sizeX, sizeY, stretch, rotation);

        math::VEC3 axisX;
        math::VEC3 axisY;
        math::VEC3 axisZ;
        calcAhead(&axisY, &context, particle);
        math::VEC3Cross(&axisZ, &particle->previousAxis, &axisY);
        if (!Normalize(&axisZ)) {
            axisZ = emitterAxisZ;
        }
        math::VEC3Cross(&axisX, &axisY, &axisZ);
        particle->previousAxis = axisX;

        math::VEC3 position = particle->parameter.position;
        // clang-format off
        math::MTX34 directionMtx(
            axisX.x, axisY.x, axisZ.x, position.x,
            axisX.y, axisY.y, axisZ.y, position.y,
            axisX.z, axisY.z, axisZ.z, position.z);
        // clang-format on
        math::MTX34 mtx;
        math::MTX34Mult(&mtx, &directionMtx, &localMtx);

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

// The particle turns around its direction, to look to the camera
void DrawDirectionalStrategy::DrawDirectionalBillboard(const DrawInfo& info, ParticleManager* manager) {
    InitGraphics(info, manager);

    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    math::MTX34 viewMtx;
    info.GetViewMtxCooked(&viewMtx);
    AheadContext context(viewMtx, manager);
    CalcAheadFunc calcAhead = GetCalcAheadFunc(manager);
    int hasTexture = textureCount_ != 0;

    math::MTX34 positionMtx;
    math::MTX34 managerMtx;
    manager->CalcGlobalMtx(&managerMtx);
    math::MTX34Mult(&positionMtx, &viewMtx, &managerMtx);
    GXLoadPosMtxImm(mIdentityMtx, GX_PNMTX0);
    float scaleX = MTXColLen(&positionMtx, 0);
    float scaleY = MTXColLen(&positionMtx, 1);
    float scaleZ = MTXColLen(&positionMtx, 2);

    for (Particle* particle = GetYoungestParticle(manager); particle != NULL && particle->previousAxis.x > 1.0f;
         particle = GetElderParticle(manager, particle)) {
        particle->previousAxis = mZeroVec;
    }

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

        float stretch = 1.0f;
        if (setting.option0 != 0) {
            math::VEC3 move;
            particle->GetMoveDir(&move);
            stretch += 0.5f * math::FSqrt(math::VEC3Dot(&move, &move)) / sizeY;
        }
        SetupGP(particle, setting, info, isFirst, false);
        isFirst = false;

        math::MTX34 rotation = CalcRotate(particle, setting.axis);
        math::MTX34 localMtx =
            CalcLocalTransform(setting.option1, pivotX, pivotY, sizeX, sizeY, stretch, rotation);

        math::VEC3 axisX;
        math::VEC3 axisY;
        math::VEC3 axisZ;
        math::VEC3 ahead;
        calcAhead(&ahead, &context, particle);
        math::VEC3TransformNormal(&ahead, &positionMtx, &ahead);
        axisY = ahead;
        Normalize(&axisY);
        axisX = math::VEC3(ahead.y, -ahead.x, 0.0f);
        if (Normalize(&axisX)) {
            axisZ = math::VEC3(-ahead.x * ahead.z, -ahead.y * ahead.z, ahead.x * ahead.x + ahead.y * ahead.y);
        } else {
            math::VEC3Cross(&axisX, &ahead, &particle->previousAxis);
            if (!Normalize(&axisX)) {
                axisX = mXUnitVec;
            }
            math::VEC3Cross(&axisZ, &axisX, &ahead);
        }
        Normalize(&axisZ);
        particle->previousAxis = axisZ;

        math::VEC3 position;
        math::VEC3TransformCoord(&position, &positionMtx, &particle->parameter.position);
        // clang-format off
        math::MTX34 directionMtx(
            scaleX * axisX.x, scaleY * axisY.x, scaleZ * axisZ.x, position.x,
            scaleX * axisX.y, scaleY * axisY.y, scaleZ * axisZ.y, position.y,
            scaleX * axisX.z, scaleY * axisY.z, scaleZ * axisZ.z, position.z);
        // clang-format on
        math::MTX34 mtx;
        math::MTX34Mult(&mtx, &directionMtx, &localMtx);

        math::VEC3 center(mtx.m[0][3], mtx.m[1][3], mtx.m[2][3]);
        math::VEC3 diagonal0(mtx.m[0][0] + mtx.m[0][1], mtx.m[1][0] + mtx.m[1][1],
                             mtx.m[2][0] + mtx.m[2][1]);
        math::VEC3 diagonal1(mtx.m[0][0] - mtx.m[0][1], mtx.m[1][0] - mtx.m[1][1],
                             mtx.m[2][0] - mtx.m[2][1]);
        DrawQuad(center, diagonal0, diagonal1, hasTexture);
        if (setting.assist == EmitterDrawSetting::ASSIST_CROSS) {
            math::VEC3 diagonal2(mtx.m[0][1] + mtx.m[0][2], mtx.m[1][1] + mtx.m[1][2],
                                 mtx.m[2][1] + mtx.m[2][2]);
            math::VEC3 diagonal3(mtx.m[0][1] - mtx.m[0][2], mtx.m[1][1] - mtx.m[1][2],
                                 mtx.m[2][1] - mtx.m[2][2]);
            DrawQuad(center, diagonal2, diagonal3, hasTexture);
        }
    }
}

void DrawDirectionalStrategy::InitGraphics(const DrawInfo& info, ParticleManager* manager) {
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    Initialize(manager, setting, info);

    GXEnableTexOffsets(GX_TEXCOORD0, GX_TRUE, GX_TRUE);
    GXSetArray(GX_VA_TEX0, sDirectionalTextureCoords, 2);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    if (textureCount_ > 0) {
        GXSetVtxDesc(GX_VA_TEX0, GX_INDEX8);
    }
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U8, 0);
    GXSetCurrentMtx(GX_PNMTX0);
}

DrawStrategyImpl::CalcAheadFunc DrawDirectionalStrategy::GetCalcAheadFunc(ParticleManager* manager) {
    switch (manager->resource->GetEmitterDesc()->drawSetting.ahead) {
    case EmitterDrawSetting::AHEAD_SPEED:
        return CalcAhead_Speed;
    case EmitterDrawSetting::AHEAD_EMITTER_CENTER:
        return CalcAhead_EmitterCenter;
    case EmitterDrawSetting::AHEAD_EMITTER_DESIGN:
        return CalcAhead_EmitterDesign;
    case EmitterDrawSetting::AHEAD_PARTICLE:
        return CalcAhead_Particle;
    case EmitterDrawSetting::AHEAD_NONE:
    case EmitterDrawSetting::AHEAD_7:
        return CalcAhead_NoDesign;
    case EmitterDrawSetting::AHEAD_STRIPE_PARTICLE_BOTH:
        return CalcAhead_ParticleBoth;
    default:
        return CalcAhead_Speed;
    }
}

} // namespace ef
} // namespace nw4r
