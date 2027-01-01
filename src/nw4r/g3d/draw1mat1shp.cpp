#include "nw4r/g3d_draw.h"
#include "nw4r/g3d_gpu.h"
#include "revolution/base/PPCArch.h"

#include <math.h>

namespace nw4r {
namespace g3d {
namespace detail {

void LoadMaterial(ResMat material, u32 control, Draw1Mat1ShpSwap* swap, G3DState::IndMtxOp* indirect,
                  bool isMaterialIgnored) {
    if (!isMaterialIgnored) {
        ResMatMisc misc;
        if (swap == NULL || !swap->misc.IsValid()) {
            misc = material.GetResMatMisc();
        } else {
            misc = swap->misc;
        }
        int fog = misc.GetFogIdx();
        G3DState::LoadFog(fog);
        G3DState::LoadResMatMisc(misc);

        if (swap == NULL || !swap->palettes.IsValid()) {
            G3DState::LoadResTlutObj(material.GetResTlutObj());
        } else {
            G3DState::LoadResTlutObj(swap->palettes);
        }
        if (swap == NULL || !swap->textures.IsValid()) {
            G3DState::LoadResTexObj(material.GetResTexObj());
        } else {
            G3DState::LoadResTexObj(swap->textures);
        }
        if (swap == NULL || !swap->generationMode.IsValid()) {
            G3DState::LoadResGenMode(material.GetResGenMode());
        } else {
            G3DState::LoadResGenMode(swap->generationMode);
        }
        if (swap == NULL || !swap->tev.IsValid()) {
            G3DState::LoadResTev(material.GetResTev());
        } else {
            G3DState::LoadResTev(swap->tev);
        }
        if (swap == NULL || !swap->pixels.IsValid()) {
            G3DState::LoadResMatPix(material.GetResMatPix());
        } else {
            G3DState::LoadResMatPix(swap->pixels);
        }
        if (swap == NULL || !swap->colors.IsValid()) {
            G3DState::LoadResMatTevColor(material.GetResMatTevColor());
        } else {
            G3DState::LoadResMatTevColor(swap->colors);
        }
        if (swap == NULL || !swap->indirectMatrices.IsValid()) {
            if (indirect != NULL) {
                G3DState::LoadResMatIndMtxAndScale(material.GetResMatIndMtxAndScale(), *indirect);
            } else {
                G3DState::LoadResMatIndMtxAndScale(material.GetResMatIndMtxAndScale());
            }
        } else {
            if (indirect != NULL) {
                G3DState::LoadResMatIndMtxAndScale(swap->indirectMatrices, *indirect);
            } else {
                G3DState::LoadResMatIndMtxAndScale(swap->indirectMatrices);
            }
        }

        u32 diffuseColorLights, diffuseAlphaLights;
        u32 specularColorLights, specularAlphaLights;
        GXColor ambientColor;
        AmbLightObj ambientLight;
        G3DState::LoadLightSet(misc.GetLightSetIdx(), &diffuseColorLights, &diffuseAlphaLights, &specularColorLights,
                               &specularAlphaLights, &ambientLight);
        ambientColor.r = ambientLight.r;
        ambientColor.g = ambientLight.g;
        ambientColor.b = ambientLight.b;
        ambientColor.a = ambientLight.a;
        if (swap == NULL || !swap->channels.IsValid()) {
            G3DState::LoadResMatChan(material.GetResMatChan(), diffuseColorLights, diffuseAlphaLights,
                                     specularColorLights, specularAlphaLights, ambientColor,
                                     (control & DRAW1MAT1SHP_CTRL_FORCE_LIGHTOFF) ? true : false);
        } else {
            G3DState::LoadResMatChan(swap->channels, diffuseColorLights, diffuseAlphaLights, specularColorLights,
                                     specularAlphaLights, ambientColor,
                                     (control & DRAW1MAT1SHP_CTRL_FORCE_LIGHTOFF) ? true : false);
        }
        if (swap == NULL || !swap->coordinates.IsValid()) {
            G3DState::LoadResMatTexCoordGen(material.GetResMatTexCoordGen());
        } else {
            G3DState::LoadResMatTexCoordGen(swap->coordinates);
        }
        if (swap == NULL || !swap->textureMatrices.IsValid()) {
            G3DState::LoadResTexSrt(material.GetResTexSrt());
        } else {
            G3DState::LoadResTexSrt(swap->textureMatrices);
        }
    } else if (indirect != NULL) {
        if (swap == NULL || !swap->indirectMatrices.IsValid()) {
            G3DState::IndTexMtxInfo info;
            (*indirect)(&info);
            info.FifoSend();
        } else {
            G3DState::LoadResMatIndMtxAndScale(swap->indirectMatrices, *indirect);
        }
    }
}

} // namespace detail

void Draw1Mat1ShpDirectly(ResMat material, ResShp shape, const math::MTX34* positions, const math::MTX34* normals,
                          u32 control, Draw1Mat1ShpSwap* swap, G3DState::IndMtxOp* indirect) {
    if (!(control & DRAW1MAT1SHP_CTRL_NOPPCSYNC)) {
        ut::LC::QueueWait(0);
        PPCSync();
    }

    bool isMaterialIgnored = false;
    bool hasFur = false;
    ResMatFur fur;
    if (material.IsValid()) {
        if (control & DRAW1MAT1SHP_CTRL_IGNORE_MATERIAL) {
            isMaterialIgnored = true;
        }
        fur = material.GetResMatFur();
        if (fur.IsValid()) {
            hasFur = true;
        }
    } else {
        isMaterialIgnored = true;
    }
    detail::LoadMaterial(material, control, swap, indirect, isMaterialIgnored);

    if (shape.IsValid() && shape.IsVisible()) {
        if (hasFur) {
            float brightRate, alphaRate, specularRate;
            float alphaCurve, specularCurve;
            float rate, rootRate;
            GXColor rootColor, tipColor, layerColor;
            u8 brightness;
            GXColorSrc materialSources[4];
            GXAttnFn attenuations[4];
            GXColor materialColors[2];
            bool isFurMatrix[3];
            math::MTX34 matrices[3];
            s8 exponents[3];
            const GXChannelID CHANNELS[4] = {GX_COLOR0, GX_ALPHA0, GX_COLOR1, GX_ALPHA1};

            alphaCurve = fur.ref().alphaCurve;
            specularCurve = fur.ref().specularCurve;
            const ResMatTevColor colors =
                (!swap || !swap->colors.IsValid()) ? material.GetResMatTevColor() : swap->colors;
            colors.GXGetTevKColor(GX_KCOLOR0, &rootColor);
            colors.GXGetTevKColor(GX_KCOLOR1, &tipColor);
            colors.GXGetTevKColor(GX_KCOLOR2, &layerColor);
            brightness = layerColor.g;

            const ResMatChan channels = (!swap || !swap->channels.IsValid()) ? material.GetResMatChan() : swap->channels;
            channels.GXGetChanMatColor(GX_COLOR0, &materialColors[0]);
            channels.GXGetChanMatColor(GX_COLOR1, &materialColors[1]);
            for (u8 channel = 0; channel < 4; channel++) {
                channels.GXGetChanCtrl(CHANNELS[channel], NULL, NULL, &materialSources[channel], NULL, NULL,
                                       &attenuations[channel]);
            }

            ResMatMisc misc = (!swap || !swap->misc.IsValid()) ? material.GetResMatMisc() : swap->misc;
            ResMatIndMtxAndScale indirectMatrices = (!swap || !swap->indirectMatrices.IsValid())
                                                        ? material.GetResMatIndMtxAndScale()
                                                        : swap->indirectMatrices;
            for (u32 index = 0; index < 3; index++) {
                ResMatMiscData::IndirectMethod method;
                s8 light;
                const GXIndTexMtxID id = static_cast<GXIndTexMtxID>(index + GX_ITM_0);
                misc.GetIndirectTexMtxCalcMethod(id, &method, &light);
                if (method == ResMatMiscData::INDIRECT_FUR) {
                    isFurMatrix[index] = true;
                    indirectMatrices.GXGetIndTexMtx(id, &matrices[index], &exponents[index]);
                } else {
                    isFurMatrix[index] = false;
                }
            }

            G3DState::LoadResShpPrePrimitive(shape);
            if (control & DRAW1MAT1SHP_CTRL_CULL_FRONT) {
                fifo::GDSetCullMode(GX_CULL_FRONT);
                G3DState::Invalidate(G3DState::INVALIDATE_SHP);
            }

            ResVtxFurPos furPositions = shape.GetResVtxFurPos();
            const u32 layerCount = furPositions.ref().layerCount;
            for (u16 i = 0; i < layerCount; i++) {
                rate = fur.GetLyrRate(i);
                rootRate = 1.0f - rate;
                alphaRate = pow(rate, alphaCurve);
                specularRate = pow(rate, specularCurve);
                brightRate = pow(rate, 4.0f);
                layerColor.r = 255 * rate;
                layerColor.g = brightness * brightRate;
                GXSetTevKColor(GX_KCOLOR2, layerColor);

                for (u8 index = 0; index < 3; index++) {
                    if (isFurMatrix[index]) {
                        float matrix[2][3] = {
                            {
                                matrices[index].m[0][0] * rate,
                                matrices[index].m[0][1] * rate,
                                matrices[index].m[0][2],
                            },
                            {
                                matrices[index].m[1][0] * rate,
                                matrices[index].m[1][1] * rate,
                                matrices[index].m[1][2],
                            },
                        };
                        GXSetIndTexMtx(static_cast<GXIndTexMtxID>(index + GX_ITM_0), matrix, exponents[index]);
                    }
                }

                GXColor diffuse = {
                    rootColor.r * rootRate + tipColor.r * rate,
                    rootColor.g * rootRate + tipColor.g * rate,
                    rootColor.b * rootRate + tipColor.b * rate,
                    rootColor.a * (1.0f - alphaRate) + tipColor.a * alphaRate,
                };
                for (u8 index = 0; index < 2; index++) {
                    u8 channel = index * 2;
                    GXColor color;
                    if (materialSources[channel] == GX_SRC_REG || materialSources[channel + 1] == GX_SRC_REG) {
                        if (attenuations[channel] == GX_AF_SPEC) {
                            color.r = materialColors[index].r * specularRate;
                            color.g = materialColors[index].g * specularRate;
                            color.b = materialColors[index].b * specularRate;
                        } else {
                            color.r = diffuse.r;
                            color.g = diffuse.g;
                            color.b = diffuse.b;
                        }
                        color.a = attenuations[channel + 1] == GX_AF_SPEC ? materialColors[index].a : diffuse.a;
                        fifo::GDSetChanMatColor(CHANNELS[channel], color);
                    }
                }
                furPositions.SetArray(i);
                G3DState::LoadResShpPrimitive(shape, positions, normals);
            }
        } else {
            if (!(control & DRAW1MAT1SHP_CTRL_NOSWAPSHP)) {
                G3DState::LoadResShpPrePrimitive(shape);
                if (swap != NULL) {
                    if (swap->positions != NULL) {
                        ResVtxPos(swap->positions[shape.ref().positionId]).SetArray();
                    }
                    if (swap->normals != NULL) {
                        int normalId = shape.ref().normalId;
                        if (normalId >= 0) {
                            ResVtxNrm(swap->normals[normalId]).SetArray();
                        }
                    }
                    if (swap->vertexColors != NULL) {
                        int colorId = shape.ref().colorIds[0];
                        if (colorId >= 0) {
                            ResVtxClr(swap->vertexColors[colorId]).SetArray(GX_VA_CLR0);
                        }
                        colorId = shape.ref().colorIds[1];
                        if (colorId >= 0) {
                            ResVtxClr(swap->vertexColors[colorId]).SetArray(GX_VA_CLR1);
                        }
                    }
                }
            }
            if (control & DRAW1MAT1SHP_CTRL_CULL_FRONT) {
                fifo::GDSetCullMode(GX_CULL_FRONT);
                G3DState::Invalidate(G3DState::INVALIDATE_SHP);
            }
            G3DState::LoadResShpPrimitive(shape, positions, normals);
        }
    }
}

} // namespace g3d
} // namespace nw4r
