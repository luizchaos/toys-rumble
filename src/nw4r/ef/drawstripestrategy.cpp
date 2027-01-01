#include "nw4r/ef_drawstrategy.h"

namespace nw4r {
namespace ef {

static inline void GXPosition(const math::VEC3& position) {
    GXPosition3f32(position.x, position.y, position.z);
}

static inline void DrawVertexPair(const math::VEC3& right, const math::VEC3& left, float textureT, int flags) {
    GXPosition(right);
    if (flags & DrawStripeStrategy::DRAW_TEXTURE) {
        GXTexCoord2f32(1.0f, textureT);
    }
    GXPosition(left);
    if (flags & DrawStripeStrategy::DRAW_TEXTURE) {
        GXTexCoord2f32(0.0f, textureT);
    }
}

DrawStripeStrategy::DrawStripeStrategy() {}

inline math::MTX34 DrawStripeStrategy::CalcAxisMtx(AheadContextStripe* context, int flags, Particle* particle,
                                                   const math::VEC3& direction, const math::VEC3& position) {
    math::VEC3 axisX;
    math::VEC3 axisZ;
    if (!(flags & DRAW_TO_CAMERA)) {
        math::VEC3Cross(&axisX, &direction, &particle->previousAxis);
    } else {
        math::VEC3Cross(&axisX, &direction, &context->viewAxisZ);
    }
    if (!Normalize(&axisX)) {
        axisX = context->emitterAxisX;
    }
    math::VEC3Cross(&axisZ, &axisX, &direction);
    Normalize(&axisZ);
    particle->previousAxis = axisZ;

    // clang-format off
    return math::MTX34(
        axisX.x, direction.x, axisZ.x, position.x,
        axisX.y, direction.y, axisZ.y, position.y,
        axisX.z, direction.z, axisZ.z, position.z);
    // clang-format on
}

inline math::MTX34 DrawStripeStrategy::CalcRotateMtx(Particle* particle, float pivot) {
    math::VEC3 rotation;
    particle->Draw_GetRotate(&rotation);
    float size = particle->Draw_GetSizeX();
    float cos, sin;
    PSSinCosRad(&sin, &cos, rotation.y);
    sin *= size;
    cos *= size;

    // clang-format off
    return math::MTX34(
        cos, 0.0f, -sin, pivot - cos * pivot,
        0.0f, 1.0f, 0.0f, 0.0f,
        sin, 0.0f, cos, -sin * pivot);
    // clang-format on
}

inline void DrawStripeStrategy::DrawParticle(AheadContextStripe* context, int flags, Particle* particle,
                                             CalcAheadStripeFunc calcAhead, const math::VEC3& position,
                                             const math::VEC3& right, const math::VEC3& left, float pivot,
                                             float textureT) {
    if (particle == NULL) {
        particle = GetYoungestDrawParticle(context->common.manager);
    }

    math::MTX34 mtx;
    math::VEC3 direction;
    math::VEC3 rightCorner;
    math::VEC3 leftCorner;
    calcAhead(&direction, context, particle);
    math::MTX34 axisMtx = CalcAxisMtx(context, flags, particle, direction, position);
    math::MTX34 localMtx = CalcRotateMtx(particle, pivot);
    math::MTX34Mult(&mtx, &axisMtx, &localMtx);
    math::VEC3Transform(&rightCorner, &mtx, &right);
    math::VEC3Transform(&leftCorner, &mtx, &left);
    DrawVertexPair(rightCorner, leftCorner, textureT, flags);
}

void DrawStripeStrategy::DrawStripe(AheadContextStripe* context, int flags, const math::VEC3& right,
                                    const math::VEC3& left) {
    ParticleManager* manager = context->common.manager;
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    CalcAheadStripeFunc calcAhead = reinterpret_cast<CalcAheadStripeFunc>(GetCalcAheadFunc(manager));
    int drawOrder = setting.flags & EmitterDrawSetting::DRAW_ORDER;
    GetFirstDrawParticleFunc getFirst = GetGetFirstDrawParticleFunc(drawOrder);
    GetNextDrawParticleFunc getNext = GetGetNextDrawParticleFunc(drawOrder);
    int count = GetNumDrawParticle(manager);
    float pivot = 0.01f * setting.pivotX;

    bool isRing = (setting.option2 & EmitterDrawSetting::STRIPE_CONNECT_MASK) ==
                  EmitterDrawSetting::STRIPE_CONNECT_RING;
    bool hasEmitter = (setting.option2 & EmitterDrawSetting::STRIPE_CONNECT_MASK) ==
                      EmitterDrawSetting::STRIPE_CONNECT_EMITTER;
    if (isRing || hasEmitter) {
        count++;
    }

    GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, count * 2);
    float textureStep;
    if (GetStripeTexmapType(setting) == EmitterDrawSetting::STRIPE_TEXTURE_REPEAT) {
        textureStep = 1.0f;
    } else {
        textureStep = math::FInv(count - 1);
    }

