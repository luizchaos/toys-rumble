#include "nw4r/ef_drawstrategy.h"

namespace nw4r {
namespace ef {

typedef DrawSmoothStripeStrategy::Vertex Vertex;
typedef DrawSmoothStripeStrategy::VertexTube VertexTube;
typedef DrawSmoothStripeStrategy::SinCos SinCos;

static inline math::VEC3 CalcBSplineWeight(float t) {
    float tSq = t * t;
    return math::VEC3(0.5f + (0.5f * tSq - t), 0.5f + (-1.0f * tSq + t), 0.5f * tSq);
}

static inline Vertex BlendVertex(const Vertex& v0, const Vertex& v1, const Vertex& v2, const math::VEC3& weight) {
    Vertex vertex;
    vertex.right = v0.right * weight.x + v1.right * weight.y + v2.right * weight.z;
    vertex.left = v0.left * weight.x + v1.left * weight.y + v2.left * weight.z;
    vertex.textureT = v2.textureT * weight.z + (v0.textureT * weight.x + v1.textureT * weight.y);
    return vertex;
}

static inline VertexTube BlendVertexTube(const VertexTube& v0, const VertexTube& v1, const VertexTube& v2,
                                         const math::VEC3& weight) {
    VertexTube vertex;
    vertex.center = v0.center * weight.x + v1.center * weight.y + v2.center * weight.z;
    vertex.axisX = v0.axisX * weight.x + v1.axisX * weight.y + v2.axisX * weight.z;
    vertex.axisZ = v0.axisZ * weight.x + v1.axisZ * weight.y + v2.axisZ * weight.z;
    vertex.textureT = v2.textureT * weight.z + (v0.textureT * weight.x + v1.textureT * weight.y);
    return vertex;
}

static inline void GXPosition(const math::VEC3& position) {
    GXPosition3f32(position.x, position.y, position.z);
}

static inline void DrawVertexPair(const math::VEC3& right, const math::VEC3& left, float textureT, int flags) {
    GXPosition(right);
    if (flags & DrawSmoothStripeStrategy::DRAW_TEXTURE) {
        GXTexCoord2f32(1.0f, textureT);
    }
    GXPosition(left);
    if (flags & DrawSmoothStripeStrategy::DRAW_TEXTURE) {
        GXTexCoord2f32(0.0f, textureT);
    }
}

static inline void BeginTubeSide(GXCullMode cull, bool mustFlush, int flags) {
    GXSetCullMode(cull);
    if (mustFlush) {
        GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, 8);
        for (int i = 0; i < 8; i++) {
            GXPosition3f32(0.0f, 0.0f, 0.0f);
            if (flags & DrawSmoothStripeStrategy::DRAW_TEXTURE) {
                GXTexCoord2f32(0.0f, 0.0f);
            }
        }
        GXEnd();
    }
}

DrawSmoothStripeStrategy::DrawSmoothStripeStrategy() {}

math::MTX34 DrawSmoothStripeStrategy::CalcAxisMtx(AheadContextStripe* context, int flags, Particle* particle,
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

math::MTX34 DrawSmoothStripeStrategy::CalcRotateMtx(Particle* particle, float pivot) {
    math::VEC3 rotation;
    particle->Draw_GetRotate(&rotation);
    float size = particle->Draw_GetSizeX();
    float cos, sin;
    PSSinCosRad(&sin, &cos, rotation.y);
    cos *= size;
    sin *= size;

    // clang-format off
    return math::MTX34(
        cos, 0.0f, -sin, pivot - cos * pivot,
        0.0f, 1.0f, 0.0f, 0.0f,
        sin, 0.0f, cos, -sin * pivot);
    // clang-format on
}

void DrawSmoothStripeStrategy::CalcVertex(Vertex* vertex, AheadContextStripe* context, int flags, Particle* particle,
                                          CalcAheadStripeFunc calcAhead, const math::VEC3& position,
                                          const math::VEC3& right, const math::VEC3& left, float pivot,
                                          float textureT) {
    math::VEC3 direction;
    math::MTX34 mtx;
    calcAhead(&direction, context, particle);
    math::MTX34 axisMtx = CalcAxisMtx(context, flags, particle, direction, position);
    math::MTX34 localMtx = CalcRotateMtx(particle, pivot);
    math::MTX34Mult(&mtx, &axisMtx, &localMtx);
    math::VEC3Transform(&vertex->right, &mtx, &right);
    math::VEC3Transform(&vertex->left, &mtx, &left);
    vertex->textureT = textureT;
}

void DrawSmoothStripeStrategy::CalcVertexTube(VertexTube* vertex, AheadContextStripe* context, int flags,
                                              Particle* particle, CalcAheadStripeFunc calcAhead, float pivotX,
                                              float pivotY, float textureT) {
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

void DrawSmoothStripeStrategy::DrawSection_BSpline(int divisions, const Vertex& v0, const Vertex& v1, const Vertex& v2,
                                                   int flags) {
    float step = math::FInv(divisions);
    for (int i = 0; i < divisions; i++) {
        float t = i * step;
        math::VEC3 weight = CalcBSplineWeight(t);
        Vertex vertex = BlendVertex(v0, v1, v2, weight);
        DrawVertexPair(vertex.right, vertex.left, vertex.textureT, flags);
    }
}

void DrawSmoothStripeStrategy::DrawSectionEnd_BSpline(const Vertex& v0, const Vertex& v1, const Vertex& v2, int flags) {
    math::VEC3 weight = CalcBSplineWeight(1.0f);
    Vertex vertex = BlendVertex(v0, v1, v2, weight);
    DrawVertexPair(vertex.right, vertex.left, vertex.textureT, flags);
}

void DrawSmoothStripeStrategy::DrawSectionTube_BSpline(int divisions, int sideCount, const VertexTube& v0,
                                                       const VertexTube& v1, const VertexTube& v2, int flags,
                                                       const SinCos* sinCos) {
    float step = math::FInv(divisions);
    float sideStep = math::FInv(sideCount);
    math::VEC3 weight = CalcBSplineWeight(0.0f);
    VertexTube previous;
    VertexTube current = BlendVertexTube(v0, v1, v2, weight);

    for (int i = 1; i <= divisions; i++) {
        previous = current;
        float t = i * step;
        weight = CalcBSplineWeight(t);
        current = BlendVertexTube(v0, v1, v2, weight);

        GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, sideCount * 2 + 2);
        if (flags & DRAW_REVERSE) {
            for (int j = 0; j <= sideCount; j++) {
                float sin = sinCos[j].sin;
                float cos = sinCos[j].cos;
                GXPosition(previous.axisX * cos + previous.axisZ * sin + previous.center);
                if (flags & DRAW_TEXTURE) {
                    GXTexCoord2f32(sideStep * j, previous.textureT);
                }
                GXPosition(current.axisX * cos + current.axisZ * sin + current.center);
                if (flags & DRAW_TEXTURE) {
                    GXTexCoord2f32(sideStep * j, current.textureT);
                }
            }
        } else {
            for (int j = 0; j <= sideCount; j++) {
                float sin = sinCos[j].sin;
                float cos = sinCos[j].cos;
                GXPosition(current.axisX * cos + current.axisZ * sin + current.center);
                if (flags & DRAW_TEXTURE) {
                    GXTexCoord2f32(sideStep * j, current.textureT);
                }
                GXPosition(previous.axisX * cos + previous.axisZ * sin + previous.center);
                if (flags & DRAW_TEXTURE) {
                    GXTexCoord2f32(sideStep * j, previous.textureT);
                }
            }
        }
        GXEnd();
    }
}

void DrawSmoothStripeStrategy::DrawSmoothStripe_BSpline_ConnectNone(
    AheadContextStripe* context, int divisions, int flags, const math::VEC3& right, const math::VEC3& left) {
    ParticleManager* manager = context->common.manager;
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    CalcAheadStripeFunc calcAhead = reinterpret_cast<CalcAheadStripeFunc>(GetCalcAheadFunc(manager));
    int drawOrder = GetDrawOrder(setting);
    GetFirstDrawParticleFunc getFirst = GetGetFirstDrawParticleFunc(drawOrder);
    GetNextDrawParticleFunc getNext = GetGetNextDrawParticleFunc(drawOrder);
    int count = GetNumDrawParticle(manager);
    float pivot = 0.01f * setting.pivotX;
    GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, (count * divisions + 1) * 2);

    float textureStep;
    if (GetStripeTexmapType(setting) == EmitterDrawSetting::STRIPE_TEXTURE_REPEAT) {
        textureStep = 1.0f;
    } else {
        textureStep = math::FInv(count - 1);
    }
    int index = 0;
    int step = 1;
    if (drawOrder != 0) {
        index = count - 1;
        step = -1;
    }

    Vertex vertices[3];
    int beforePrevious = 0;
    int previous = 0;
    int current = 0;
    Particle* particle = getFirst(manager);
    CalcVertex(&vertices[current], context, flags, particle, calcAhead, particle->parameter.position, right, left,
               pivot, textureStep * index);
    index += step;
    particle = getNext(manager, particle);
    while (particle != NULL) {
        beforePrevious = previous;
        previous = current;
        current = (current + 1) % 3;
        CalcVertex(&vertices[current], context, flags, particle, calcAhead, particle->parameter.position, right, left,
                   pivot, textureStep * index);
        DrawSection_BSpline(divisions, vertices[beforePrevious], vertices[previous], vertices[current], flags);
        particle = getNext(manager, particle);
        index += step;
    }
    DrawSection_BSpline(divisions, vertices[previous], vertices[current], vertices[current], flags);
    DrawSectionEnd_BSpline(vertices[previous], vertices[current], vertices[current], flags);
    GXEnd();
}

inline DrawSmoothStripeStrategy::Vertex::Vertex() {}

void DrawSmoothStripeStrategy::DrawSmoothStripe_BSpline_ConnectRing(
    AheadContextStripe* context, int divisions, int flags, const math::VEC3& right, const math::VEC3& left) {
    ParticleManager* manager = context->common.manager;
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    CalcAheadStripeFunc calcAhead = reinterpret_cast<CalcAheadStripeFunc>(GetCalcAheadFunc(manager));
    int drawOrder = GetDrawOrder(setting);
    GetFirstDrawParticleFunc getFirst = GetGetFirstDrawParticleFunc(drawOrder);
    GetNextDrawParticleFunc getNext = GetGetNextDrawParticleFunc(drawOrder);
    int count = GetNumDrawParticle(manager);
    float pivot = 0.01f * setting.pivotX;
    GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, (count * divisions + 1) * 2);

