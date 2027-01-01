#include "nw4r/ef_drawstrategy.h"

namespace nw4r {
namespace ef {

const math::VEC3 DrawStrategyImpl::mXUnitVec(1.0f, 0.0f, 0.0f);
const math::VEC3 DrawStrategyImpl::mYUnitVec(0.0f, 1.0f, 0.0f);
const math::VEC3 DrawStrategyImpl::mZUnitVec(0.0f, 0.0f, 1.0f);
const math::VEC3 DrawStrategyImpl::mZeroVec(0.0f, 0.0f, 0.0f);

// clang-format off
const math::MTX34 DrawStrategyImpl::mIdentityMtx(
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f);
// clang-format on

DrawStrategyImpl::DrawStrategyImpl() {}

void DrawStrategyImpl::Initialize(ParticleManager* manager, const EmitterDrawSetting& setting, const DrawInfo& info) {
    _InitTexture(setting);
    _InitTev(setting, info);
    _InitColor(manager, setting, info);
}

void DrawStrategyImpl::_InitTexture(const EmitterDrawSetting& setting) {
    textureCount_ = 0;
    textureMaps_[TEXTURE_LAYER_1] = -1;
    textureMaps_[TEXTURE_LAYER_2] = -1;
    textureMaps_[TEXTURE_LAYER_INDIRECT] = -1;

    if (setting.flags & EmitterDrawSetting::TEXTURE_1) {
        textureMaps_[TEXTURE_LAYER_1] = 0;
        textureCount_++;
    }
    if (setting.flags & EmitterDrawSetting::TEXTURE_2) {
        textureMaps_[TEXTURE_LAYER_2] = textureCount_;
        textureCount_++;
    }
    if (setting.flags & EmitterDrawSetting::TEXTURE_INDIRECT) {
        textureMaps_[TEXTURE_LAYER_INDIRECT] = textureCount_;
        textureCount_++;
    }
    GXSetNumTexGens(textureCount_);
}

void DrawStrategyImpl::_InitTev(const EmitterDrawSetting& setting, const DrawInfo& info) {
    int i;
    GXSetClipMode(setting.flags & EmitterDrawSetting::CLIP_DISABLED ? GX_CLIP_DISABLE : GX_CLIP_ENABLE);
    GXSetNumTevStages(setting.stageCount);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);