    int index;
    int step;
    switch (setting.flags & EmitterDrawSetting::DRAW_ORDER) {
    case 0:
        index = 0;
        step = 1;
        break;
    case 1:
    default:
        index = count - 1;
        step = -1;
        break;
    }

    if (hasEmitter && drawOrder == 0) {
        DrawParticle(context, flags, NULL, calcAhead, context->common.emitterCenter, right, left, pivot,
                     textureStep * index);
        index += step;
    }
    for (Particle* particle = getFirst(manager); particle != NULL;
         particle = getNext(manager, particle), index += step) {
        DrawParticle(context, flags, particle, calcAhead, particle->parameter.position, right, left, pivot,
                     textureStep * index);
    }
    if (isRing) {
        Particle* first = getFirst(manager);
        DrawParticle(context, flags, first, calcAhead, first->parameter.position, right, left, pivot,
                     textureStep * index);
    }
    if (hasEmitter && drawOrder != 0) {
        DrawParticle(context, flags, NULL, calcAhead, context->common.emitterCenter, right, left, pivot,
                     textureStep * index);
    }
    GXEnd();
}

void DrawStripeStrategy::CalcVertexTube(VertexTube* vertex, AheadContextStripe* context, int flags, Particle* particle,
                                        CalcAheadStripeFunc calcAhead, float pivotX, float pivotY, float textureT) {
    math::VEC3 direction;
    calcAhead(&direction, context, particle);
    math::MTX34 axisMtx = CalcAxisMtx(context, flags, particle, direction, particle->parameter.position);

    math::VEC3 rotation;
    particle->Draw_GetRotate(&rotation);
    float sizeX = particle->Draw_GetSizeX();
    float sizeY = particle->Draw_GetSizeY();
    float sin, cos;
    PSSinCosRad(&sin, &cos, rotation.y);

    // clang-format off
    math::MTX34 localMtx(
        cos * sizeX, 0.0f, -sin * sizeY, (pivotX - pivotX * (cos * sizeX)) + pivotY * (sin * sizeY),
        0.0f, 1.0f, 0.0f, 0.0f,
        sin * sizeX, 0.0f, cos * sizeY, (pivotY - pivotX * (sin * sizeX)) - pivotY * (cos * sizeY));
    // clang-format on
    math::MTX34 mtx;
    math::MTX34Mult(&mtx, &axisMtx, &localMtx);

    vertex->center = math::VEC3(mtx.m[0][3], mtx.m[1][3], mtx.m[2][3]);
    math::VEC3TransformNormal(&vertex->axisX, &mtx, &GetXUnitVec());
    math::VEC3TransformNormal(&vertex->axisZ, &mtx, &GetZUnitVec());
    vertex->textureT = textureT;
}

void DrawStripeStrategy::DrawTubeSegment(const VertexTube& first, const VertexTube& second, int flags, int sideCount,
                                         const float* sinCos) {
    float textureStep = math::FInv(sideCount);
    GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, sideCount * 2 + 2);
    if (flags & DRAW_REVERSE) {
        for (int i = 0; i <= sideCount; sinCos += 2, i++) {
            float sin = sinCos[0];
            float cos = sinCos[1];
            GXPosition(first.axisX * cos + first.axisZ * sin + first.center);
            if (flags & DRAW_TEXTURE) {
                GXTexCoord2f32(textureStep * i, first.textureT);
            }
            GXPosition(second.axisX * cos + second.axisZ * sin + second.center);
            if (flags & DRAW_TEXTURE) {
                GXTexCoord2f32(textureStep * i, second.textureT);
            }
        }
    } else {
        for (int i = 0; i <= sideCount; sinCos += 2, i++) {
            float sin = sinCos[0];
            float cos = sinCos[1];
            GXPosition(second.axisX * cos + second.axisZ * sin + second.center);
            if (flags & DRAW_TEXTURE) {
                GXTexCoord2f32(textureStep * i, second.textureT);
            }
            GXPosition(first.axisX * cos + first.axisZ * sin + first.center);
            if (flags & DRAW_TEXTURE) {
                GXTexCoord2f32(textureStep * i, first.textureT);
            }
        }
    }
    GXEnd();
}