    float textureStep;
    if (GetStripeTexmapType(setting) == EmitterDrawSetting::STRIPE_TEXTURE_REPEAT) {
        textureStep = 0.5f;
    } else {
        textureStep = 0.5f / count;
    }
    int index = -1;
    int step = 2;
    if (drawOrder != 0) {
        index = count * 2 + 1;
        step = -2;
    }

    // The first two are in the end too
    Vertex vertices[5];
    math::VEC3 unusedRight;
    math::VEC3 unusedLeft;
    int beforePrevious;
    int previous;
    int current;
    Particle* particle = getFirst(manager);
    CalcVertex(&vertices[3], context, flags, particle, calcAhead, particle->parameter.position, right, left,
               pivot, textureStep * index);
    particle = getNext(manager, particle);
    index += step;
    CalcVertex(&vertices[4], context, flags, particle, calcAhead, particle->parameter.position, right, left,
               pivot, textureStep * index);
    particle = getNext(manager, particle);
    index += step;
    previous = 3;
    current = 4;
    while (particle != NULL) {
        beforePrevious = previous;
        previous = current;
        current = (current + 1) % 3;
        CalcVertex(&vertices[current], context, flags, particle, calcAhead, particle->parameter.position, right, left,
                   pivot, textureStep * index);
        DrawSection_BSpline(divisions, vertices[beforePrevious], vertices[previous], vertices[current], flags);
        particle = getNext(manager, particle);
        index += step;
    }
    vertices[3].textureT = textureStep * index;
    DrawSection_BSpline(divisions, vertices[previous], vertices[current], vertices[3], flags);
    index += step;
    vertices[4].textureT = textureStep * index;
    DrawSection_BSpline(divisions, vertices[current], vertices[3], vertices[4], flags);
    DrawSectionEnd_BSpline(vertices[current], vertices[3], vertices[4], flags);
    GXEnd();
}

