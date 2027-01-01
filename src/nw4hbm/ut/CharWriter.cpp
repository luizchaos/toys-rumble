#include "nw4hbm/ut.h"

#include "revolution/gx/GXVertex.h"

namespace nw4hbm {
namespace ut {

namespace {

void SetupGXCommon() {
    static Color fog = 0;

    GXSetFog(GX_FOG_NONE, 0.0f, 0.0f, 0.0f, 0.0f, fog);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetZTexture(GX_ZT_DISABLE, GX_TF_Z8, 0);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_COLOR1A1, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumTexGens(1);
    GXSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    GXSetNumIndStages(0);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
}

// The result of a stage is a + (b - a) * c + d
inline void SetTevAdd(GXTevStageID stage, GXTevRegID result) {
    GXSetTevColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, result);
    GXSetTevAlphaOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, result);
}

} // namespace

CharWriter::LoadingTexture CharWriter::sLoadingTexture;

CharWriter::CharWriter() : alpha_(255), isWidthFixed_(false), fixedWidth_(0.0f), font_(NULL) {
    ResetTextureCache();
    ResetColorMapping();
    SetGradationMode(GRADATION_NONE);
    SetTextColor(Color(0xFFFFFFFF));
    SetScale(1.0f, 1.0f);
    SetCursor(0.0f, 0.0f, 0.0f);
    EnableLinearFilter(true, true);
}

CharWriter::~CharWriter() {}

void CharWriter::SetFont(const Font& font) {
    font_ = &font;
}

const Font* CharWriter::GetFont() const {
    return font_;
}

void CharWriter::SetupGX() {
    ResetTextureCache();
    if (colorMapping_.min != COLOR_MAPPING_MIN || colorMapping_.max != COLOR_MAPPING_MAX) {
        SetupGXWithColorMapping(colorMapping_.min, colorMapping_.max);
    } else if (font_ != NULL) {
        switch (font_->GetTextureFormat()) {
        case GX_TF_I4:
        case GX_TF_I8:
            SetupGXForI();
            break;
        case GX_TF_IA4:
        case GX_TF_IA8:
            SetupGXDefault();
            break;
        case GX_TF_RGB565:
        case GX_TF_RGB5A3:
        case GX_TF_RGBA8:
            SetupGXForRGBA();
            break;
        default:
            SetupGXDefault();
            break;
        }
    } else {
        SetupGXDefault();
    }
}

void CharWriter::SetColorMapping(Color min, Color max) {
    colorMapping_.min = min;
    colorMapping_.max = max;
}

void CharWriter::ResetColorMapping() {
    SetColorMapping(COLOR_MAPPING_MIN, COLOR_MAPPING_MAX);
}

void CharWriter::ResetTextureCache() {
    sLoadingTexture.Reset();
}

void CharWriter::SetGradationMode(GradationMode mode) {
    textColor_.gradationMode = mode;
    UpdateVertexColor();
}

void CharWriter::SetTextColor(Color color) {
    textColor_.start = color;
    UpdateVertexColor();
}

void CharWriter::SetTextColor(Color start, Color end) {
    textColor_.start = start;
    textColor_.end = end;
    UpdateVertexColor();
}

void CharWriter::SetScale(float x, float y) {
    scale_.x = x;
    scale_.y = y;
}

float CharWriter::GetScaleX() const {
    return scale_.x;
}

float CharWriter::GetScaleY() const {
    return scale_.y;
}

void CharWriter::SetFontSize(float width, float height) {
    SetScale(width / font_->GetWidth(), height / font_->GetHeight());
}

float CharWriter::GetFontWidth() const {
    return font_->GetWidth() * scale_.x;
}

float CharWriter::GetFontHeight() const {
    return font_->GetHeight() * scale_.y;
}

float CharWriter::GetFontAscent() const {
    return font_->GetAscent() * scale_.y;
}

void CharWriter::EnableLinearFilter(bool atSmall, bool atLarge) {
    filter_.atSmall = atSmall ? GX_LINEAR : GX_NEAR;
    filter_.atLarge = atLarge ? GX_LINEAR : GX_NEAR;
}

bool CharWriter::IsWidthFixed() const {
    return isWidthFixed_;
}

float CharWriter::GetFixedWidth() const {
    return fixedWidth_;
}

float CharWriter::Print(u16 character) {
    Glyph glyph;
    float width;
    float left;
    font_->GetGlyph(&glyph, character);
    CharWidths& widths = glyph.widths;
    if (isWidthFixed_) {
        const float margin = (fixedWidth_ - widths.charWidth * scale_.x) / 2;
        width = fixedWidth_;
        left = margin + widths.left * scale_.x;
    } else {
        width = widths.charWidth * scale_.x;
        left = widths.left * scale_.x;
    }
    PrintGlyph(cursor_.x + left, cursor_.y, cursor_.z, glyph);
    cursor_.x += width;
    return width;
}

void CharWriter::SetCursor(float x, float y) {
    cursor_.x = x;
    cursor_.y = y;
}