void DrawStripeStrategy::DrawStripeTube_ConnectNone(AheadContextStripe* context, int flags) {
    ParticleManager* manager = context->common.manager;
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    CalcAheadStripeFunc calcAhead = reinterpret_cast<CalcAheadStripeFunc>(GetCalcAheadFunc(manager));
    int drawOrder = setting.flags & EmitterDrawSetting::DRAW_ORDER;
    GetFirstDrawParticleFunc getFirst = GetGetFirstDrawParticleFunc(drawOrder);
    GetNextDrawParticleFunc getNext = GetGetNextDrawParticleFunc(drawOrder);
    float pivotX = 0.01f * setting.pivotX;
    float pivotY = 0.01f * setting.pivotY;
    int count = GetNumDrawParticle(manager);

    float textureStep;
    if (GetStripeTexmapType(setting) != EmitterDrawSetting::STRIPE_TEXTURE_REPEAT) {
        textureStep = math::FInv(count - 1);
    } else {
        textureStep = 1.0f;
    }
    int index = 0;
    int step = 1;
    if (drawOrder != 0) {
        index = count - 1;
        step = -1;
    }

    VertexTube current;
    VertexTube previous;
    Particle* particle = getFirst(manager);
    CalcVertexTube(&current, context, flags, particle, calcAhead, pivotX, pivotY, textureStep * index);
    index += step;
    for (particle = getNext(manager, particle); particle != NULL;
         particle = getNext(manager, particle), index += step) {
        previous = current;
        CalcVertexTube(&current, context, flags, particle, calcAhead, pivotX, pivotY, textureStep * index);
        DrawTubeSegment(previous, current, flags, GetStripeTubeDivide(setting), context->sinCosTable);
    }
}

void DrawStripeStrategy::DrawStripeTube_ConnectRing(AheadContextStripe* context, int flags) {
    ParticleManager* manager = context->common.manager;
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    CalcAheadStripeFunc calcAhead = reinterpret_cast<CalcAheadStripeFunc>(GetCalcAheadFunc(manager));
    int drawOrder = setting.flags & EmitterDrawSetting::DRAW_ORDER;
    GetFirstDrawParticleFunc getFirst = GetGetFirstDrawParticleFunc(drawOrder);
    GetNextDrawParticleFunc getNext = GetGetNextDrawParticleFunc(drawOrder);
    float pivotX = 0.01f * setting.pivotX;
    float pivotY = 0.01f * setting.pivotY;
    int count = GetNumDrawParticle(manager);

    float textureStep;
    if (GetStripeTexmapType(setting) != EmitterDrawSetting::STRIPE_TEXTURE_REPEAT) {
        textureStep = math::FInv(count);
    } else {
        textureStep = 1.0f;
    }
    int index = 0;
    int step = 1;
    if (drawOrder != 0) {
        index = count;
        step = -1;
    }

    VertexTube current;
    VertexTube previous;
    VertexTube first;
    Particle* particle = getFirst(manager);
    CalcVertexTube(&first, context, flags, particle, calcAhead, pivotX, pivotY, textureStep * index);
    current = first;
    index += step;
    for (particle = getNext(manager, particle); particle != NULL;
         particle = getNext(manager, particle), index += step) {
        previous = current;
        CalcVertexTube(&current, context, flags, particle, calcAhead, pivotX, pivotY, textureStep * index);
        DrawTubeSegment(previous, current, flags, GetStripeTubeDivide(setting), context->sinCosTable);
    }
    first.textureT = textureStep * index;
    DrawTubeSegment(current, first, flags, GetStripeTubeDivide(setting), context->sinCosTable);
}