void DrawSmoothStripeStrategy::DrawSmoothStripe_BSpline_ConnectEmitter(
    AheadContextStripe* context, int divisions, int flags, const math::VEC3& right, const math::VEC3& left) {
    ParticleManager* manager = context->common.manager;
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    CalcAheadStripeFunc calcAhead = reinterpret_cast<CalcAheadStripeFunc>(GetCalcAheadFunc(manager));
    int drawOrder = GetDrawOrder(setting);
    GetFirstDrawParticleFunc getFirst = GetGetFirstDrawParticleFunc(drawOrder);
    GetNextDrawParticleFunc getNext = GetGetNextDrawParticleFunc(drawOrder);
    float pivot = 0.01f * setting.pivotX;
    Particle* youngest = GetYoungestDrawParticle(context->common.manager);
    math::VEC3 offset = context->common.emitterCenter - youngest->parameter.position;
    int count = GetNumDrawParticle(manager);
    GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, ((count + 1) * divisions + 1) * 2);

    float textureStep;
    if (GetStripeTexmapType(setting) == EmitterDrawSetting::STRIPE_TEXTURE_REPEAT) {
        textureStep = 1.0f;
    } else {
        textureStep = math::FInv(count);
    }
    int index = 0;
    int step = 1;
    if (drawOrder != 0) {
        index = count;
        step = -1;
    }

    Vertex vertices[3];
    int beforePrevious = 0;
    int previous = 0;
    int current = 0;
    math::VEC3 unusedRight;
    math::VEC3 unusedLeft;
    Particle* particle = getFirst(manager);
    CalcVertex(&vertices[0], context, flags, particle, calcAhead, particle->parameter.position, right, left,
               pivot, textureStep * index);
    index += step;
    if (drawOrder == 0) {
        current = 1;
        vertices[1] = vertices[0];
        vertices[1].textureT = textureStep * index;
        vertices[0].right += offset;
        vertices[0].left += offset;
        index += step;
        DrawSection_BSpline(divisions, vertices[0], vertices[0], vertices[1], flags);
    }

    particle = getNext(manager, particle);
    while (particle != NULL) {
        beforePrevious = previous;
        previous = current;
        current = (current + 1) % 3;
        CalcVertex(&vertices[current], context, flags, particle, calcAhead, particle->parameter.position, right, left,
                   pivot, textureStep * index);
        DrawSection_BSpline(divisions, vertices[beforePrevious], vertices[previous], vertices[current], flags);
        particle = getNext(manager, particle);
        index += step;
    }

    if (drawOrder != 0) {
        beforePrevious = previous;
        previous = current;
        current = (current + 1) % 3;
        vertices[current] =
            Vertex(vertices[previous].right + offset, vertices[previous].left + offset, textureStep * index);
        DrawSection_BSpline(divisions, vertices[beforePrevious], vertices[previous], vertices[current], flags);
    }
    DrawSection_BSpline(divisions, vertices[previous], vertices[current], vertices[current], flags);
    DrawSectionEnd_BSpline(vertices[previous], vertices[current], vertices[current], flags);
    GXEnd();
}

