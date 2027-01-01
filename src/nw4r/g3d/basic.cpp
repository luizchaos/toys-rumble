#include "nw4r/g3d_draw.h"

namespace nw4r {
namespace g3d {

namespace detail {
namespace dcc {

bool CalcTexMtx_Basic(math::MTX34* matrix, bool isSet, const TexSrt& srt, TexSrt::Flags flags) {
    u32 identity = flags >> 1 & 7;
    if (identity == 7) {
        return false;
    }
    float sin, cos;
    math::SinCosDeg(&sin, &cos, srt.rotation);
    if (isSet) {
        matrix->m[0][0] = srt.scaleS * cos;
        matrix->m[0][1] = -srt.scaleT * sin;
        matrix->m[0][2] = 0.0f;
        matrix->m[0][3] = srt.translationS;
        matrix->m[1][0] = srt.scaleS * sin;
        matrix->m[1][1] = srt.scaleT * cos;
        matrix->m[1][2] = 0.0f;
        matrix->m[1][3] = srt.translationT;
        matrix->m[2][0] = 0.0f;
        matrix->m[2][1] = 0.0f;
        matrix->m[2][2] = 1.0f;
        matrix->m[2][3] = 0.0f;
    } else {
        math::MTX34 result;
        result.m[0][0] = srt.scaleS * cos;
        result.m[0][1] = -srt.scaleT * sin;
        result.m[0][2] = 0.0f;
        result.m[0][3] = srt.translationS;
        result.m[1][0] = srt.scaleS * sin;
        result.m[1][1] = srt.scaleT * cos;
        result.m[1][2] = 0.0f;
        result.m[1][3] = srt.translationT;
        result.m[2][0] = 0.0f;
        result.m[2][1] = 0.0f;
        result.m[2][2] = 1.0f;
        result.m[2][3] = 0.0f;
        math::MTX34Mult(matrix, &result, matrix);
    }
    return true;
}

u32 CalcWorldMtx_Basic(math::MTX34* world, math::VEC3* scale, const math::MTX34* parent, const math::VEC3* parentScale,
                       u32 attributes, const ChrAnmResult* result) {
    u32 flags = result->flags;
    u32 newAttributes = attributes;
    if ((flags & ChrAnmResult::FLAG_MTX_IDENT) || (flags & ChrAnmResult::FLAG_ROT_TRANS_ZERO)) {
        if (WorldMtxAttr::IsScaleOne(attributes)) {
            math::MTX34Copy(world, parent);
        } else {
            math::MTX34Scale(world, parent, parentScale);
        }
    } else if (flags & ChrAnmResult::FLAG_ROT_ZERO) {
        if (WorldMtxAttr::IsScaleOne(attributes)) {
            math::VEC3 translation(result->transform.m[0][3], result->transform.m[1][3], result->transform.m[2][3]);
            math::MTX34Trans(world, parent, &translation);
        } else {
            math::MTX34 scaled;
            math::MTX34Scale(&scaled, parentScale, &result->transform);
            math::MTX34Mult(world, parent, &scaled);
        }
    } else if (WorldMtxAttr::IsScaleOne(attributes)) {
        math::MTX34Mult(world, parent, &result->transform);
    } else {
        math::MTX34Scale(world, parent, parentScale);
        math::MTX34Mult(world, world, &result->transform);
    }

    if (flags & ChrAnmResult::FLAG_SCALE_ONE) {
        newAttributes = WorldMtxAttr::AnmScaleOne(newAttributes);
        scale->x = scale->y = scale->z = 1.0f;
    } else {
        newAttributes = WorldMtxAttr::AnmNotScaleOne(newAttributes);
        *scale = result->scale;
    }
    if (flags & ChrAnmResult::FLAG_SCALE_UNIFORM) {
        newAttributes = WorldMtxAttr::AnmScaleUniform(newAttributes);
    } else {
        newAttributes = WorldMtxAttr::AnmNotScaleUniform(newAttributes);
    }
    return newAttributes;
}

} // namespace dcc
} // namespace detail

} // namespace g3d
} // namespace nw4r
