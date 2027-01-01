#include "nw4r/ut.h"

namespace nw4r {
namespace ut {

namespace {

void SetupGXCommon() {
    static const Color fog = 0;

    GXSetFog(GX_FOG_NONE, 0.0f, 0.0f, 0.0f, 0.0f, fog);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetZTexture(GX_ZT_DISABLE, GX_TF_Z8, 0);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanCtrl(GX_COLOR1A1, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumTexGens(1);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetNumIndStages(0);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
}

// The result of a stage is a + (b - a) * c + d
inline void SetTevAdd(GXTevStageID stage, GXTevRegID result) {
    GXSetTevColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, result);
    GXSetTevAlphaOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, result);
}

} // namespace

CharWriter::CharWriter() : alpha_(255), isWidthFixed_(false), fixedWidth_(0.0f), font_(NULL) {
    sLoadingTexture.Reset();
    ResetColorMapping();
    SetGradationMode(GRADATION_NONE);
    SetTextColor(Color(0xFFFFFFFF));
    SetScale(1.0f, 1.0f);
    SetCursor(0.0f, 0.0f, 0.0f);
    EnableLinearFilter(true, true);
}

CharWriter::~CharWriter() {}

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

void CharWriter::SetupGXForDisplayList() {
    ResetTextureCache();
    if (colorMapping_.min != COLOR_MAPPING_MIN || colorMapping_.max != COLOR_MAPPING_MAX) {
        GXSetTevColor(GX_TEVREG0, textColor_.start);
        GXSetTevKColor(GX_KCOLOR0, textColor_.end);
        GXSetTevColor(GX_TEVREG1, colorMapping_.min);
        GXSetTevKColor(GX_KCOLOR1, colorMapping_.max);
        SetupGXForDisplayListWithColorMapping();
    } else {
        GXSetTevColor(GX_TEVREG0, textColor_.start);
        GXSetTevColor(GX_TEVREG1, textColor_.end);
        if (font_ != NULL) {
            switch (font_->GetTextureFormat()) {
            case GX_TF_I4:
            case GX_TF_I8:
                SetupGXForDisplayListForI();
                break;
            case GX_TF_IA4:
            case GX_TF_IA8:
                SetupGXForDisplayListDefault();
                break;
            case GX_TF_RGB565:
            case GX_TF_RGB5A3:
            case GX_TF_RGBA8:
                SetupGXForDisplayListForRGBA();
                break;
            default:
                SetupGXForDisplayListDefault();
                break;
            }
        } else {
            SetupGXForDisplayListDefault();
        }
    }
}

void CharWriter::SetFontSize(float width, float height) {
    SetScale(width / font_->GetWidth(), height / font_->GetHeight());
}

void CharWriter::SetFontSize(float height) {
    const float scale = height / font_->GetHeight();
    SetScale(scale, scale);
}

float CharWriter::GetFontWidth() const {
    return scale_.x * font_->GetWidth();
}

float CharWriter::GetFontHeight() const {
    return scale_.y * font_->GetHeight();
}

float CharWriter::GetFontAscent() const {
    return scale_.y * font_->GetAscent();
}

void CharWriter::EnableLinearFilter(bool atSmall, bool atLarge) {
    filter_.atSmall = atSmall ? GX_LINEAR : GX_NEAR;
    filter_.atLarge = atLarge ? GX_LINEAR : GX_NEAR;
}

void CharWriter::UpdateVertexColor() {
    const GradationMode none = GRADATION_NONE;
    vertexColor_.leftTop = textColor_.start;
    vertexColor_.rightTop = textColor_.gradationMode != GRADATION_HORIZONTAL ? textColor_.start : textColor_.end;
    vertexColor_.leftBottom = textColor_.gradationMode != GRADATION_VERTICAL ? textColor_.start : textColor_.end;
    vertexColor_.rightBottom = textColor_.gradationMode == none ? textColor_.start : textColor_.end;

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

// In a display list, the color of a vertex only says how much it has of the end color of the text

void CharWriter::SetupGXForDisplayListDefault() {
    SetupGXCommon();

    GXSetNumTevStages(2);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevDirect(GX_TEVSTAGE1);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);

    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_C0, GX_CC_C1, GX_CC_RASC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_A0, GX_CA_A1, GX_CA_RASA, GX_CA_ZERO);
    SetTevAdd(GX_TEVSTAGE0, GX_TEVPREV);

    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevOp(GX_TEVSTAGE1, GX_MODULATE);

    SetupVertexFormat();
}

void CharWriter::SetupGXForDisplayListWithColorMapping() {
    SetupGXCommon();

    GXSetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
    GXSetTevKAlphaSel(GX_TEVSTAGE0, GX_TEV_KASEL_K0_A);
    GXSetTevKColorSel(GX_TEVSTAGE1, GX_TEV_KCSEL_K1);
    GXSetTevKAlphaSel(GX_TEVSTAGE1, GX_TEV_KASEL_K1_A);

    GXSetNumTevStages(3);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevDirect(GX_TEVSTAGE1);
    GXSetTevDirect(GX_TEVSTAGE2);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP0, GX_TEV_SWAP0);

    // The color of the text
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_C0, GX_CC_KONST, GX_CC_RASC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_A0, GX_CA_KONST, GX_CA_RASA, GX_CA_ZERO);
    SetTevAdd(GX_TEVSTAGE0, GX_TEVREG2);

    // The mapping
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_C1, GX_CC_KONST, GX_CC_TEXC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_A1, GX_CA_KONST, GX_CA_TEXA, GX_CA_ZERO);
    SetTevAdd(GX_TEVSTAGE1, GX_TEVPREV);

    GXSetTevOrder(GX_TEVSTAGE2, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE2, GX_CC_ZERO, GX_CC_CPREV, GX_CC_C2, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE2, GX_CA_ZERO, GX_CA_APREV, GX_CA_A2, GX_CA_ZERO);
    SetTevAdd(GX_TEVSTAGE2, GX_TEVPREV);

    SetupVertexFormat();
}

void CharWriter::SetupGXForDisplayListForI() {
    SetupGXCommon();

    GXSetNumTevStages(2);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevDirect(GX_TEVSTAGE1);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);

    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_C0, GX_CC_C1, GX_CC_RASC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_A0, GX_CA_A1, GX_CA_RASA, GX_CA_ZERO);
    SetTevAdd(GX_TEVSTAGE0, GX_TEVPREV);

    // The image only has the opacity
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
    GXSetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV);
    GXSetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_APREV, GX_CA_TEXA, GX_CA_ZERO);
    SetTevAdd(GX_TEVSTAGE1, GX_TEVPREV);

    SetupVertexFormat();
}

void CharWriter::SetupGXForDisplayListForRGBA() {
    SetupGXForDisplayListDefault();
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

CharWriter::LoadingTexture CharWriter::sLoadingTexture;

} // namespace ut
} // namespace nw4r