void DrawSmoothStripeStrategy::DrawSmoothStripeTube_BSpline_ConnectNone(AheadContextStripe* context, int divisions,
                                                                        int flags) {
    ParticleManager* manager = context->common.manager;
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    CalcAheadStripeFunc calcAhead = reinterpret_cast<CalcAheadStripeFunc>(GetCalcAheadFunc(manager));
    int drawOrder = GetDrawOrder(setting);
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

    VertexTube vertices[3];
    int beforePrevious = 0;
    int previous = 0;
    int current = 0;
    Particle* particle = getFirst(manager);
    CalcVertexTube(&vertices[current], context, flags, particle, calcAhead, pivotX, pivotY, textureStep * index);
    index += step;
    particle = getNext(manager, particle);
    while (particle != NULL) {
        beforePrevious = previous;
        previous = current;
        current = (current + 1) % 3;
        CalcVertexTube(&vertices[current], context, flags, particle, calcAhead, pivotX, pivotY, textureStep * index);
        DrawSectionTube_BSpline(divisions, GetTubeDivide(setting), vertices[beforePrevious], vertices[previous],
                                vertices[current], flags, context->sinCosTable);
        particle = getNext(manager, particle);
        index += step;
    }
    DrawSectionTube_BSpline(divisions, GetTubeDivide(setting), vertices[previous], vertices[current],
                            vertices[current], flags, context->sinCosTable);
}