void DrawStripeStrategy::DrawStripeTube_ConnectEmitter(AheadContextStripe* context, int flags) {
    ParticleManager* manager = context->common.manager;
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    CalcAheadStripeFunc calcAhead = reinterpret_cast<CalcAheadStripeFunc>(GetCalcAheadFunc(manager));
    int drawOrder = setting.flags & EmitterDrawSetting::DRAW_ORDER;
    GetFirstDrawParticleFunc getFirst = GetGetFirstDrawParticleFunc(drawOrder);
    GetNextDrawParticleFunc getNext = GetGetNextDrawParticleFunc(drawOrder);
    float pivotX = 0.01f * setting.pivotX;
    float pivotY = 0.01f * setting.pivotY;
    int count = GetNumDrawParticle(manager);

    float textureStep;
    if (GetStripeTexmapType(setting) != EmitterDrawSetting::STRIPE_TEXTURE_REPEAT) {
        textureStep = math::FInv(count);
    } else {
        textureStep = 1.0f;
    }
    int index = 0;
    int step = 1;
    if (drawOrder != 0) {
        index = count;
        step = -1;
    }

    VertexTube current;
    VertexTube previous;
    Particle* particle = getFirst(manager);
    CalcVertexTube(&previous, context, flags, particle, calcAhead, pivotX, pivotY, textureStep * index);
    index += step;
    current = previous;
    current.textureT = textureStep * index;

    // The first ring is the same one, in the emitter
    Particle* youngest = GetYoungestDrawParticle(manager);
    math::VEC3 offset = context->common.emitterCenter - youngest->parameter.position;
    previous.center += offset;
    index += step;
    DrawTubeSegment(previous, current, flags, GetStripeTubeDivide(setting), context->sinCosTable);

    for (particle = getNext(manager, particle); particle != NULL;
         particle = getNext(manager, particle), index += step) {
        previous = current;
        CalcVertexTube(&current, context, flags, particle, calcAhead, pivotX, pivotY, textureStep * index);
        DrawTubeSegment(previous, current, flags, GetStripeTubeDivide(setting), context->sinCosTable);
    }
}

inline void DrawStripeStrategy::BeginDrawSide(GXCullMode cull, bool mustFlush, int flags) {
    GXSetCullMode(cull);
    if (mustFlush) {
        GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, 8);
        for (int i = 0; i < 8; i++) {
            GXPosition3f32(0.0f, 0.0f, 0.0f);
            if (flags & DRAW_TEXTURE) {
                GXTexCoord2f32(0.0f, 0.0f);
            }
        }
        GXEnd();
    }
}

