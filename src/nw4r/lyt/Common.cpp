#include "nw4r/lyt.h"

#include "revolution/gx.h"
#include "revolution/gx/GXVertex.h"
#include <string.h>

namespace nw4r {
namespace lyt {

namespace detail {

bool EqualsResName(const char* a, const char* b) {
    return strncmp(a, b, 16) == 0;
}

bool EqualsMaterialName(const char* a, const char* b) {
    return strncmp(a, b, 20) == 0;
}

bool TestFileHeader(const res::BinaryFileHeader& header) {
    return header.byteOrder == 0xFEFF;
}

bool TestFileHeader(const res::BinaryFileHeader& header, u32 signature) {
    return GetSignatureInt(header.signature) == signature && TestFileHeader(header);
}

TexCoordAry::TexCoordAry() : capacity_(0), size_(0), array_(NULL) {}

void TexCoordAry::Free() {
    if (array_ != NULL) {
        Layout::DeleteObject(array_);
        array_ = NULL;
        capacity_ = 0;
        size_ = 0;
    }
}

void TexCoordAry::Reserve(u8 count) {
    if (capacity_ < count) {
        Free();
        void* memory = Layout::AllocMemory(count * sizeof(TexCoord));
        array_ = memory != NULL ? static_cast<TexCoord*>(memory) : NULL;
        if (array_ != NULL) {
            capacity_ = count;
        }
    }
}

void TexCoordAry::SetSize(u8 count) {
    if (array_ != NULL && count <= capacity_) {
        static TexCoord wholeTexture = {
            math::VEC2(0.0f, 0.0f),
            math::VEC2(1.0f, 0.0f),
            math::VEC2(0.0f, 1.0f),
            math::VEC2(1.0f, 1.0f),
        };
        for (int i = size_; i < count; i++) {
            for (int corner = 0; corner < CORNER_COUNT; corner++) {
                array_[i][corner] = wholeTexture[corner];
            }
        }
        size_ = count;
    }
}

void TexCoordAry::Copy(const void* source, u8 count) {
    size_ = ut::Max<u8>(size_, count);
    const TexCoord* coords = static_cast<const TexCoord*>(source);
    for (int i = 0; i < count; i++) {
        for (int corner = 0; corner < CORNER_COUNT; corner++) {
            array_[i][corner] = coords[i][corner];
        }
    }
}

bool IsModulateVertexColor(ut::Color* colors, u8 alpha) {
    if (alpha != 0xFF) {
        return true;
    }
    if (colors != NULL && (colors[CORNER_LEFT_TOP] != 0xFFFFFFFF || colors[CORNER_RIGHT_TOP] != 0xFFFFFFFF ||
                           colors[CORNER_LEFT_BOTTOM] != 0xFFFFFFFF || colors[CORNER_RIGHT_BOTTOM] != 0xFFFFFFFF)) {
        return true;
    }
    return false;
}

ut::Color MultipleAlpha(ut::Color color, u8 alpha) {
    ut::Color result = color;
    if (alpha != 0xFF) {
        result.a = color.a * alpha / 0xFF;
    }
    return result;
}

void MultipleAlpha(ut::Color* result, const ut::Color* colors, u8 alpha) {
    for (int i = 0; i < CORNER_COUNT; i++) {
        result[i] = MultipleAlpha(colors[i], alpha);
    }
}

void SetVertexFormat(bool hasColors, u8 texCoordCount) {
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    if (hasColors) {
        GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    }
    for (int i = 0; i < texCoordCount; i++) {
        GXSetVtxDesc(static_cast<GXAttr>(GX_VA_TEX0 + i), GX_DIRECT);
    }
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
    if (hasColors) {
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    }
    for (int i = 0; i < texCoordCount; i++) {
        GXSetVtxAttrFmt(GX_VTXFMT0, static_cast<GXAttr>(GX_VA_TEX0 + i), GX_TEX_ST, GX_F32, 0);
    }
}

void DrawQuad(const math::VEC2& position, const Size& size, u8 texCoordCount, const TexCoord* texCoords,
              const ut::Color* colors) {
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);

    GXPosition2f32(position.x, position.y);
    if (colors != NULL) {
        GXColor1u32(colors[CORNER_LEFT_TOP]);
    }
    for (int i = 0; i < texCoordCount; i++) {
        GXTexCoord2f32(texCoords[i][CORNER_LEFT_TOP].x, texCoords[i][CORNER_LEFT_TOP].y);
    }

    GXPosition2f32(position.x + size.width, position.y);
    if (colors != NULL) {
        GXColor1u32(colors[CORNER_RIGHT_TOP]);
    }
    for (int i = 0; i < texCoordCount; i++) {
        GXTexCoord2f32(texCoords[i][CORNER_RIGHT_TOP].x, texCoords[i][CORNER_RIGHT_TOP].y);
    }

    GXPosition2f32(position.x + size.width, position.y - size.height);
    if (colors != NULL) {
        GXColor1u32(colors[CORNER_RIGHT_BOTTOM]);
    }
    for (int i = 0; i < texCoordCount; i++) {
        GXTexCoord2f32(texCoords[i][CORNER_RIGHT_BOTTOM].x, texCoords[i][CORNER_RIGHT_BOTTOM].y);
    }

    GXPosition2f32(position.x, position.y - size.height);
    if (colors != NULL) {
        GXColor1u32(colors[CORNER_LEFT_BOTTOM]);
    }
    for (int i = 0; i < texCoordCount; i++) {
        GXTexCoord2f32(texCoords[i][CORNER_LEFT_BOTTOM].x, texCoords[i][CORNER_LEFT_BOTTOM].y);
    }

    GXEnd();
}

void DrawQuad(const math::VEC2& position, const Size& size, u8 texCoordCount, const TexCoord* texCoords,
              const ut::Color* colors, u8 alpha) {
    ut::Color mixedColors[CORNER_COUNT];
    if (colors != NULL) {
        MultipleAlpha(mixedColors, colors, alpha);
    }
    DrawQuad(position, size, texCoordCount, texCoords, colors != NULL ? mixedColors : NULL);
}

} // namespace detail

} // namespace lyt
} // namespace nw4r