void DrawSmoothStripeStrategy::DrawSmoothStripeTube_BSpline_ConnectRing(AheadContextStripe* context, int divisions,
                                                                        int flags) {
    ParticleManager* manager = context->common.manager;
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    CalcAheadStripeFunc calcAhead = reinterpret_cast<CalcAheadStripeFunc>(GetCalcAheadFunc(manager));
    int drawOrder = GetDrawOrder(setting);
    GetFirstDrawParticleFunc getFirst = GetGetFirstDrawParticleFunc(drawOrder);
    GetNextDrawParticleFunc getNext = GetGetNextDrawParticleFunc(drawOrder);
    float pivotX = 0.01f * setting.pivotX;
    float pivotY = 0.01f * setting.pivotY;
    int count = GetNumDrawParticle(manager);

    float textureStep;
    if (GetStripeTexmapType(setting) == EmitterDrawSetting::STRIPE_TEXTURE_REPEAT) {
        textureStep = 0.5f;
    } else {
        textureStep = 0.5f / count;
    }
    int index = -1;
    int step = 2;
    if (drawOrder != 0) {
        index = count * 2 + 1;
        step = -2;
    }

    // The first two are in the end too
    VertexTube vertices[5];
    int beforePrevious;
    int previous;
    int current;
    Particle* particle = getFirst(manager);
    CalcVertexTube(&vertices[3], context, flags, particle, calcAhead, pivotX, pivotY, textureStep * index);
    particle = getNext(manager, particle);
    index += step;
    CalcVertexTube(&vertices[4], context, flags, particle, calcAhead, pivotX, pivotY, textureStep * index);
    particle = getNext(manager, particle);
    index += step;
    previous = 3;
    current = 4;
    while (particle != NULL) {
        beforePrevious = previous;
        previous = current;
        current = (current + 1) % 3;
        CalcVertexTube(&vertices[current], context, flags, particle, calcAhead, pivotX, pivotY, textureStep * index);
        DrawSectionTube_BSpline(divisions, GetTubeDivide(setting), vertices[beforePrevious], vertices[previous],
                                vertices[current], flags, context->sinCosTable);
        particle = getNext(manager, particle);
        index += step;
    }
    vertices[3].textureT = textureStep * index;
    DrawSectionTube_BSpline(divisions, GetTubeDivide(setting), vertices[previous], vertices[current],
                            vertices[3], flags, context->sinCosTable);
    index += step;
    vertices[4].textureT = textureStep * index;
    DrawSectionTube_BSpline(divisions, GetTubeDivide(setting), vertices[current], vertices[3],
                            vertices[4], flags, context->sinCosTable);
}