void DrawStripeStrategy::DrawStripeTube(AheadContextStripe* context, int flags, bool mustFlush) {
    const EmitterDrawSetting& setting = *context->common.manager->resource->GetEmitterDrawSetting();
    float* entry;
    float* table;
    int sideCount = GetStripeTubeDivide(setting);
    if (sideCount >= 3) {
        table = static_cast<float*>(__alloca((sideCount + 1) * sizeof(float) * 2));
        if (table != NULL) {
            float angle = 360.0f / sideCount;
            table[1] = 1.0f;
            table[0] = 0.0f;
            int i;
            for (entry = table + 2, i = 1; i < sideCount; entry += 2, i++) {
                math::SinCosDeg(&entry[0], &entry[1], angle * i);
            }
            (table + 2 * sideCount)[1] = 1.0f;
            (table + 2 * sideCount)[0] = 0.0f;
            context->sinCosTable = table;

            // First the inside of the tube, and then the outside
            switch (setting.option2 & EmitterDrawSetting::STRIPE_CONNECT_MASK) {
            default:
                BeginDrawSide(GX_CULL_FRONT, mustFlush, flags);
                DrawStripeTube_ConnectNone(context, flags);
                BeginDrawSide(GX_CULL_BACK, mustFlush, flags);
                DrawStripeTube_ConnectNone(context, flags);
                break;
            case EmitterDrawSetting::STRIPE_CONNECT_RING:
                BeginDrawSide(GX_CULL_FRONT, mustFlush, flags);
                DrawStripeTube_ConnectRing(context, flags);
                BeginDrawSide(GX_CULL_BACK, mustFlush, flags);
                DrawStripeTube_ConnectRing(context, flags);
                break;
            case EmitterDrawSetting::STRIPE_CONNECT_EMITTER:
                BeginDrawSide(GX_CULL_FRONT, mustFlush, flags);
                DrawStripeTube_ConnectEmitter(context, flags);
                BeginDrawSide(GX_CULL_BACK, mustFlush, flags);
                DrawStripeTube_ConnectEmitter(context, flags);
                break;
            }
        }
    }
}

void DrawStripeStrategy::Draw(const DrawInfo& info, ParticleManager* manager) {
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    int count = GetNumDrawParticle(manager);
    if (count != 0) {
        math::MTX34 viewMtx;
        info.GetViewMtxCooked(&viewMtx);
        AheadContextStripe context(viewMtx, manager);
        math::VEC3 initialAxis = GetInitialPrevAxis(setting, context);
        for (Particle* particle = GetYoungestParticle(manager); particle != NULL;
             particle = GetElderParticle(manager, particle)) {
            if (particle->previousAxis.x <= 1.0f) {
                break;
            }
            particle->previousAxis = initialAxis;
        }

        int flags = (setting.assist == EmitterDrawSetting::ASSIST_STRIPE_BILLBOARD ? DRAW_TO_CAMERA : 0) |
                    ((setting.flags & EmitterDrawSetting::DRAW_ORDER) ? DRAW_REVERSE : 0);
        math::MTX34 positionMtx;
        info.GetViewMtxCooked(&positionMtx);
        math::MTX34Mult(&positionMtx, &positionMtx, &context.common.managerMtx);
        if (flags & DRAW_TO_CAMERA) {
            math::MTX34 inverse;
            if (math::MTX34Inv(&inverse, &positionMtx)) {
                context.viewAxisZ = math::VEC3(inverse.m[0][2], inverse.m[1][2], inverse.m[2][2]);
            } else {
                context.viewAxisZ = math::VEC3(0.0f, 0.0f, 1.0f);
            }
        }

        // Without particles for a strip, only the axes change
        if (((setting.option2 & EmitterDrawSetting::STRIPE_CONNECT_MASK) == EmitterDrawSetting::STRIPE_CONNECT_RING &&
             count < 3) ||
            ((setting.option2 & EmitterDrawSetting::STRIPE_CONNECT_MASK) == EmitterDrawSetting::STRIPE_CONNECT_NONE &&
             count < 2)) {
            int drawOrder = setting.flags & EmitterDrawSetting::DRAW_ORDER;
            CalcAheadStripeFunc calcAhead = reinterpret_cast<CalcAheadStripeFunc>(GetCalcAheadFunc(manager));
            GetFirstDrawParticleFunc getFirst = GetGetFirstDrawParticleFunc(drawOrder);
            GetNextDrawParticleFunc getNext = GetGetNextDrawParticleFunc(drawOrder);
            for (Particle* particle = getFirst(manager); particle != NULL; particle = getNext(manager, particle)) {
                math::VEC3 direction;
                calcAhead(&direction, &context, particle);
                math::MTX34 axisMtx =
                    CalcAxisMtx(&context, flags, particle, direction, particle->parameter.position);
            }
            return;
        }

        InitGraphics(info, manager);
        GXLoadPosMtxImm(positionMtx, GX_PNMTX0);
        flags |= textureCount_ != 0;
        Particle* first = GetGetFirstDrawParticleFunc(setting.flags & EmitterDrawSetting::DRAW_ORDER)(manager);
        SetupGP(first, setting, info, true, false);

        switch (setting.assist) {
        default:
            DrawStripe(&context, flags, math::VEC3(1.0f, 0.0f, 0.0f), math::VEC3(-1.0f, 0.0f, 0.0f));
            if (setting.assist == EmitterDrawSetting::ASSIST_STRIPE_CROSS) {
                DrawStripe(&context, flags, math::VEC3(0.0f, 0.0f, -1.0f), math::VEC3(0.0f, 0.0f, 1.0f));
            }
            break;
        case EmitterDrawSetting::ASSIST_STRIPE_TUBE:
            bool mustFlush = false;
            if ((setting.flags & EmitterDrawSetting::CLIP_DISABLED) ||
                !first->manager->emitter->effect->system->canFlushVertices) {
                mustFlush = true;
            }
            DrawStripeTube(&context, flags, mustFlush);
            break;
        }
    }
}

