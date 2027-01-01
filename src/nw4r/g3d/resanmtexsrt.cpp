#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

namespace {

// Returns the flags of TexSrt
inline u32 MakeResult(TexSrt* result, const ResAnmTexSrtTexData* texture, float frame) {
    int index = 0;
    u32 flags = texture->flags;
    TexSrt& srt = *result;

    if (!(flags & ResAnmTexSrtTexData::FLAG_SCALE_ONE)) {
        bool isConstantS = flags & ResAnmTexSrtTexData::FLAG_CONSTANT_SCALE_S;
        srt.scaleS = detail::GetResAnmResult(&texture->values[index++], frame, isConstantS);
        if (flags & ResAnmTexSrtTexData::FLAG_SCALE_UNIFORM) {
            srt.scaleT = srt.scaleS;
        } else {
            bool isConstantT = flags & ResAnmTexSrtTexData::FLAG_CONSTANT_SCALE_T;
            srt.scaleT = detail::GetResAnmResult(&texture->values[index++], frame, isConstantT);
        }
    } else {
        srt.scaleS = 1.0f;
        srt.scaleT = 1.0f;
    }

    if (!(flags & ResAnmTexSrtTexData::FLAG_ROTATION_ZERO)) {
        bool isConstant = flags & ResAnmTexSrtTexData::FLAG_CONSTANT_ROTATION;
        srt.rotation = detail::GetResAnmResult(&texture->values[index++], frame, isConstant);
    } else {
        srt.rotation = 0.0f;
    }

    if (!(flags & ResAnmTexSrtTexData::FLAG_TRANSLATION_ZERO)) {
        bool isConstantS = flags & ResAnmTexSrtTexData::FLAG_CONSTANT_TRANSLATION_S;
        bool isConstantT = flags & ResAnmTexSrtTexData::FLAG_CONSTANT_TRANSLATION_T;
        srt.translationS = detail::GetResAnmResult(&texture->values[index++], frame, isConstantS);
        srt.translationT = detail::GetResAnmResult(&texture->values[index++], frame, isConstantT);
    } else {
        srt.translationS = 0.0f;
        srt.translationT = 0.0f;
    }

    return flags & (ResAnmTexSrtTexData::FLAG_EXISTS | ResAnmTexSrtTexData::FLAG_SCALE_ONE |
                    ResAnmTexSrtTexData::FLAG_ROTATION_ZERO | ResAnmTexSrtTexData::FLAG_TRANSLATION_ZERO);
}

} // namespace

void ResAnmTexSrt::GetAnmResult(TexSrtAnmResult* result, u32 index, float frame) const {
    const ResAnmTexSrtMatData* material = GetMatAnm(index);
    const s32* offset = material->textureOffsets;
    u32 flags = material->flags;
    u32 indirectFlags = material->indirectFlags;
    result->flags = 0;
    result->indirectFlags = 0;
    result->matrixMode = ref().matrixMode;

    int i;
    for (i = 0; flags != 0; flags >>= 1, i++) {
        if (!(flags & 1)) {
            continue;
        }
        int matrix = i;
        const ResAnmTexSrtTexData* texture =
            reinterpret_cast<const ResAnmTexSrtTexData*>(detail::AddOffset(material, *offset++));
        u32 value = MakeResult(&result->matrices[matrix], texture, frame);
        result->flags |= value << (i * TexSrt::FLAG_COUNT);
    }
    for (i = 0; indirectFlags != 0; indirectFlags >>= 1, i++) {
        if (!(indirectFlags & 1)) {
            continue;
        }
        int matrix = i + TexSrtAnmResult::MATRIX_COUNT;
        const ResAnmTexSrtTexData* texture =
            reinterpret_cast<const ResAnmTexSrtTexData*>(detail::AddOffset(material, *offset++));
        u32 value = MakeResult(&result->matrices[matrix], texture, frame);
        result->indirectFlags |= value << (i * TexSrt::FLAG_COUNT);
    }
}

} // namespace g3d
} // namespace nw4r