void DrawSmoothStripeStrategy::DrawSmoothStripeTube_BSpline_ConnectEmitter(AheadContextStripe* context, int divisions,
                                                                           int flags) {
    ParticleManager* manager = context->common.manager;
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    CalcAheadStripeFunc calcAhead = reinterpret_cast<CalcAheadStripeFunc>(GetCalcAheadFunc(manager));
    int drawOrder = GetDrawOrder(setting);
    GetFirstDrawParticleFunc getFirst = GetGetFirstDrawParticleFunc(drawOrder);
    GetNextDrawParticleFunc getNext = GetGetNextDrawParticleFunc(drawOrder);
    float pivotX = 0.01f * setting.pivotX;
    float pivotY = 0.01f * setting.pivotY;
    Particle* youngest = GetYoungestDrawParticle(context->common.manager);
    math::VEC3 offset = context->common.emitterCenter - youngest->parameter.position;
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

    VertexTube vertices[3];
    int beforePrevious = 0;
    int previous = 0;
    int current = 0;
    Particle* particle = getFirst(manager);
    CalcVertexTube(&vertices[0], context, flags, particle, calcAhead, pivotX, pivotY, textureStep * index);
    index += step;
    if (drawOrder == 0) {
        current = 1;
        vertices[1] =
            VertexTube(vertices[0].center, vertices[0].axisX, vertices[0].axisZ, textureStep * index);
        vertices[0].center += offset;
        index += step;
        DrawSectionTube_BSpline(divisions, GetTubeDivide(setting), vertices[0], vertices[0],
                                vertices[1], flags, context->sinCosTable);
    }

    particle = getNext(manager, particle);
    while (particle != NULL) {
        beforePrevious = previous;
        previous = current;
        current = (current + 1) % 3;
        CalcVertexTube(&vertices[current], context, flags, particle, calcAhead, pivotX, pivotY, textureStep * index);
        DrawSectionTube_BSpline(divisions, GetTubeDivide(setting), vertices[beforePrevious], vertices[previous],
                                vertices[current], flags, context->sinCosTable);
        particle = getNext(manager, particle);
        index += step;
    }

    if (drawOrder != 0) {
        beforePrevious = previous;
        previous = current;
        current = (current + 1) % 3;
        vertices[current] = VertexTube(vertices[previous].center + offset, vertices[previous].axisX,
                                       vertices[previous].axisZ, textureStep * index);
        DrawSectionTube_BSpline(divisions, GetTubeDivide(setting), vertices[beforePrevious], vertices[previous],
                                vertices[current], flags, context->sinCosTable);
    }
    DrawSectionTube_BSpline(divisions, GetTubeDivide(setting), vertices[previous], vertices[current],
                            vertices[current], flags, context->sinCosTable);
}

void DrawSmoothStripeStrategy::DrawSmoothStripeTube(AheadContextStripe* context, int divisions, int flags,
                                                    bool mustFlush) {
    const EmitterDrawSetting& setting = *context->common.manager->resource->GetEmitterDrawSetting();
    int sideCount = GetTubeDivide(setting);
    if (sideCount < 3) {
        return;
    }
    SinCos* table = static_cast<SinCos*>(__alloca((sideCount + 1) * sizeof(SinCos)));
    if (table == NULL) {
        return;
    }

    float angle = 360.0f / sideCount;
    table[0].cos = 1.0f;
    table[0].sin = 0.0f;
    for (int i = 1; i < sideCount; i++) {
        math::SinCosDeg(&table[i].sin, &table[i].cos, angle * i);
    }
    table[sideCount].cos = 1.0f;
    table[sideCount].sin = 0.0f;
    context->sinCosTable = table;

    // First the inside of the tube, and then the outside
    switch (GetStripeConnectType(setting)) {
    case EmitterDrawSetting::STRIPE_CONNECT_NONE:
    default:
        BeginTubeSide(GX_CULL_FRONT, mustFlush, flags);
        DrawSmoothStripeTube_BSpline_ConnectNone(context, divisions, flags);
        BeginTubeSide(GX_CULL_BACK, mustFlush, flags);
        DrawSmoothStripeTube_BSpline_ConnectNone(context, divisions, flags);
        break;
    case EmitterDrawSetting::STRIPE_CONNECT_RING:
        BeginTubeSide(GX_CULL_FRONT, mustFlush, flags);
        DrawSmoothStripeTube_BSpline_ConnectRing(context, divisions, flags);
        BeginTubeSide(GX_CULL_BACK, mustFlush, flags);
        DrawSmoothStripeTube_BSpline_ConnectRing(context, divisions, flags);
        break;
    case EmitterDrawSetting::STRIPE_CONNECT_EMITTER:
        BeginTubeSide(GX_CULL_FRONT, mustFlush, flags);
        DrawSmoothStripeTube_BSpline_ConnectEmitter(context, divisions, flags);
        BeginTubeSide(GX_CULL_BACK, mustFlush, flags);
        DrawSmoothStripeTube_BSpline_ConnectEmitter(context, divisions, flags);
        break;
    }
}