    for (i = 0; i < setting.stageCount; i++) {
        GXSetTevDirect(static_cast<GXTevStageID>(i));
        GXSetTevColorIn(static_cast<GXTevStageID>(i),
                        static_cast<GXTevColorArg>(setting.stageColors[i].a),
                        static_cast<GXTevColorArg>(setting.stageColors[i].b),
                        static_cast<GXTevColorArg>(setting.stageColors[i].c),
                        static_cast<GXTevColorArg>(setting.stageColors[i].d));
        GXSetTevAlphaIn(static_cast<GXTevStageID>(i),
                        static_cast<GXTevAlphaArg>(setting.stageAlphas[i].a),
                        static_cast<GXTevAlphaArg>(setting.stageAlphas[i].b),
                        static_cast<GXTevAlphaArg>(setting.stageAlphas[i].c),
                        static_cast<GXTevAlphaArg>(setting.stageAlphas[i].d));
        GXSetTevColorOp(static_cast<GXTevStageID>(i),
                        static_cast<GXTevOp>(setting.stageColorOperations[i].operation),
                        static_cast<GXTevBias>(setting.stageColorOperations[i].bias),
                        static_cast<GXTevScale>(setting.stageColorOperations[i].scale),
                        static_cast<GXBool>(setting.stageColorOperations[i].clamp),
                        static_cast<GXTevRegID>(setting.stageColorOperations[i].output));
        GXSetTevAlphaOp(static_cast<GXTevStageID>(i),
                        static_cast<GXTevOp>(setting.stageAlphaOperations[i].operation),
                        static_cast<GXTevBias>(setting.stageAlphaOperations[i].bias),
                        static_cast<GXTevScale>(setting.stageAlphaOperations[i].scale),
                        static_cast<GXBool>(setting.stageAlphaOperations[i].clamp),
                        static_cast<GXTevRegID>(setting.stageAlphaOperations[i].output));
        GXSetTevKColorSel(static_cast<GXTevStageID>(i), static_cast<GXTevKColorSel>(setting.stageKColors[i]));
        GXSetTevKAlphaSel(static_cast<GXTevStageID>(i), static_cast<GXTevKAlphaSel>(setting.stageKAlphas[i]));
        GXSetTevSwapMode(static_cast<GXTevStageID>(i), GX_TEV_SWAP0, GX_TEV_SWAP0);

        if (setting.stageTextures[i] == TEXTURE_LAYER_1) {
            GXSetTevOrder(static_cast<GXTevStageID>(i), GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
        } else if (setting.stageTextures[i] == TEXTURE_LAYER_2) {
            GXSetTevOrder(static_cast<GXTevStageID>(i), static_cast<GXTexCoordID>(textureMaps_[TEXTURE_LAYER_2]),
                          static_cast<GXTexMapID>(textureMaps_[TEXTURE_LAYER_2]), GX_COLOR0A0);
        } else {
            GXSetTevOrder(static_cast<GXTevStageID>(i), GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
        }
    }

    if (setting.flags & EmitterDrawSetting::TEXTURE_INDIRECT) {
        GXSetNumIndStages(1);
        GXSetIndTexOrder(GX_INDTEXSTAGE0, static_cast<GXTexCoordID>(textureMaps_[TEXTURE_LAYER_INDIRECT]),
                         static_cast<GXTexMapID>(textureMaps_[TEXTURE_LAYER_INDIRECT]));
        GXSetIndTexCoordScale(GX_INDTEXSTAGE0, GX_ITS_1, GX_ITS_1);
        GXSetIndTexMtx(GX_ITM_0, setting.indirectMtx, setting.indirectScale);

        u8 mask = 1;
        for (i = 0; i < setting.stageCount; i++) {
            if (setting.indirectStage & mask) {
                GXSetTevIndirect(static_cast<GXTevStageID>(i), GX_INDTEXSTAGE0, GX_ITF_8, GX_ITB_STU, GX_ITM_0,
                                 GX_ITW_OFF, GX_ITW_OFF, GX_FALSE, GX_FALSE, GX_ITBA_OFF);
            }
            mask <<= 1;
        }
    } else {
        GXSetNumIndStages(0);
    }

    GXSetZCompLoc(setting.flags & EmitterDrawSetting::DEPTH_BEFORE_TEXTURE ? GX_TRUE : GX_FALSE);
    GXSetCullMode(GX_CULL_NONE);
    GXSetCoPlanar(GX_FALSE);
    GXSetBlendMode(static_cast<GXBlendMode>(setting.blendMode.type),
                   static_cast<GXBlendFactor>(setting.blendMode.sourceFactor),
                   static_cast<GXBlendFactor>(setting.blendMode.destinationFactor),
                   static_cast<GXLogicOp>(setting.blendMode.operation));
    GXSetZMode((setting.flags & EmitterDrawSetting::DEPTH_TEST) != 0, static_cast<GXCompare>(setting.depthCompare),
               (setting.flags & EmitterDrawSetting::DEPTH_UPDATE) != 0);

    if (setting.flags & EmitterDrawSetting::FOG) {
        GXFogType type;
        float start, end, near, far;
        GXColor color;
        info.GetFog(&type, &start, &end, &near, &far, &color);
        GXSetFog(type, start, end, near, far, color);
    } else {
        GXColor color = {0, 0, 0, 0};
        GXSetFog(GX_FOG_NONE, 0.0f, 100.0f, 0.0f, 100.0f, color);
    }
}

void DrawStrategyImpl::_InitColor(ParticleManager* manager, const EmitterDrawSetting& setting, const DrawInfo& info) {
    int i;
    previousAlphaReference0_ = -1;
    previousAlphaReference1_ = -1;
    GXSetNumChans(1);

    if (!info.IsLightEnable()) {
        GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    } else {
        if (setting.colorInput.rasterColor == ColorInput::RASTER_LIGHTING) {
            GXSetChanCtrl(GX_COLOR0, GX_TRUE, GX_SRC_REG, GX_SRC_REG, info.GetLightMask(), GX_DF_NONE,
                          info.IsSpotLight() ? GX_AF_SPOT : GX_AF_NONE);
        } else {
            GXSetChanCtrl(GX_COLOR0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
        }
        if (setting.alphaInput.rasterColor == ColorInput::RASTER_LIGHTING) {
            GXSetChanCtrl(GX_ALPHA0, GX_TRUE, GX_SRC_REG, GX_SRC_REG, info.GetAlphaLightMask(), GX_DF_NONE,
                          info.IsSpotLight() ? GX_AF_SPOT : GX_AF_NONE);
        } else {
            GXSetChanCtrl(GX_ALPHA0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
        }
    }
    GXSetChanCtrl(GX_COLOR1A1, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanMatColor(GX_COLOR0A0, info.GetChanMatColor());
    GXSetChanAmbColor(GX_COLOR0A0, info.GetChanAmbColor());

    usesColor_[0][COLOR_PRIMARY] = false;
    usesColor_[0][COLOR_SECONDARY] = false;
    usesColor_[1][COLOR_PRIMARY] = false;
    usesColor_[1][COLOR_SECONDARY] = false;
    usesAlpha_[0][COLOR_PRIMARY] = false;
    usesAlpha_[0][COLOR_SECONDARY] = false;
    usesAlpha_[1][COLOR_PRIMARY] = false;
    usesAlpha_[1][COLOR_SECONDARY] = false;

    for (i = 0; i < GX_MAX_TEVREG - 1; i++) {
        switch (setting.colorInput.tevColors[i]) {
        case ColorInput::TEV_1_PRIMARY:
            usesColor_[0][COLOR_PRIMARY] = true;
            break;
        case ColorInput::TEV_1_SECONDARY:
            usesColor_[0][COLOR_SECONDARY] = true;
            break;
        case ColorInput::TEV_1_PRODUCT:
            usesColor_[0][COLOR_PRIMARY] = true;
            usesColor_[0][COLOR_SECONDARY] = true;
            break;
        case ColorInput::TEV_2_PRIMARY:
            usesColor_[1][COLOR_PRIMARY] = true;
            break;
        case ColorInput::TEV_2_SECONDARY:
            usesColor_[1][COLOR_SECONDARY] = true;
            break;
        case ColorInput::TEV_2_PRODUCT:
            usesColor_[1][COLOR_PRIMARY] = true;
            usesColor_[1][COLOR_SECONDARY] = true;
            break;
        }
        switch (setting.alphaInput.tevColors[i]) {
        case ColorInput::TEV_1_PRIMARY:
            usesAlpha_[0][COLOR_PRIMARY] = true;
            break;
        case ColorInput::TEV_1_SECONDARY:
            usesAlpha_[0][COLOR_SECONDARY] = true;
            break;
        case ColorInput::TEV_1_PRODUCT:
            usesAlpha_[0][COLOR_PRIMARY] = true;
            usesAlpha_[0][COLOR_SECONDARY] = true;
            break;
        case ColorInput::TEV_2_PRIMARY:
            usesAlpha_[1][COLOR_PRIMARY] = true;
            break;
        case ColorInput::TEV_2_SECONDARY:
            usesAlpha_[1][COLOR_SECONDARY] = true;
            break;
        case ColorInput::TEV_2_PRODUCT:
            usesAlpha_[1][COLOR_PRIMARY] = true;
            usesAlpha_[1][COLOR_SECONDARY] = true;
            break;
        }
    }
    for (i = 0; i < GX_MAX_KCOLOR; i++) {
        switch (setting.colorInput.tevKColors[i]) {
        case ColorInput::TEV_1_PRIMARY:
            usesColor_[0][COLOR_PRIMARY] = true;
            break;
        case ColorInput::TEV_1_SECONDARY:
            usesColor_[0][COLOR_SECONDARY] = true;
            break;
        case ColorInput::TEV_1_PRODUCT:
            usesColor_[0][COLOR_PRIMARY] = true;
            usesColor_[0][COLOR_SECONDARY] = true;
            break;
        case ColorInput::TEV_2_PRIMARY:
            usesColor_[1][COLOR_PRIMARY] = true;
            break;
        case ColorInput::TEV_2_SECONDARY:
            usesColor_[1][COLOR_SECONDARY] = true;
            break;
        case ColorInput::TEV_2_PRODUCT:
            usesColor_[1][COLOR_PRIMARY] = true;
            usesColor_[1][COLOR_SECONDARY] = true;
            break;
        }
        switch (setting.alphaInput.tevKColors[i]) {
        case ColorInput::TEV_1_PRIMARY:
            usesAlpha_[0][COLOR_PRIMARY] = true;
            break;
        case ColorInput::TEV_1_SECONDARY:
            usesAlpha_[0][COLOR_SECONDARY] = true;
            break;
        case ColorInput::TEV_1_PRODUCT:
            usesAlpha_[0][COLOR_PRIMARY] = true;
            usesAlpha_[0][COLOR_SECONDARY] = true;
            break;
        case ColorInput::TEV_2_PRIMARY:
            usesAlpha_[1][COLOR_PRIMARY] = true;
            break;
        case ColorInput::TEV_2_SECONDARY:
            usesAlpha_[1][COLOR_SECONDARY] = true;
            break;
        case ColorInput::TEV_2_PRODUCT:
            usesAlpha_[1][COLOR_PRIMARY] = true;
            usesAlpha_[1][COLOR_SECONDARY] = true;
            break;
        }
    }
}

void DrawStrategyImpl::SetupGP(Particle* particle, const EmitterDrawSetting& setting, const DrawInfo& info,
                               bool isFirst, bool isChanged) {
    struct VertexFormat {
        GXAttrType type;
        GXCompCnt count;
        GXCompType componentType;
    };

    bool hasNew;
    hasNew = _SetupACmp(particle, setting, isFirst);
    isChanged = isChanged || hasNew;
    hasNew = _SetupTevReg(particle, setting, isFirst);
    isChanged = isChanged || hasNew;
    hasNew = _SetupTexture(particle, setting, info, isFirst);
    bool mustFlush = isChanged && !hasNew;

    if ((setting.flags & EmitterDrawSetting::CLIP_DISABLED) ||
        !particle->manager->emitter->effect->system->canFlushVertices) {
        return;
    }
    if (!mustFlush) {
        return;
    }

    // The graphics processor needs some vertices between two changes of the material: 8 at the same point
    VertexFormat position;
    VertexFormat normal;
    VertexFormat colors[2];
    VertexFormat texture;
    u8 shift;
    GXGetVtxDesc(GX_VA_POS, &position.type);
    GXGetVtxDesc(GX_VA_NRM, &normal.type);
    GXGetVtxDesc(GX_VA_CLR0, &colors[0].type);
    GXGetVtxDesc(GX_VA_CLR1, &colors[1].type);
    GXGetVtxDesc(GX_VA_TEX0, &texture.type);
    GXGetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, &position.count, &position.componentType, &shift);
    GXGetVtxAttrFmt(GX_VTXFMT0, GX_VA_NRM, &normal.count, &normal.componentType, &shift);
    GXGetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, &colors[0].count, &colors[0].componentType, &shift);
    GXGetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR1, &colors[1].count, &colors[1].componentType, &shift);
    GXGetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, &texture.count, &texture.componentType, &shift);

    GXBegin(GX_TRIANGLESTRIP, GX_VTXFMT0, 8);
    for (int i = 0; i < 8; i++) {
        if (position.type != GX_NONE) {
            switch (position.type) {
            case GX_DIRECT:
                switch (position.count) {
                case GX_POS_XYZ:
                    switch (position.componentType) {
                    case GX_U8:
                        GXPosition3u8(0, 0, 0);
                        break;
                    case GX_S8:
                        GXPosition3s8(0, 0, 0);
                        break;
                    case GX_U16:
                        GXPosition3u16(0, 0, 0);
                        break;
                    case GX_S16:
                        GXPosition3s16(0, 0, 0);
                        break;
                    case GX_F32:
                        GXPosition3f32(0.0f, 0.0f, 0.0f);
                        break;
                    }
                    break;
                case GX_POS_XY:
                    switch (position.componentType) {
                    case GX_U8:
                        GXPosition2u8(0, 0);
                        break;
                    case GX_S8:
                        GXPosition2s8(0, 0);
                        break;
                    case GX_U16:
                        GXPosition2u16(0, 0);
                        break;
                    case GX_S16:
                        GXPosition2s16(0, 0);
                        break;
                    case GX_F32:
                        GXPosition2f32(0.0f, 0.0f);
                        break;
                    }
                    break;
                }
                break;
            case GX_INDEX8:
                GXPosition1x8(0);
                break;
            case GX_INDEX16:
                GXPosition1x16(0);
                break;
            }
        }
        if (normal.type != GX_NONE) {
            switch (normal.type) {
            case GX_DIRECT:
                switch (normal.count) {
                case GX_NRM_XYZ:
                    switch (normal.componentType) {
                    case GX_S8:
                        GXNormal3u8(0, 0, 0);
                        break;
                    case GX_S16:
                        GXNormal3u16(0, 0, 0);
                        break;
                    case GX_F32:
                        GXNormal3f32(0.0f, 0.0f, 0.0f);
                        break;
                    }
                    break;
                }
                break;
            case GX_INDEX8:
                GXNormal1x8(0);
                break;
            case GX_INDEX16:
                GXNormal1x16(0);
                break;
            }
        }
        for (int j = 0; j < 2; j++) {
            if (colors[j].type != GX_NONE) {
                switch (colors[j].type) {
                case GX_DIRECT:
                    switch (colors[j].count) {
                    case GX_CLR_RGB:
                        GXColor3u8(0, 0, 0);
                        break;
                    case GX_CLR_RGBA:
                        GXColor4u8(0, 0, 0, 0);
                        break;
                    }
                    break;
                case GX_INDEX8:
                    GXColor1x8(0);
                    break;
                case GX_INDEX16:
                    GXColor1x16(0);
                    break;
                }
            }
        }
        if (texture.type != GX_NONE) {
            switch (texture.type) {
            case GX_DIRECT:
                switch (texture.count) {
                case GX_TEX_ST:
                    switch (texture.componentType) {
                    case GX_U8:
                        GXTexCoord2u8(0, 0);
                        break;
                    case GX_S8:
                        GXTexCoord2s8(0, 0);
                        break;
                    case GX_U16:
                        GXTexCoord2u16(0, 0);
                        break;
                    case GX_S16:
                        GXTexCoord2s16(0, 0);
                        break;
                    case GX_F32:
                        GXTexCoord2f32(0.0f, 0.0f);
                        break;
                    }
                    break;
                case GX_TEX_S:
                    switch (texture.componentType) {
                    case GX_U8:
                        GXTexCoord1u8(0);
                        break;
                    case GX_S8:
                        GXTexCoord1s8(0);
                        break;
                    case GX_U16:
                        GXTexCoord1u16(0);
                        break;
                    case GX_S16:
                        GXTexCoord1s16(0);
                        break;
                    case GX_F32:
                        GXTexCoord1f32(0.0f);
                        break;
                    }
                    break;
                }
                break;
            case GX_INDEX8:
                GXTexCoord1x8(0);
                break;
            case GX_INDEX16:
                GXTexCoord1x16(0);
                break;
            }
        }
    }
    GXEnd();
}

bool DrawStrategyImpl::_SetupACmp(Particle* particle, const EmitterDrawSetting& setting, bool isFirst) {
    // Only the first reference is compared and kept
    if (isFirst || previousAlphaReference0_ != particle->parameter.alphaReference0 ||
        previousAlphaReference0_ != particle->parameter.alphaReference0) {
        previousAlphaReference0_ = particle->parameter.alphaReference0;
        previousAlphaReference1_ = particle->parameter.alphaReference0;
        GXSetAlphaCompare(static_cast<GXCompare>(setting.alphaCompare0), particle->parameter.alphaReference0,
                          static_cast<GXAlphaOp>(setting.alphaCompareOperation),
                          static_cast<GXCompare>(setting.alphaCompare1), particle->parameter.alphaReference1);
        return true;
    }
    return false;
}

bool DrawStrategyImpl::_SetupTevReg(Particle* particle, const EmitterDrawSetting& setting, bool isFirst) {
    bool isChanged = false;
    int i;

    if (usesColor_[0][COLOR_PRIMARY]) {
        colors_[0][COLOR_PRIMARY].r = particle->parameter.colors[0][COLOR_PRIMARY].r;
        colors_[0][COLOR_PRIMARY].g = particle->parameter.colors[0][COLOR_PRIMARY].g;
        colors_[0][COLOR_PRIMARY].b = particle->parameter.colors[0][COLOR_PRIMARY].b;
    }
    if (usesColor_[0][COLOR_SECONDARY]) {
        colors_[0][COLOR_SECONDARY].r = particle->parameter.colors[0][COLOR_SECONDARY].r;
        colors_[0][COLOR_SECONDARY].g = particle->parameter.colors[0][COLOR_SECONDARY].g;
        colors_[0][COLOR_SECONDARY].b = particle->parameter.colors[0][COLOR_SECONDARY].b;
    }
    if (usesColor_[1][COLOR_PRIMARY]) {
        colors_[1][COLOR_PRIMARY].r = particle->parameter.colors[1][COLOR_PRIMARY].r;
        colors_[1][COLOR_PRIMARY].g = particle->parameter.colors[1][COLOR_PRIMARY].g;
        colors_[1][COLOR_PRIMARY].b = particle->parameter.colors[1][COLOR_PRIMARY].b;
    }
    if (usesColor_[1][COLOR_SECONDARY]) {
        colors_[1][COLOR_SECONDARY].r = particle->parameter.colors[1][COLOR_SECONDARY].r;
        colors_[1][COLOR_SECONDARY].g = particle->parameter.colors[1][COLOR_SECONDARY].g;
        colors_[1][COLOR_SECONDARY].b = particle->parameter.colors[1][COLOR_SECONDARY].b;
    }

    u8 flick = 255;
    if (usesAlpha_[0][COLOR_PRIMARY] || usesAlpha_[0][COLOR_SECONDARY] || usesAlpha_[1][COLOR_PRIMARY] ||
        usesAlpha_[1][COLOR_SECONDARY]) {
        if (setting.alphaFlickType != EmitterDrawSetting::FLICK_NONE) {
            flick = particle->GetAlphaFlick();
        }
    }
    if (usesAlpha_[0][COLOR_PRIMARY]) {
        colors_[0][COLOR_PRIMARY].a = particle->parameter.colors[0][COLOR_PRIMARY].a;
        if (flick != 255) {
            colors_[0][COLOR_PRIMARY].a = (colors_[0][COLOR_PRIMARY].a * flick + 128) >> 8;
        }
    }
    if (usesAlpha_[0][COLOR_SECONDARY]) {
        colors_[0][COLOR_SECONDARY].a = particle->parameter.colors[0][COLOR_SECONDARY].a;
        if (flick != 255) {
            colors_[0][COLOR_SECONDARY].a = (colors_[0][COLOR_SECONDARY].a * flick + 128) >> 8;
        }
    }
    if (usesAlpha_[1][COLOR_PRIMARY]) {
        colors_[1][COLOR_PRIMARY].a = particle->parameter.colors[1][COLOR_PRIMARY].a;
        if (flick != 255) {
            colors_[1][COLOR_PRIMARY].a = (colors_[1][COLOR_PRIMARY].a * flick + 128) >> 8;
        }
    }
    if (usesAlpha_[1][COLOR_SECONDARY]) {
        colors_[1][COLOR_SECONDARY].a = particle->parameter.colors[1][COLOR_SECONDARY].a;
        if (flick != 255) {
            colors_[1][COLOR_SECONDARY].a = (colors_[1][COLOR_SECONDARY].a * flick + 128) >> 8;
        }
    }

    if (particle->manager->modifier.light.type != Lighting::TYPE_NONE) {
        if (usesColor_[0][COLOR_PRIMARY] || usesColor_[0][COLOR_SECONDARY] || usesAlpha_[0][COLOR_PRIMARY] ||
            usesAlpha_[0][COLOR_SECONDARY]) {
            particle->manager->Draw_ModifyColor(particle, &colors_[0][COLOR_PRIMARY], &colors_[0][COLOR_SECONDARY]);
        }
        if (usesColor_[1][COLOR_PRIMARY] || usesColor_[1][COLOR_SECONDARY] || usesAlpha_[1][COLOR_PRIMARY] ||
            usesAlpha_[1][COLOR_SECONDARY]) {
            particle->manager->Draw_ModifyColor(particle, &colors_[1][COLOR_PRIMARY], &colors_[1][COLOR_SECONDARY]);
        }
    }

    for (i = 0; i < GX_MAX_TEVREG - 1; i++) {
        GXColor color = {0, 0, 0, 0};
        if (setting.colorInput.tevColors[i] == ColorInput::TEV_NONE &&
            setting.alphaInput.tevColors[i] == ColorInput::TEV_NONE) {
            continue;
        }

        switch (setting.colorInput.tevColors[i]) {
        case ColorInput::TEV_1_PRIMARY:
            color.r = colors_[0][COLOR_PRIMARY].r;
            color.g = colors_[0][COLOR_PRIMARY].g;
            color.b = colors_[0][COLOR_PRIMARY].b;
            break;
        case ColorInput::TEV_1_SECONDARY:
            color.r = colors_[0][COLOR_SECONDARY].r;
            color.g = colors_[0][COLOR_SECONDARY].g;
            color.b = colors_[0][COLOR_SECONDARY].b;
            break;
        case ColorInput::TEV_1_PRODUCT:
            color.g = (colors_[0][COLOR_PRIMARY].g * colors_[0][COLOR_SECONDARY].g + 128) >> 8;
            color.b = (colors_[0][COLOR_PRIMARY].b * colors_[0][COLOR_SECONDARY].b + 128) >> 8;
            color.r = (colors_[0][COLOR_PRIMARY].r * colors_[0][COLOR_SECONDARY].r + 128) >> 8;
            break;
        case ColorInput::TEV_2_PRIMARY:
            color.r = colors_[1][COLOR_PRIMARY].r;
            color.g = colors_[1][COLOR_PRIMARY].g;
            color.b = colors_[1][COLOR_PRIMARY].b;
            break;
        case ColorInput::TEV_2_SECONDARY:
            color.r = colors_[1][COLOR_SECONDARY].r;
            color.g = colors_[1][COLOR_SECONDARY].g;
            color.b = colors_[1][COLOR_SECONDARY].b;
            break;
        case ColorInput::TEV_2_PRODUCT:
            color.g = (colors_[1][COLOR_PRIMARY].g * colors_[1][COLOR_SECONDARY].g + 128) >> 8;
            color.b = (colors_[1][COLOR_PRIMARY].b * colors_[1][COLOR_SECONDARY].b + 128) >> 8;
            color.r = (colors_[1][COLOR_PRIMARY].r * colors_[1][COLOR_SECONDARY].r + 128) >> 8;
            break;
        }

        switch (setting.alphaInput.tevColors[i]) {
        case ColorInput::TEV_1_PRIMARY:
            color.a = colors_[0][COLOR_PRIMARY].a;
            break;
        case ColorInput::TEV_1_SECONDARY:
            color.a = colors_[0][COLOR_SECONDARY].a;
            break;
        case ColorInput::TEV_1_PRODUCT:
            color.a = (colors_[0][COLOR_PRIMARY].a * colors_[0][COLOR_SECONDARY].a + 128) >> 8;
            break;
        case ColorInput::TEV_2_PRIMARY:
            color.a = colors_[1][COLOR_PRIMARY].a;
            break;
        case ColorInput::TEV_2_SECONDARY:
            color.a = colors_[1][COLOR_SECONDARY].a;
            break;
        case ColorInput::TEV_2_PRODUCT:
            color.a = (colors_[1][COLOR_PRIMARY].a * colors_[1][COLOR_SECONDARY].a + 128) >> 8;
            break;
        }

        if (isFirst || color.r != previousTevColors_[i].r || color.g != previousTevColors_[i].g ||
            color.b != previousTevColors_[i].b || color.a != previousTevColors_[i].a) {
            GXSetTevColor(static_cast<GXTevRegID>(GX_TEVREG0 + i), color);
            isChanged = true;
            previousTevColors_[i].r = color.r;
            previousTevColors_[i].g = color.g;
            previousTevColors_[i].b = color.b;
            previousTevColors_[i].a = color.a;
        }
    }

    for (i = 0; i < GX_MAX_KCOLOR; i++) {
        GXColor color = {0, 0, 0, 0};
        if (setting.colorInput.tevKColors[i] == ColorInput::TEV_NONE &&
            setting.alphaInput.tevKColors[i] == ColorInput::TEV_NONE) {
            continue;
        }

        switch (setting.colorInput.tevKColors[i]) {
        case ColorInput::TEV_1_PRIMARY:
            color.r = colors_[0][COLOR_PRIMARY].r;
            color.g = colors_[0][COLOR_PRIMARY].g;
            color.b = colors_[0][COLOR_PRIMARY].b;
            break;
        case ColorInput::TEV_1_SECONDARY:
            color.r = colors_[0][COLOR_SECONDARY].r;
            color.g = colors_[0][COLOR_SECONDARY].g;
            color.b = colors_[0][COLOR_SECONDARY].b;
            break;
        case ColorInput::TEV_1_PRODUCT:
            color.g = (colors_[0][COLOR_PRIMARY].g * colors_[0][COLOR_SECONDARY].g + 128) >> 8;
            color.b = (colors_[0][COLOR_PRIMARY].b * colors_[0][COLOR_SECONDARY].b + 128) >> 8;
            color.r = (colors_[0][COLOR_PRIMARY].r * colors_[0][COLOR_SECONDARY].r + 128) >> 8;
            break;
        case ColorInput::TEV_2_PRIMARY:
            color.r = colors_[1][COLOR_PRIMARY].r;
            color.g = colors_[1][COLOR_PRIMARY].g;
            color.b = colors_[1][COLOR_PRIMARY].b;
            break;
        case ColorInput::TEV_2_SECONDARY:
            color.r = colors_[1][COLOR_SECONDARY].r;
            color.g = colors_[1][COLOR_SECONDARY].g;
            color.b = colors_[1][COLOR_SECONDARY].b;
            break;
        case ColorInput::TEV_2_PRODUCT:
            color.g = (colors_[1][COLOR_PRIMARY].g * colors_[1][COLOR_SECONDARY].g + 128) >> 8;
            color.b = (colors_[1][COLOR_PRIMARY].b * colors_[1][COLOR_SECONDARY].b + 128) >> 8;
            color.r = (colors_[1][COLOR_PRIMARY].r * colors_[1][COLOR_SECONDARY].r + 128) >> 8;
            break;
        }

        switch (setting.alphaInput.tevKColors[i]) {
        case ColorInput::TEV_1_PRIMARY:
            color.a = colors_[0][COLOR_PRIMARY].a;
            break;
        case ColorInput::TEV_1_SECONDARY:
            color.a = colors_[0][COLOR_SECONDARY].a;
            break;
        case ColorInput::TEV_1_PRODUCT:
            color.a = (colors_[0][COLOR_PRIMARY].a * colors_[0][COLOR_SECONDARY].a + 128) >> 8;
            break;
        case ColorInput::TEV_2_PRIMARY:
            color.a = colors_[1][COLOR_PRIMARY].a;
            break;
        case ColorInput::TEV_2_SECONDARY:
            color.a = colors_[1][COLOR_SECONDARY].a;
            break;
        case ColorInput::TEV_2_PRODUCT:
            color.a = (colors_[1][COLOR_PRIMARY].a * colors_[1][COLOR_SECONDARY].a + 128) >> 8;
            break;
        }

        if (isFirst || color.r != previousTevKColors_[i].r || color.g != previousTevKColors_[i].g ||
            color.b != previousTevKColors_[i].b || color.a != previousTevKColors_[i].a) {
            GXSetTevKColor(static_cast<GXTevKColorID>(GX_KCOLOR0 + i), color);
            isChanged = true;
            previousTevKColors_[i].r = color.r;
            previousTevKColors_[i].g = color.g;
            previousTevKColors_[i].b = color.b;
            previousTevKColors_[i].a = color.a;
        }
    }
    return isChanged;
}

bool DrawStrategyImpl::_SetupTexture(Particle* particle, const EmitterDrawSetting& setting, const DrawInfo& info,
                                     bool isFirst) {
    bool isChanged = false;
    for (int i = 0; i < TEXTURE_LAYER_COUNT; i++) {
        if (textureMaps_[i] < 0) {
            continue;
        }
        if (particle->parameter.textures[i] == NULL) {
            continue;
        }

        const TextureData* data = particle->parameter.textures[i];
        GXTexWrapMode wrapS = particle->GetTextureWrapS(i);
        GXTexWrapMode wrapT = particle->GetTextureWrapT(i);
        if (isFirst || data != previousTextures_[i].data || previousTextures_[i].wrapS != wrapS ||
            previousTextures_[i].wrapT != wrapT) {
            previousTextures_[i].data = data;
            isChanged = true;
            previousTextures_[i].wrapS = wrapS;
            previousTextures_[i].wrapT = wrapT;

            int format = data->format;
            GXTexObj object;
            GXTlutObj palette;
            switch (format) {
            case GX_TF_C4:
            case GX_TF_C8:
            case GX_TF_C14X2:
                GXInitTlutObj(&palette, data->palette, static_cast<GXTlutFmt>(data->paletteFormat),
                              data->paletteEntryCount);
                GXLoadTlut(&palette, static_cast<GXTlut>(textureMaps_[i]));
                GXInitTexObjCI(&object, data->image, data->width, data->height, static_cast<GXCITexFmt>(format), wrapS,
                               wrapT, data->hasMipmap > 1, textureMaps_[i]);
                break;
            case GX_TF_I4:
            case GX_TF_I8:
            case GX_TF_IA4:
            case GX_TF_IA8:
            case GX_TF_RGB565:
            case GX_TF_RGB5A3:
            case GX_TF_RGBA8:
            case GX_TF_CMPR:
                GXInitTexObj(&object, data->image, data->width, data->height, static_cast<GXTexFmt>(format), wrapS,
                             wrapT, data->hasMipmap > 1);
                break;
            default:
                break;
            }

            float maxLod = data->hasMipmap + -1.0f;
            GXInitTexObjLOD(&object, static_cast<GXTexFilter>(data->minFilter),
                            static_cast<GXTexFilter>(data->magFilter), 0.0f, maxLod, data->lodBias, GX_FALSE,
                            GX_FALSE, GX_ANISO_1);
            GXLoadTexObj(&object, static_cast<GXTexMapID>(textureMaps_[i]));
        }

        float scaleS = particle->Draw_GetTextureScaleS(i);
        float scaleT = particle->Draw_GetTextureScaleT(i);
        float translationS = particle->Draw_GetTextureTransS(i);
        float translationT = particle->Draw_GetTextureTransT(i);
        if (isFirst || scaleS != previousTextures_[i].scaleS || scaleT != previousTextures_[i].scaleT ||
            translationS != previousTextures_[i].translationS || translationT != previousTextures_[i].translationT ||
            particle->parameter.textureScales[i].x != previousTextures_[i].scale.x ||
            particle->parameter.textureScales[i].y != previousTextures_[i].scale.y ||
            particle->parameter.textureRotations[i] != previousTextures_[i].rotation ||
            particle->parameter.textureTranslations[i].x != previousTextures_[i].translation.x ||
            particle->parameter.textureTranslations[i].y != previousTextures_[i].translation.y) {
            previousTextures_[i].scaleS = scaleS;
            isChanged = true;
            previousTextures_[i].scaleT = scaleT;
            previousTextures_[i].translationS = translationS;
            previousTextures_[i].translationT = translationT;
            previousTextures_[i].scale.x = particle->parameter.textureScales[i].x;
            previousTextures_[i].scale.y = particle->parameter.textureScales[i].y;
            previousTextures_[i].rotation = particle->parameter.textureRotations[i];
            previousTextures_[i].translation.x = particle->parameter.textureTranslations[i].x;
            previousTextures_[i].translation.y = particle->parameter.textureTranslations[i].y;

            math::MTX34 mtx;
            math::MTX34Identity(&mtx);
            mtx.m[0][3] = particle->parameter.textureTranslations[i].x;
            mtx.m[1][3] = particle->parameter.textureTranslations[i].y;

            // The rotation and the scale are from the center of the texture
            if (particle->parameter.textureRotations[i] != 0.0f) {
                float x = mtx.m[0][3] - 0.5f;
                float y = mtx.m[1][3] - 0.5f;
                float sin, cos;
                PSSinCosRad(&sin, &cos, particle->parameter.textureRotations[i]);
                mtx.m[0][0] = mtx.m[1][1] = cos;
                mtx.m[0][1] = -sin;
                mtx.m[1][0] = sin;
                mtx.m[0][3] = 0.5f + cos * x - sin * y;
                mtx.m[1][3] = 0.5f + sin * x + cos * y;
            }

            if (scaleS != 1.0f || scaleT != 1.0f || particle->parameter.textureScales[i].x != 1.0f ||
                particle->parameter.textureScales[i].y != 1.0f || translationS != 0.0f || translationT != 0.0f) {
                float scaleX = scaleS * particle->parameter.textureScales[i].x;
                float scaleY = scaleT * particle->parameter.textureScales[i].y;
                mtx.m[0][0] *= scaleX;
                mtx.m[0][1] *= scaleX;
                mtx.m[0][3] =
                    translationS +
                    scaleS * (0.5f + (mtx.m[0][3] - 0.5f) * particle->parameter.textureScales[i].x);
                mtx.m[1][0] *= scaleY;
                mtx.m[1][1] *= scaleY;
                mtx.m[1][3] =
                    translationT +
                    scaleT * (0.5f + (mtx.m[1][3] - 0.5f) * particle->parameter.textureScales[i].y);
            }

            if (!((setting.flags >> i + 7) & 1)) { // TEXTURE_1_PROJECTION and the next ones
                GXLoadTexMtxImm(mtx, GX_TEXMTX0 + textureMaps_[i] * 3, GX_MTX2x4);
                if (isFirst) {
                    GXSetTexCoordGen(static_cast<GXTexCoordID>(textureMaps_[i]), GX_TG_MTX2x4, GX_TG_TEX0,
                                     GX_TEXMTX0 + textureMaps_[i] * 3);
                }
            } else {
                math::MTX34Mult(&mtx, info.GetProjMtx(), &mtx);
                GXLoadTexMtxImm(mtx, GX_PTTEXMTX0 + textureMaps_[i] * 3, GX_MTX3x4);
                if (isFirst) {
                    GXSetTexCoordGen2(static_cast<GXTexCoordID>(textureMaps_[i]), GX_TG_MTX3x4, GX_TG_POS, GX_PNMTX0,
                                      GX_FALSE, GX_PTTEXMTX0 + textureMaps_[i] * 3);
                }
            }
        }
    }
    return isChanged;
}

DrawStrategyImpl::GetFirstDrawParticleFunc DrawStrategyImpl::GetGetFirstDrawParticleFunc(int drawOrder) {
    switch (drawOrder) {
    case DRAW_ORDER_YOUNGEST_FIRST:
        return GetFirstDrawParticle_YoungersFirst;
    default:
        return GetFirstDrawParticle_EldersFirst;
    }
}

DrawStrategyImpl::GetNextDrawParticleFunc DrawStrategyImpl::GetGetNextDrawParticleFunc(int drawOrder) {
    switch (drawOrder) {
    case DRAW_ORDER_YOUNGEST_FIRST:
        return GetNextDrawParticle_YoungersFirst;
    default:
        return GetNextDrawParticle_EldersFirst;
    }
}

Particle* DrawStrategyImpl::GetFirstDrawParticle_EldersFirst(ParticleManager* manager) {
    return GetOldestDrawParticle(manager);
}

Particle* DrawStrategyImpl::GetFirstDrawParticle_YoungersFirst(ParticleManager* manager) {
    return GetYoungestDrawParticle(manager);
}

Particle* DrawStrategyImpl::GetNextDrawParticle_EldersFirst(ParticleManager* manager, Particle* particle) {
    return GetYoungerDrawParticle(manager, particle);
}

Particle* DrawStrategyImpl::GetNextDrawParticle_YoungersFirst(ParticleManager* manager, Particle* particle) {
    return GetElderDrawParticle(manager, particle);
}

DrawStrategyImpl::AheadContext::AheadContext(const math::MTX34& viewMtx, ParticleManager* manager) {
    common.viewMtx = &viewMtx;
    common.manager = manager;
    manager->emitter->CalcGlobalMtx(&common.emitterMtx);
    manager->CalcGlobalMtx(&common.managerMtx);
    math::MTX34Inv(&common.inverseManagerMtx, &common.managerMtx);

    math::VEC3 axisY(common.emitterMtx.m[0][1], common.emitterMtx.m[1][1], common.emitterMtx.m[2][1]);
    math::VEC3TransformNormal(&axisY, &common.inverseManagerMtx, &axisY);
    if (!Normalize(&axisY)) {
        axisY = math::VEC3(0.0f, 1.0f, 0.0f);
    }
    common.emitterAxisY = axisY;

    math::VEC3 center(common.emitterMtx.m[0][3], common.emitterMtx.m[1][3], common.emitterMtx.m[2][3]);
    math::VEC3TransformCoord(&center, &common.inverseManagerMtx, &center);
    common.emitterCenter = center;

    EmitterDrawSetting& setting = *manager->resource->GetEmitterDrawSetting();
    switch (setting.ahead) {
    case EmitterDrawSetting::AHEAD_NONE:
    case EmitterDrawSetting::AHEAD_7: {
        math::MTX34& mtx = common.inverseManagerMtx;
        math::VEC3 worldAxisY(mtx.m[0][1], mtx.m[1][1], mtx.m[2][1]);
        if (!Normalize(&worldAxisY)) {
            worldAxisY = math::VEC3(0.0f, 1.0f, 0.0f);
        }
        noDesign.worldAxisY = worldAxisY;
        break;
    }
    default:
        break;
    }
}

} // namespace ef
} // namespace nw4r