math::VEC3 DrawStripeStrategy::GetInitialPrevAxis(const EmitterDrawSetting& setting,
                                                  const AheadContextStripe& context) {
    math::VEC3 axis;
    if (setting.ahead == EmitterDrawSetting::AHEAD_7) {
        const math::MTX34& mtx = context.common.inverseManagerMtx;
        switch (setting.option2 & EmitterDrawSetting::STRIPE_AXIS_MASK) {
        case EmitterDrawSetting::STRIPE_AXIS_X:
            axis = math::VEC3(mtx.m[0][0], mtx.m[1][0], mtx.m[2][0]);
            break;
        default:
            axis = math::VEC3(mtx.m[0][1], mtx.m[1][1], mtx.m[2][1]);
            break;
        case EmitterDrawSetting::STRIPE_AXIS_Z:
            axis = math::VEC3(mtx.m[0][2], mtx.m[1][2], mtx.m[2][2]);
            break;
        case EmitterDrawSetting::STRIPE_AXIS_XYZ:
            axis = math::VEC3(mtx.m[0][0], mtx.m[1][0], mtx.m[2][0]) +
                   math::VEC3(mtx.m[0][1], mtx.m[1][1], mtx.m[2][1]) +
                   math::VEC3(mtx.m[0][2], mtx.m[1][2], mtx.m[2][2]);
            break;
        }
    } else {
        switch (setting.option2 & EmitterDrawSetting::STRIPE_AXIS_MASK) {
        case EmitterDrawSetting::STRIPE_AXIS_X:
            math::VEC3TransformNormal(&axis, &context.common.emitterMtx, &GetXUnitVec());
            math::VEC3TransformNormal(&axis, &context.common.inverseManagerMtx, &axis);
            break;
        default:
            axis = context.common.emitterAxisY;
            return axis;
        case EmitterDrawSetting::STRIPE_AXIS_Z:
            math::VEC3TransformNormal(&axis, &context.common.emitterMtx, &GetZUnitVec());
            math::VEC3TransformNormal(&axis, &context.common.inverseManagerMtx, &axis);
            break;
        case EmitterDrawSetting::STRIPE_AXIS_XYZ:
            math::VEC3 diagonal(1.0f, 1.0f, 1.0f);
            math::VEC3TransformNormal(&axis, &context.common.emitterMtx, &diagonal);
            math::VEC3TransformNormal(&axis, &context.common.inverseManagerMtx, &axis);
            break;
        }
    }

    if (!Normalize(&axis)) {
        axis = context.common.emitterAxisY;
    }
    return axis;
}

