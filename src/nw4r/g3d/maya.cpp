#include "nw4r/g3d_draw.h"

namespace nw4r {
namespace g3d {
namespace detail {
namespace dcc {
namespace {

// The matrices of a texture as Maya makes them: it turns around the center, and then scales.
// "Set" gives the matrix, and "Multiply" adds the change to the one that is there.

void SetScale(math::MTX34* matrix, const TexSrt& srt) {
    matrix->m[0][0] = srt.scaleS;
    matrix->m[0][1] = 0.0f;
    matrix->m[0][2] = 0.0f;
    matrix->m[0][3] = 0.0f;
    matrix->m[1][0] = 0.0f;
    matrix->m[1][1] = srt.scaleT;
    matrix->m[1][2] = 0.0f;
    matrix->m[1][3] = 1.0f - srt.scaleT;
}

void SetRotation(math::MTX34* matrix, const TexSrt& srt) {
    float sin, cos;
    math::SinCosDeg(&sin, &cos, srt.rotation);
    float sinPart = 0.5f * sin;
    float cosPart = 0.5f - 0.5f * cos;
    matrix->m[0][0] = cos;
    matrix->m[0][1] = sin;
    matrix->m[0][2] = 0.0f;
    matrix->m[0][3] = cosPart - sinPart;
    matrix->m[1][0] = -sin;
    matrix->m[1][1] = cos;
    matrix->m[1][2] = 0.0f;
    matrix->m[1][3] = cosPart + sinPart;
}

void SetTranslation(math::MTX34* matrix, const TexSrt& srt) {
    matrix->m[0][0] = 1.0f;
    matrix->m[0][1] = 0.0f;
    matrix->m[0][2] = 0.0f;
    matrix->m[0][3] = -srt.translationS;
    matrix->m[1][0] = 0.0f;
    matrix->m[1][1] = 1.0f;
    matrix->m[1][2] = 0.0f;
    matrix->m[1][3] = srt.translationT;
}

void SetScaleRotation(math::MTX34* matrix, const TexSrt& srt) {
    float sin, cos;
    math::SinCosDeg(&sin, &cos, srt.rotation);
    float scaledCosS = srt.scaleS * cos;
    float scaledSinS = srt.scaleS * sin;
    float scaledCosT = srt.scaleT * cos;
    float scaledSinT = srt.scaleT * sin;
    matrix->m[0][0] = scaledCosS;
    matrix->m[0][1] = scaledSinS;
    matrix->m[0][2] = 0.0f;
    matrix->m[0][3] = -0.5f * (scaledSinS + scaledCosS - srt.scaleS);
    matrix->m[1][0] = -scaledSinT;
    matrix->m[1][1] = scaledCosT;
    matrix->m[1][2] = 0.0f;
    matrix->m[1][3] = 0.5f * (scaledSinT - scaledCosT - srt.scaleT) + 1.0f;
}

void SetRotationTranslation(math::MTX34* matrix, const TexSrt& srt) {
    float sin, cos;
    math::SinCosDeg(&sin, &cos, srt.rotation);
    float sinPart = 0.5f * sin;
    float cosPart = 0.5f - 0.5f * cos;
    matrix->m[0][0] = cos;
    matrix->m[0][1] = sin;
    matrix->m[0][2] = 0.0f;
    matrix->m[0][3] = cosPart - sinPart - srt.translationS;
    matrix->m[1][0] = -sin;
    matrix->m[1][1] = cos;
    matrix->m[1][2] = 0.0f;
    matrix->m[1][3] = cosPart + sinPart + srt.translationT;
}

void SetScaleTranslation(math::MTX34* matrix, const TexSrt& srt) {
    matrix->m[0][0] = srt.scaleS;
    matrix->m[0][1] = 0.0f;
    matrix->m[0][2] = 0.0f;
    matrix->m[0][3] = -srt.scaleS * srt.translationS;
    matrix->m[1][0] = 0.0f;
    matrix->m[1][1] = srt.scaleT;
    matrix->m[1][2] = 0.0f;
    matrix->m[1][3] = srt.scaleT * (srt.translationT - 1.0f) + 1.0f;
}

void SetAll(math::MTX34* matrix, const TexSrt& srt) {
    float sin, cos;
    math::SinCosDeg(&sin, &cos, srt.rotation);
    float sinPart = 0.5f * sin - 0.5f;
    float cosPart = -0.5f * cos;
    matrix->m[0][0] = srt.scaleS * cos;
    matrix->m[0][1] = srt.scaleS * sin;
    matrix->m[0][2] = 0.0f;
    matrix->m[0][3] = srt.scaleS * (cosPart - sinPart - srt.translationS);
    matrix->m[1][0] = -srt.scaleT * sin;
    matrix->m[1][1] = srt.scaleT * cos;
    matrix->m[1][2] = 0.0f;
    matrix->m[1][3] = srt.scaleT * (cosPart + sinPart + srt.translationT) + 1.0f;
}

void MultiplyScale(math::MTX34* matrix, const TexSrt& srt) {
    matrix->m[0][0] *= srt.scaleS;
    matrix->m[0][1] *= srt.scaleS;
    matrix->m[0][2] *= srt.scaleS;
    matrix->m[0][3] *= srt.scaleS;
    matrix->m[1][0] *= srt.scaleT;
    matrix->m[1][1] *= srt.scaleT;
    matrix->m[1][2] *= srt.scaleT;
    matrix->m[1][3] = 1.0f + matrix->m[1][3] * srt.scaleT - srt.scaleT;
}

void MultiplyRotation(math::MTX34* matrix, const TexSrt& srt) {
    float sin, cos;
    float first, second;
    math::SinCosDeg(&sin, &cos, srt.rotation);
    float sinPart = 0.5f * sin;
    float cosPart = 0.5f - 0.5f * cos;
    first = cos * matrix->m[0][0] + sin * matrix->m[1][0];
    second = -sin * matrix->m[0][0] + cos * matrix->m[1][0];
    matrix->m[0][0] = first;
    matrix->m[1][0] = second;
    first = cos * matrix->m[0][1] + sin * matrix->m[1][1];
    second = -sin * matrix->m[0][1] + cos * matrix->m[1][1];
    matrix->m[0][1] = first;
    matrix->m[1][1] = second;
    first = cos * matrix->m[0][2] + sin * matrix->m[1][2];
    second = -sin * matrix->m[0][2] + cos * matrix->m[1][2];
    matrix->m[0][2] = first;
    matrix->m[1][2] = second;
    first = cos * matrix->m[0][3] + sin * matrix->m[1][3] + cosPart - sinPart;
    second = -sin * matrix->m[0][3] + cos * matrix->m[1][3] + cosPart + sinPart;
    matrix->m[0][3] = first;
    matrix->m[1][3] = second;
}

void MultiplyTranslation(math::MTX34* matrix, const TexSrt& srt) {
    matrix->m[0][3] += -srt.translationS;
    matrix->m[1][3] += srt.translationT;
}

void MultiplyScaleRotation(math::MTX34* matrix, const TexSrt& srt) {
    float sin, cos;
    float first, second;
    math::SinCosDeg(&sin, &cos, srt.rotation);
    float scaledCosS = srt.scaleS * cos;
    float scaledSinS = srt.scaleS * sin;
    float scaledCosT = srt.scaleT * cos;
    float scaledSinT = srt.scaleT * sin;
    first = scaledCosS * matrix->m[0][0] + scaledSinS * matrix->m[1][0];
    second = -scaledSinT * matrix->m[0][0] + scaledCosT * matrix->m[1][0];
    matrix->m[0][0] = first;
    matrix->m[1][0] = second;
    first = scaledCosS * matrix->m[0][1] + scaledSinS * matrix->m[1][1];
    second = -scaledSinT * matrix->m[0][1] + scaledCosT * matrix->m[1][1];
    matrix->m[0][1] = first;
    matrix->m[1][1] = second;
    first = scaledCosS * matrix->m[0][2] + scaledSinS * matrix->m[1][2];
    second = -scaledSinT * matrix->m[0][2] + scaledCosT * matrix->m[1][2];
    matrix->m[0][2] = first;
    matrix->m[1][2] = second;
    first = scaledCosS * (matrix->m[0][3] - 0.5f) + scaledSinS * (matrix->m[1][3] - 0.5f) + 0.5f * srt.scaleS;
    second = -scaledSinT * (matrix->m[0][3] - 0.5f) + scaledCosT * (matrix->m[1][3] - 0.5f) - 0.5f * srt.scaleT + 1.0f;
    matrix->m[0][3] = first;
    matrix->m[1][3] = second;
}

void MultiplyRotationTranslation(math::MTX34* matrix, const TexSrt& srt) {
    float sin, cos;
    float first, second;
    math::SinCosDeg(&sin, &cos, srt.rotation);
    float sinPart = 0.5f * sin - 0.5f;
    float cosPart = -0.5f * cos;
    first = cos * matrix->m[0][0] + sin * matrix->m[1][0];
    second = -sin * matrix->m[0][0] + cos * matrix->m[1][0];
    matrix->m[0][0] = first;
    matrix->m[1][0] = second;
    first = cos * matrix->m[0][1] + sin * matrix->m[1][1];
    second = -sin * matrix->m[0][1] + cos * matrix->m[1][1];
    matrix->m[0][1] = first;
    matrix->m[1][1] = second;
    first = cos * matrix->m[0][2] + sin * matrix->m[1][2];
    second = -sin * matrix->m[0][2] + cos * matrix->m[1][2];
    matrix->m[0][2] = first;
    matrix->m[1][2] = second;
    first = cos * matrix->m[0][3] + sin * matrix->m[1][3] + cosPart - sinPart - srt.translationS;
    second = -sin * matrix->m[0][3] + cos * matrix->m[1][3] + cosPart + sinPart + srt.translationT;
    matrix->m[0][3] = first;
    matrix->m[1][3] = second;
}

void MultiplyScaleTranslation(math::MTX34* matrix, const TexSrt& srt) {
    matrix->m[0][0] *= srt.scaleS;
    matrix->m[0][1] *= srt.scaleS;
    matrix->m[0][2] *= srt.scaleS;
    matrix->m[0][3] = srt.scaleS * (matrix->m[0][3] - srt.translationS);
    matrix->m[1][0] *= srt.scaleT;
    matrix->m[1][1] *= srt.scaleT;
    matrix->m[1][2] *= srt.scaleT;
    matrix->m[1][3] = srt.scaleT * (matrix->m[1][3] + srt.translationT - 1.0f) + 1.0f;
}

void MultiplyAll(math::MTX34* matrix, const TexSrt& srt) {
    float sin, cos;
    float first, second;
    math::SinCosDeg(&sin, &cos, srt.rotation);
    float scaledCosS = srt.scaleS * cos;
    float scaledSinS = srt.scaleS * sin;
    float scaledCosT = srt.scaleT * cos;
    float scaledSinT = srt.scaleT * sin;
    first = scaledCosS * matrix->m[0][0] + scaledSinS * matrix->m[1][0];
    second = -scaledSinT * matrix->m[0][0] + scaledCosT * matrix->m[1][0];
    matrix->m[0][0] = first;
    matrix->m[1][0] = second;
    first = scaledCosS * matrix->m[0][1] + scaledSinS * matrix->m[1][1];
    second = -scaledSinT * matrix->m[0][1] + scaledCosT * matrix->m[1][1];
    matrix->m[0][1] = first;
    matrix->m[1][1] = second;
    first = scaledCosS * matrix->m[0][2] + scaledSinS * matrix->m[1][2];
    second = -scaledSinT * matrix->m[0][2] + scaledCosT * matrix->m[1][2];
    matrix->m[0][2] = first;
    matrix->m[1][2] = second;
    first = scaledCosS * (matrix->m[0][3] - 0.5f) + scaledSinS * (matrix->m[1][3] - 0.5f) + (0.5f
        - srt.translationS) * srt.scaleS;
    second = -scaledSinT * (0.5f + matrix->m[0][3]) + scaledCosT * (matrix->m[1][3] - 0.5f) - (0.5f
        - srt.translationT) * srt.scaleT + 1.0f;
    matrix->m[0][3] = first;
    matrix->m[1][3] = second;
}

} // namespace

typedef void (*CalcTexMtxFunc)(math::MTX34* matrix, const TexSrt& srt);

bool CalcTexMtx_Maya(math::MTX34* matrix, bool isSet, const TexSrt& srt, TexSrt::Flags flags) {
    u32 identity = flags >> 1 & 7;
    if (identity == 7) {
        return false;
    }
    if (isSet) {
        static const CalcTexMtxFunc FUNCTIONS[] = {
            SetAll,
            SetRotationTranslation,
            SetScaleTranslation,
            SetTranslation,
            SetScaleRotation,
            SetRotation,
            SetScale,
        };
        FUNCTIONS[identity](matrix, srt);
    } else {
        static const CalcTexMtxFunc FUNCTIONS[] = {
            MultiplyAll,
            MultiplyRotationTranslation,
            MultiplyScaleTranslation,
            MultiplyTranslation,
            MultiplyScaleRotation,
            MultiplyRotation,
            MultiplyScale,
        };
        FUNCTIONS[identity](matrix, srt);
    }
    matrix->m[2][0] = 0.0f;
    matrix->m[2][1] = 0.0f;
    matrix->m[2][2] = 1.0f;
    matrix->m[2][3] = 0.0f;
    return true;
}

u32 CalcWorldMtx_Maya_SSC_Apply(math::MTX34* world, math::VEC3* scale, const math::MTX34* parent,
                                const math::VEC3* parentScale, u32 attributes, const ChrAnmResult* result) {
    u32 flags = result->flags;
    u32 newAttributes = attributes;
    if ((flags & ChrAnmResult::FLAG_MTX_IDENT) || (flags & ChrAnmResult::FLAG_ROT_TRANS_ZERO)) {
        math::MTX34Copy(world, parent);
    } else if (flags & ChrAnmResult::FLAG_ROT_ZERO) {
        if (WorldMtxAttr::IsScaleOne(attributes)) {
            math::VEC3 translation(result->transform.m[0][3], result->transform.m[1][3], result->transform.m[2][3]);
            math::MTX34Trans(world, parent, &translation);
        } else {
            math::VEC3 translation(parentScale->x * result->transform.m[0][3],
                                   parentScale->y * result->transform.m[1][3],
                                   parentScale->z * result->transform.m[2][3]);
            math::MTX34Trans(world, parent, &translation);
        }
    } else if (WorldMtxAttr::IsScaleOne(attributes)) {
        math::MTX34Mult(world, parent, &result->transform);
    } else {
        math::MTX34 scaled;
        math::MTX34Copy(&scaled, &result->transform);
        scaled.m[0][3] *= parentScale->x;
        scaled.m[1][3] *= parentScale->y;
        scaled.m[2][3] *= parentScale->z;
        math::MTX34Mult(world, parent, &scaled);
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