void CharWriter::SetCursor(float x, float y, float z) {
    cursor_.x = x;
    cursor_.y = y;
    cursor_.z = z;
}

void CharWriter::SetCursorX(float x) {
    cursor_.x = x;
}

void CharWriter::SetCursorY(float y) {
    cursor_.y = y;
}

void CharWriter::MoveCursorX(float distance) {
    cursor_.x += distance;
}

void CharWriter::MoveCursorY(float distance) {
    cursor_.y += distance;
}

float CharWriter::GetCursorX() const {
    return cursor_.x;
}

float CharWriter::GetCursorY() const {
    return cursor_.y;
}

void CharWriter::PrintGlyph(float x, float y, float z, const Glyph& glyph) {
    const float left = x;
    const float top = y;
    const float right = left + glyph.widths.glyphWidth * scale_.x;
    const float bottom = top + glyph.height * scale_.y;
    const float depth = z;
    const u16 texLeft = static_cast<u32>(glyph.cellX << 15) / glyph.textureWidth;
    const u16 texTop = static_cast<u32>(glyph.cellY << 15) / glyph.textureHeight;
    const u16 texRight = static_cast<u32>((glyph.cellX + glyph.widths.glyphWidth) << 15) / glyph.textureWidth;
    const u16 texBottom = static_cast<u32>((glyph.cellY + glyph.height) << 15) / glyph.textureHeight;

    LoadTexture(glyph, GX_TEXMAP0);

    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(left, top, depth);
    GXColor1u32(vertexColor_.leftTop);
    GXTexCoord2u16(texLeft, texTop);
    GXPosition3f32(right, top, depth);
    GXColor1u32(vertexColor_.rightTop);
    GXTexCoord2u16(texRight, texTop);
    GXPosition3f32(right, bottom, depth);
    GXColor1u32(vertexColor_.rightBottom);
    GXTexCoord2u16(texRight, texBottom);
    GXPosition3f32(left, bottom, depth);
    GXColor1u32(vertexColor_.leftBottom);
    GXTexCoord2u16(texLeft, texBottom);
    GXEnd();
}

void CharWriter::LoadTexture(const Glyph& glyph, GXTexMapID map) {
    LoadingTexture loading;
    loading.map = map;
    loading.texture = glyph.texture;
    loading.filter = filter_;
    if (loading != sLoadingTexture) {
        GXTexObj object;
        GXInitTexObj(&object, glyph.texture, glyph.textureWidth, glyph.textureHeight, glyph.textureFormat, GX_CLAMP,
                     GX_CLAMP, GX_FALSE);
        GXInitTexObjLOD(&object, filter_.atSmall, filter_.atLarge, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
        GXLoadTexObj(&object, map);
        sLoadingTexture = loading;
    }
}

void CharWriter::UpdateVertexColor() {
    vertexColor_.leftTop = textColor_.start;
    vertexColor_.rightTop = textColor_.gradationMode != GRADATION_HORIZONTAL ? textColor_.start : textColor_.end;
    vertexColor_.leftBottom = textColor_.gradationMode != GRADATION_VERTICAL ? textColor_.start : textColor_.end;
    vertexColor_.rightBottom = textColor_.gradationMode == GRADATION_NONE ? textColor_.start : textColor_.end;

    vertexColor_.leftTop.a = vertexColor_.leftTop.a * alpha_ / 255;
    vertexColor_.rightTop.a = vertexColor_.rightTop.a * alpha_ / 255;
    vertexColor_.leftBottom.a = vertexColor_.leftBottom.a * alpha_ / 255;
    vertexColor_.rightBottom.a = vertexColor_.rightBottom.a * alpha_ / 255;
}

void CharWriter::SetupVertexFormat() {
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U16, 15);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
}

void CharWriter::SetupGXDefault() {
    SetupGXCommon();

    GXSetNumTevStages(1);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);

    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_MODULATE);

    SetupVertexFormat();
}

void CharWriter::SetupGXWithColorMapping(Color min, Color max) {
    SetupGXCommon();

    GXSetNumTevStages(2);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevDirect(GX_TEVSTAGE1);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);

    // The mapping
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevColor(GX_TEVREG0, min);
    GXSetTevColor(GX_TEVREG1, max);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_C0, GX_CC_C1, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_A0, GX_CA_A1, GX_CA_TEXA, GX_CA_ZERO);
    SetTevAdd(GX_TEVSTAGE0, GX_TEVPREV);

    // By the color of the text
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_CPREV, GX_CC_RASC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_APREV, GX_CA_RASA, GX_CA_ZERO);
    SetTevAdd(GX_TEVSTAGE1, GX_TEVPREV);

    SetupVertexFormat();
}

void CharWriter::SetupGXForI() {
    SetupGXCommon();

    GXSetNumTevStages(1);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);

    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
    SetTevAdd(GX_TEVSTAGE0, GX_TEVPREV);

    SetupVertexFormat();
}

void CharWriter::SetupGXForRGBA() {
    SetupGXDefault();
}

} // namespace ut
} // namespace nw4hbm