void DrawStripeStrategy::InitGraphics(const DrawInfo& info, ParticleManager* manager) {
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

DrawStrategyImpl::CalcAheadFunc DrawStripeStrategy::GetCalcAheadFunc(ParticleManager* manager) {
    EmitterDesc* desc = manager->resource->GetEmitterDesc();
    switch (desc->drawSetting.ahead) {
    case EmitterDrawSetting::AHEAD_SPEED:
        return CalcAhead_Speed;
    case EmitterDrawSetting::AHEAD_EMITTER_CENTER:
        return CalcAhead_EmitterCenter;
    case EmitterDrawSetting::AHEAD_EMITTER_DESIGN:
        return CalcAhead_EmitterDesign;
    case EmitterDrawSetting::AHEAD_PARTICLE:
        return CalcAhead_Particle_Stripe;
    case EmitterDrawSetting::AHEAD_NONE:
    case EmitterDrawSetting::AHEAD_7:
        return CalcAhead_NoDesign;
    case EmitterDrawSetting::AHEAD_STRIPE_PARTICLE_BOTH:
        switch (desc->drawSetting.option2 & EmitterDrawSetting::STRIPE_CONNECT_MASK) {
        case EmitterDrawSetting::STRIPE_CONNECT_RING:
            return CalcAhead_ParticleBoth_Ring;
        case EmitterDrawSetting::STRIPE_CONNECT_EMITTER:
            return CalcAhead_ParticleBoth_Origin;
        default:
            return CalcAhead_ParticleBoth_Stripe;
        }
    default:
        return CalcAhead_Speed;
    }
}

void DrawStripeStrategy::CalcAhead_Particle_Stripe(math::VEC3* axisY, AheadContext* context, Particle* particle) {
    Particle* younger = GetYoungerDrawParticle(context->common.manager, particle);
    if (younger != NULL) {
        math::VEC3Sub(axisY, &particle->parameter.position, &younger->parameter.position);
    } else {
        math::VEC3Sub(axisY, &particle->parameter.position, &context->common.emitterCenter);
    }
    if (!Normalize(axisY)) {
        *axisY = context->common.emitterAxisY;
    }
}

void DrawStripeStrategy::CalcAhead_ParticleBoth_Stripe(math::VEC3* axisY, AheadContext* context, Particle* particle) {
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

void DrawStripeStrategy::CalcAhead_ParticleBoth_Ring(math::VEC3* axisY, AheadContext* context, Particle* particle) {
    Particle* elder = GetElderDrawParticle(context->common.manager, particle);
    if (elder == NULL) {
        elder = GetYoungestDrawParticle(context->common.manager);
    }
    Particle* younger = GetYoungerDrawParticle(context->common.manager, particle);
    if (younger == NULL) {
        younger = GetOldestDrawParticle(context->common.manager);
    }

    math::VEC3 toElder;
    math::VEC3Sub(&toElder, &elder->parameter.position, &particle->parameter.position);
    if (!Normalize(&toElder)) {
        toElder = math::VEC3(0.0f, 0.0f, 0.0f);
    }

    math::VEC3 toYounger;
    math::VEC3Sub(&toYounger, &younger->parameter.position, &particle->parameter.position);
    if (!Normalize(&toYounger)) {
        toYounger = math::VEC3(0.0f, 0.0f, 0.0f);
    }

    math::VEC3Sub(axisY, &toElder, &toYounger);
    if (!Normalize(axisY)) {
        *axisY = context->common.emitterAxisY;
    }
}

void DrawStripeStrategy::CalcAhead_ParticleBoth_Origin(math::VEC3* axisY, AheadContext* context, Particle* particle) {
    Particle* elder = GetElderDrawParticle(context->common.manager, particle);
    Particle* younger = GetYoungerDrawParticle(context->common.manager, particle);

    math::VEC3 toElder(0.0f, 0.0f, 0.0f);
    if (elder != NULL) {
        math::VEC3Sub(&toElder, &elder->parameter.position, &particle->parameter.position);
        Normalize(&toElder);
    }

    math::VEC3 toYounger;
    if (younger != NULL) {
        math::VEC3Sub(&toYounger, &younger->parameter.position, &particle->parameter.position);
    } else {
        math::VEC3Sub(&toYounger, &context->common.emitterCenter, &particle->parameter.position);
    }
    Normalize(&toYounger);

    math::VEC3Sub(axisY, &toElder, &toYounger);
    if (!Normalize(axisY)) {
        *axisY = context->common.emitterAxisY;
    }
}

} // namespace ef
} // namespace nw4r
