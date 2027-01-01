#include "nw4hbm/lyt.h"

#include "revolution/gx.h"
#include "revolution/gx/GXVertex.h"
#include <string.h>

namespace nw4hbm {
namespace lyt {

namespace detail {

bool EqualsResName(const char* a, const char* b) {
    return strncmp(a, b, 16) == 0;
}

bool EqualsMaterialName(const char* a, const char* b) {
    return strncmp(a, b, 20) == 0;
}

bool TestFileHeader(const res::BinaryFileHeader& header) {
    return header.byteOrder == 0xFEFF && header.version == 8;
}

bool TestFileHeader(const res::BinaryFileHeader& header, u32 signature) {
    return static_cast<u32>(GetSignatureInt(header.signature)) == signature && TestFileHeader(header);
}

TexCoordAry::TexCoordAry() : capacity_(0), size_(0), array_(NULL) {}

void TexCoordAry::Free() {
    if (array_ != NULL) {
        Layout::FreeMemory(array_);
        array_ = NULL;
        capacity_ = 0;
        size_ = 0;
    }
}

void TexCoordAry::Reserve(u8 count) {
    if (capacity_ < count) {
        Free();
        array_ = static_cast<TexCoord*>(Layout::AllocMemory(count * sizeof(TexCoord)));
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
    size_ = ut::Max(size_, count);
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

    GXPosition2f32(position.x + size.width, position.y + size.height);
    if (colors != NULL) {
        GXColor1u32(colors[CORNER_RIGHT_BOTTOM]);
    }
    for (int i = 0; i < texCoordCount; i++) {
        GXTexCoord2f32(texCoords[i][CORNER_RIGHT_BOTTOM].x, texCoords[i][CORNER_RIGHT_BOTTOM].y);
    }

    GXPosition2f32(position.x, position.y + size.height);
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

void DrawLine(const math::VEC2& position, const Size& size, ut::Color color) {
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanMatColor(GX_COLOR0A0, color);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetNumIndStages(0);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
    GXSetLineWidth(6, GX_TO_ZERO);

    GXBegin(GX_LINESTRIP, GX_VTXFMT0, 5);
    GXPosition2f32(position.x, position.y);
    GXPosition2f32(position.x + size.width, position.y);
    GXPosition2f32(position.x + size.width, position.y + size.height);
    GXPosition2f32(position.x, position.y + size.height);
    GXPosition2f32(position.x, position.y);
    GXEnd();
}

void InitGXTexObjFromTPL(GXTexObj* texture, TPLPalette* file, u32 index) {
    if (file->descriptorArray < reinterpret_cast<TPLDescriptor*>(0x80000000)) { // Still an offset
        TPLBind(file);
    }
    TPLDescriptor* image = TPLGet(file, index);
    GXBool hasMipMap = image->textureHeader->minLod != image->textureHeader->maxLod ? TRUE : FALSE;
    if (image->clutHeader != NULL) {
        GXInitTexObjCI(texture, image->textureHeader->data, image->textureHeader->width, image->textureHeader->height,
                       static_cast<GXCITexFmt>(image->textureHeader->format), image->textureHeader->wrapS,
                       image->textureHeader->wrapT, hasMipMap, 0);
        GXInitTexObjUserData(texture, image->clutHeader);
    } else {
        GXInitTexObj(texture, image->textureHeader->data, image->textureHeader->width, image->textureHeader->height,
                     static_cast<GXTexFmt>(image->textureHeader->format), image->textureHeader->wrapS,
                     image->textureHeader->wrapT, hasMipMap);
    }
    GXInitTexObjLOD(texture, image->textureHeader->minFilter, image->textureHeader->magFilter,
                    image->textureHeader->minLod, image->textureHeader->maxLod, image->textureHeader->lodBias, FALSE,
                    image->textureHeader->edgeLodEnable, GX_ANISO_1);
}

} // namespace detail

} // namespace lyt
} // namespace nw4hbm
