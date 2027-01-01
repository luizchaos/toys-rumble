#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

ResFile ResAnmTexPat::GetParent() const {
    return GetObject<ResFile>(ref().fileOffset);
}

namespace {

const ResAnmTexPatFrameData* SearchFrame(const ResAnmTexPatFramesData* animation, float frame) {
    const ResAnmTexPatFrameData& first = animation->frames[0];
    const ResAnmTexPatFrameData& last = animation->frames[animation->count - 1];
    if (frame <= first.frame) {
        return &first;
    }
    if (last.frame <= frame) {
        return &last;
    }

    // Starts where the frame would be if the distances were all equal
    float distance = frame - first.frame;
    float count = math::U16ToF32(animation->count);
    float estimate = distance * count * animation->inverseRange;
    u16 index = math::F32ToU16(estimate);
    const ResAnmTexPatFrameData* result = &animation->frames[index];
    if (frame < result->frame) {
        do {
            result--;
        } while (frame < result->frame);
    } else {
        do {
            result++;
        } while (result->frame <= frame);
        result--;
    }
    return result;
}

} // namespace

void ResAnmTexPat::GetAnmResult(TexPatAnmResult* result, u32 index, float frame) const {
    (void)GetParent();
    const ResAnmTexPatMatData* material = GetMatAnm(index);
    const ResAnmTexPatMatData::Animation* animation = material->animations;
    u32 flags = material->flags;
    const ResAnmTexPatData& data = ref();
    const ResTex* textures = GetPointer<ResTex>(data.texturesOffset);
    const ResPltt* palettes = GetPointer<ResPltt>(data.palettesOffset);
    result->textureExists = 0;
    result->paletteExists = 0;

    for (int i = 0; i < TexPatAnmResult::TEXTURE_COUNT; flags >>= ResAnmTexPatMatData::FLAG_COUNT, i++) {
        if (!(flags & ResAnmTexPatMatData::FLAG_EXISTS)) {
            continue;
        }
        int textureIndex, paletteIndex;
        if (flags & ResAnmTexPatMatData::FLAG_CONSTANT) {
            textureIndex = animation->constant.texture;
            paletteIndex = animation->constant.palette;
        } else {
            const ResAnmTexPatFramesData* frames =
                static_cast<const ResAnmTexPatFramesData*>(detail::AddOffset(material, animation->offset));
            const ResAnmTexPatFrameData* current = SearchFrame(frames, frame);
            textureIndex = current->texture;
            paletteIndex = current->palette;
        }

        u32 mask = 1 << i;
        if (flags & ResAnmTexPatMatData::FLAG_TEXTURE) {
            ResTex texture(textures[textureIndex]);
            if (texture.IsValid()) {
                result->textures[i] = texture;
                result->textureExists |= mask;
            }
        }
        if (flags & ResAnmTexPatMatData::FLAG_PALETTE) {
            ResPltt palette(palettes[paletteIndex]);
            if (palette.IsValid()) {
                result->palettes[i] = palette;
                result->paletteExists |= mask;
            }
        }
        animation++;
    }
}

// Finds the textures by their names. Returns whether nothing is missing.
bool ResAnmTexPat::Bind(const ResFile file) {
    const ResAnmTexPatData& data = ref();
    int textureCount = data.textureCount;
    int paletteCount = data.paletteCount;
    s32* textureNames = GetPointer<s32>(ref().textureNamesOffset);
    s32* paletteNames = GetPointer<s32>(ref().paletteNamesOffset);
    ResTex* textures = GetPointer<ResTex>(ref().texturesOffset);
    ResPltt* palettes = GetPointer<ResPltt>(ref().palettesOffset);
    int boundCount = 0;
    for (int i = 0; i < textureCount; i++) {
        ResTex current(textures[i]);
        if (current.IsValid()) {
            boundCount++;
        } else {
            ResTex found = file.GetResTex(detail::GetName(textureNames, i));
            if (found.IsValid()) {
                textures[i] = found;
                boundCount++;
            }
        }
    }
    for (int i = 0; i < paletteCount; i++) {
        ResPltt current(palettes[i]);
        if (current.IsValid()) {
            boundCount++;
        } else {
            ResPltt found = file.GetResPltt(detail::GetName(paletteNames, i));
            if (found.IsValid()) {
                palettes[i] = found;
                boundCount++;
            }
        }
    }
    return boundCount == textureCount + paletteCount;
}

void ResAnmTexPat::Release() {
    const ResAnmTexPatData& data = ref();
    int textureCount = data.textureCount;
    int paletteCount = data.paletteCount;
    ResTex* textures = GetPointer<ResTex>(ref().texturesOffset);
    ResPltt* palettes = GetPointer<ResPltt>(ref().palettesOffset);
    for (int i = 0; i < textureCount; i++) {
        textures[i] = ResTex(NULL);
    }
    for (int i = 0; i < paletteCount; i++) {
        palettes[i] = ResPltt(NULL);
    }
}

} // namespace g3d
} // namespace nw4r
