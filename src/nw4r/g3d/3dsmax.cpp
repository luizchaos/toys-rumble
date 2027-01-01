#include "nw4r/g3d_draw.h"

namespace nw4r {
namespace g3d {
namespace detail {
namespace dcc {
namespace {

// The matrices of a texture as 3ds Max makes them: all from the center.
// "Set" gives the matrix, and "Multiply" adds the change to the one that is there.

void SetScale(math::MTX34* matrix, const TexSrt& srt) {
    matrix->m[0][0] = srt.scaleS;
    matrix->m[0][1] = 0.0f;
    matrix->m[0][2] = 0.0f;
    matrix->m[0][3] = 0.5f * (1.0f - srt.scaleS);
    matrix->m[1][0] = 0.0f;
    matrix->m[1][1] = srt.scaleT;
    matrix->m[1][2] = 0.0f;
    matrix->m[1][3] = 0.5f * (1.0f - srt.scaleT);
}

void SetRotation(math::MTX34* matrix, const TexSrt& srt) {
    float sin, cos;
    math::SinCosDeg(&sin, &cos, srt.rotation);
    matrix->m[0][0] = cos;
    matrix->m[0][1] = sin;
    matrix->m[0][2] = 0.0f;
    matrix->m[0][3] = -0.5f * (cos + sin - 1.0f);
    matrix->m[1][0] = -sin;
    matrix->m[1][1] = cos;
    matrix->m[1][2] = 0.0f;
    matrix->m[1][3] = -0.5f * (-sin + cos - 1.0f);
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
    matrix->m[0][3] = -0.5f * (scaledCosS + scaledSinS - 1.0f);
    matrix->m[1][0] = -scaledSinT;
    matrix->m[1][1] = scaledCosT;
    matrix->m[1][2] = 0.0f;
    matrix->m[1][3] = -0.5f * (-scaledSinT + scaledCosT - 1.0f);
}

void SetRotationTranslation(math::MTX34* matrix, const TexSrt& srt) {
    float sin, cos;
    math::SinCosDeg(&sin, &cos, srt.rotation);
    matrix->m[0][0] = cos;
    matrix->m[0][1] = sin;
    matrix->m[0][2] = 0.0f;
    matrix->m[0][3] = -cos * (0.5f + srt.translationS) + sin * (srt.translationT - 0.5f) + 0.5f;
    matrix->m[1][0] = -sin;
    matrix->m[1][1] = cos;
    matrix->m[1][2] = 0.0f;
    matrix->m[1][3] = sin * (0.5f + srt.translationS) + cos * (srt.translationT - 0.5f) + 0.5f;
}

void SetScaleTranslation(math::MTX34* matrix, const TexSrt& srt) {
    matrix->m[0][0] = srt.scaleS;
    matrix->m[0][1] = 0.0f;
    matrix->m[0][2] = 0.0f;
    matrix->m[0][3] = -srt.scaleS * (0.5f + srt.translationS) + 0.5f;
    matrix->m[1][0] = 0.0f;
    matrix->m[1][1] = srt.scaleT;
    matrix->m[1][2] = 0.0f;
    matrix->m[1][3] = srt.scaleT * (srt.translationT - 0.5f) + 0.5f;
}

void SetAll(math::MTX34* matrix, const TexSrt& srt) {
    float sin, cos;
    math::SinCosDeg(&sin, &cos, srt.rotation);
    float scaledCosS = srt.scaleS * cos;
    float scaledSinS = srt.scaleS * sin;
    float scaledCosT = srt.scaleT * cos;
    float scaledSinT = srt.scaleT * sin;
    matrix->m[0][0] = scaledCosS;
    matrix->m[0][1] = scaledSinS;
    matrix->m[0][2] = 0.0f;
    matrix->m[0][3] = -scaledCosS * (0.5f + srt.translationS) + scaledSinS * (srt.translationT - 0.5f) + 0.5f;
    matrix->m[1][0] = -scaledSinT;
    matrix->m[1][1] = scaledCosT;
    matrix->m[1][2] = 0.0f;
    matrix->m[1][3] = scaledSinT * (0.5f + srt.translationS) + scaledCosT * (srt.translationT - 0.5f) + 0.5f;
}

void MultiplyScale(math::MTX34* matrix, const TexSrt& srt) {
    matrix->m[0][0] *= srt.scaleS;
    matrix->m[0][1] *= srt.scaleS;
    matrix->m[0][2] *= srt.scaleS;
    matrix->m[0][3] = srt.scaleS * (matrix->m[0][3] - 0.5f) + 0.5f;
    matrix->m[1][0] *= srt.scaleT;
    matrix->m[1][1] *= srt.scaleT;
    matrix->m[1][2] *= srt.scaleT;
    matrix->m[1][3] = srt.scaleT * (matrix->m[1][3] - 0.5f) + 0.5f;
}

void MultiplyRotation(math::MTX34* matrix, const TexSrt& srt) {
    float sin, cos;
    float first, second;
    math::SinCosDeg(&sin, &cos, srt.rotation);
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
    first = cos * (matrix->m[0][3] - 0.5f) + sin * (matrix->m[1][3] - 0.5f) + 0.5f;
    second = -sin * (matrix->m[0][3] - 0.5f) + cos * (matrix->m[1][3] - 0.5f) + 0.5f;
    matrix->m[0][3] = first;
    matrix->m[1][3] = second;
}

void MultiplyTranslation(math::MTX34* matrix, const TexSrt& srt) {
    matrix->m[0][3] -= srt.translationS;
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
    first = scaledCosS * (matrix->m[0][3] - 0.5f) + scaledSinS * (matrix->m[1][3] - 0.5f) + 0.5f;
    second = -scaledSinT * (matrix->m[0][3] - 0.5f) + scaledCosT * (matrix->m[1][3] - 0.5f) + 0.5f;
    matrix->m[0][3] = first;
    matrix->m[1][3] = second;
}

void MultiplyRotationTranslation(math::MTX34* matrix, const TexSrt& srt) {
    float sin, cos;
    float first, second;
    math::SinCosDeg(&sin, &cos, srt.rotation);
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
    first = cos * (matrix->m[0][3] - srt.translationS - 0.5f) + sin * (matrix->m[1][3] + srt.translationT - 0.5f)
        + 0.5f;
    second = -sin * (matrix->m[0][3] - srt.translationS - 0.5f) + cos * (matrix->m[1][3] + srt.translationT - 0.5f)
        + 0.5f;
    matrix->m[0][3] = first;
    matrix->m[1][3] = second;
}

// The last line multiplies where the others only store, as in the original
void MultiplyScaleTranslation(math::MTX34* matrix, const TexSrt& srt) {
    matrix->m[0][0] *= srt.scaleS;
    matrix->m[0][1] *= srt.scaleS;
    matrix->m[0][2] *= srt.scaleS;
    matrix->m[0][3] = srt.scaleS * (matrix->m[0][3] - srt.translationS - 0.5f) + 0.5f;
    matrix->m[1][0] *= srt.scaleT;
    matrix->m[1][1] *= srt.scaleT;
    matrix->m[1][2] *= srt.scaleT;
    matrix->m[1][3] *= srt.scaleT * (matrix->m[1][3] + srt.translationT - 0.5f) + 0.5f;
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
    first = scaledCosS * (matrix->m[0][3] - srt.translationS - 0.5f) + scaledSinS * (matrix->m[1][3]
        + srt.translationT - 0.5f) + 0.5f;
    second = -scaledSinT * (matrix->m[0][3] - srt.translationS - 0.5f) + scaledCosT * (matrix->m[1][3]
        + srt.translationT - 0.5f) + 0.5f;
    matrix->m[0][3] = first;
    matrix->m[1][3] = second;
}

} // namespace

typedef void (*CalcTexMtxFunc)(math::MTX34* matrix, const TexSrt& srt);

bool CalcTexMtx_3dsmax(math::MTX34* matrix, bool isSet, const TexSrt& srt, TexSrt::Flags flags) {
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

} // namespace dcc
} // namespace detail
} // namespace g3d
} // namespace nw4r