void DrawSmoothStripeStrategy::DrawSmoothStripe(AheadContextStripe* context, int divisions, int flags,
                                                const math::VEC3& right, const math::VEC3& left) {
    switch (GetStripeConnectType(*context->common.manager->resource->GetEmitterDrawSetting())) {
    case EmitterDrawSetting::STRIPE_CONNECT_NONE:
    default:
        DrawSmoothStripe_BSpline_ConnectNone(context, divisions, flags, right, left);
        break;
    case EmitterDrawSetting::STRIPE_CONNECT_RING:
        DrawSmoothStripe_BSpline_ConnectRing(context, divisions, flags, right, left);
        break;
    case EmitterDrawSetting::STRIPE_CONNECT_EMITTER:
        DrawSmoothStripe_BSpline_ConnectEmitter(context, divisions, flags, right, left);
        break;
    }
}

void DrawSmoothStripeStrategy::InitGraphics(const DrawInfo& info, ParticleManager* manager) {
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

void DrawSmoothStripeStrategy::Draw(const DrawInfo& info, ParticleManager* manager) {
    const EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    int count = GetNumDrawParticle(manager);
    if (count == 0) {
        return;
    }

    math::MTX34 viewMtx;
    info.GetViewMtxCooked(&viewMtx);
    AheadContextStripe context(viewMtx, manager);
    math::VEC3 initialAxis = GetInitialPrevAxis(setting, &context);
    for (Particle* particle = GetYoungestParticle(manager); particle != NULL;
         particle = GetElderParticle(manager, particle)) {
        if (particle->previousAxis.x <= 1.0f) {
            break;
        }
        particle->previousAxis = initialAxis;
    }

    int flags = (GetDrawOrder(setting) != 0 ? DRAW_REVERSE : 0) |
                (setting.assist == EmitterDrawSetting::ASSIST_STRIPE_BILLBOARD ? DRAW_TO_CAMERA : 0);
    int drawOrder = GetDrawOrder(setting);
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
    int connectType = GetStripeConnectType(setting);
    if ((connectType == EmitterDrawSetting::STRIPE_CONNECT_RING && count < 3) ||
        (connectType == EmitterDrawSetting::STRIPE_CONNECT_NONE && count < 2)) {
        CalcAheadStripeFunc calcAhead = reinterpret_cast<CalcAheadStripeFunc>(GetCalcAheadFunc(manager));
        GetFirstDrawParticleFunc getFirst = GetGetFirstDrawParticleFunc(drawOrder);
        GetNextDrawParticleFunc getNext = GetGetNextDrawParticleFunc(drawOrder);
        for (Particle* particle = getFirst(manager); particle != NULL; particle = getNext(manager, particle)) {
            math::VEC3 direction;
            calcAhead(&direction, &context, particle);
            CalcAxisMtx(&context, flags, particle, direction, particle->parameter.position);
        }
        return;
    }

    InitGraphics(info, manager);
    GXLoadPosMtxImm(positionMtx, GX_PNMTX0);
    flags |= textureCount_ != 0 ? DRAW_TEXTURE : 0;
    Particle* first = GetGetFirstDrawParticleFunc(GetDrawOrder(setting))(manager);
    SetupGP(first, setting, info, true, false);

    int divisions = setting.option1;
    if (divisions == 0) {
        divisions = 1;
    }

    static const math::VEC3 sRight(1.0f, 0.0f, 0.0f);
    static const math::VEC3 sLeft(-1.0f, 0.0f, 0.0f);
    static const math::VEC3 sFront(0.0f, 0.0f, 1.0f);
    static const math::VEC3 sBack(0.0f, 0.0f, -1.0f);
    switch (setting.assist) {
    default:
        DrawSmoothStripe(&context, divisions, flags, sRight, sLeft);
        if (setting.assist == EmitterDrawSetting::ASSIST_STRIPE_CROSS) {
            DrawSmoothStripe(&context, divisions, flags, sFront, sBack);
        }
        break;
    case EmitterDrawSetting::ASSIST_STRIPE_TUBE: {
        bool mustFlush = false;
        if ((setting.flags & EmitterDrawSetting::CLIP_DISABLED) ||
            !first->manager->emitter->effect->system->canFlushVertices) {
            mustFlush = true;
        }
        DrawSmoothStripeTube(&context, divisions, flags, mustFlush);
        break;
    }
    }
}

math::VEC3 DrawSmoothStripeStrategy::GetInitialPrevAxis(const EmitterDrawSetting& setting,
                                                        AheadContextStripe* context) {
    math::VEC3 axis;
    if (setting.ahead == EmitterDrawSetting::AHEAD_7) {
        const math::MTX34& mtx = context->common.inverseManagerMtx;
        switch (GetPrevAxisType(setting)) {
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
        switch (GetPrevAxisType(setting)) {
        case EmitterDrawSetting::STRIPE_AXIS_X:
            math::VEC3TransformNormal(&axis, &context->common.emitterMtx, &GetXUnitVec());
            math::VEC3TransformNormal(&axis, &context->common.inverseManagerMtx, &axis);
            break;
        default:
            axis = context->common.emitterAxisY;
            return axis;
        case EmitterDrawSetting::STRIPE_AXIS_Z:
            math::VEC3TransformNormal(&axis, &context->common.emitterMtx, &GetZUnitVec());
            math::VEC3TransformNormal(&axis, &context->common.inverseManagerMtx, &axis);
            break;
        case EmitterDrawSetting::STRIPE_AXIS_XYZ:
            math::VEC3 diagonal(1.0f, 1.0f, 1.0f);
            math::VEC3TransformNormal(&axis, &context->common.emitterMtx, &diagonal);
            math::VEC3TransformNormal(&axis, &context->common.inverseManagerMtx, &axis);
            break;
        }
    }

    if (!Normalize(&axis)) {
        axis = context->common.emitterAxisY;
    }
    return axis;
}

DrawStrategyImpl::CalcAheadFunc DrawSmoothStripeStrategy::GetCalcAheadFunc(ParticleManager* manager) {
    switch (manager->resource->GetEmitterDrawSetting()->ahead) {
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
        switch (GetStripeConnectType(*manager->resource->GetEmitterDrawSetting())) {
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

void DrawSmoothStripeStrategy::CalcAhead_Particle_Stripe(math::VEC3* axisY, AheadContext* context, Particle* particle) {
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

void DrawSmoothStripeStrategy::CalcAhead_ParticleBoth_Stripe(math::VEC3* axisY, AheadContext* context,
                                                             Particle* particle) {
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

void DrawSmoothStripeStrategy::CalcAhead_ParticleBoth_Ring(math::VEC3* axisY, AheadContext* context,
                                                           Particle* particle) {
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

void DrawSmoothStripeStrategy::CalcAhead_ParticleBoth_Origin(math::VEC3* axisY, AheadContext* context,
                                                             Particle* particle) {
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
