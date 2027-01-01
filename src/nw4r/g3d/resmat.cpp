#include "nw4r/g3d_res.h"
#include "revolution/gx/GXRegs.h"

#include <math.h>

namespace nw4r {
namespace g3d {

namespace detail {

inline GXColor GetRGBA(u8 red, u8 green, u8 blue, u8 alpha) {
    GXColor color;
    color.r = red;
    color.g = green;
    color.b = blue;
    color.a = alpha;
    return color;
}

} // namespace detail

namespace {

const int INDIRECT_EXPONENT_BASE = 17;

// A number with sign from the lowest bits of a register
#define SIGNED_BITS(value, width) (static_cast<int>((value) << (32 - (width))) >> (32 - (width)))

// The matrices of the indirect textures are numbers of 11 bits with 10 after the point
#define INDIRECT_NUMBER(reg, field) static_cast<float>(SIGNED_BITS(RES_GET_BITS(reg, field), 11)) * (1.0f / 1024.0f)
#define INDIRECT_BITS(number) (static_cast<int>(1024.0f * (number)) & 0x7FF)

} // namespace

ResMdl ResMat::GetParent() {
    return GetObject<ResMdl>(ref().modelOffset);
}

void ResMatPix::DCStore(bool isSync) {
    ResPixDL& list = ref();
    if (isSync) {
        DC::StoreRange(&list, sizeof(ResPixDL));
    } else {
        DC::StoreRangeNoSync(&list, sizeof(ResPixDL));
    }
}

void ResMatTevColor::DCStore(bool isSync) {
    ResTevColorDL& list = ref();
    if (isSync) {
        DC::StoreRange(&list, sizeof(ResTevColorDL));
    } else {
        DC::StoreRangeNoSync(&list, sizeof(ResTevColorDL));
    }
}

void ResMatIndMtxAndScale::DCStore(bool isSync) {
    ResIndMtxAndScaleDL& list = ref();
    if (isSync) {
        DC::StoreRange(&list, sizeof(ResIndMtxAndScaleDL));
    } else {
        DC::StoreRangeNoSync(&list, sizeof(ResIndMtxAndScaleDL));
    }
}

void ResMatTexCoordGen::DCStore(bool isSync) {
    ResTexCoordGenDL& list = ref();
    if (isSync) {
        DC::StoreRange(&list, sizeof(ResTexCoordGenDL));
    } else {
        DC::StoreRangeNoSync(&list, sizeof(ResTexCoordGenDL));
    }
}

void ResMatPix::CallDisplayList(bool isSync) const {
    const ResPixDL& list = ref();
    if (isSync) {
        GXCallDisplayList(const_cast<ResPixDL*>(&list), sizeof(ResPixDL));
    } else {
        GXFastCallDisplayList(const_cast<ResPixDL*>(&list), sizeof(ResPixDL));
    }
}

void ResMatTevColor::CallDisplayList(bool isSync) const {
    const ResTevColorDL& list = ref();
    if (isSync) {
        GXCallDisplayList(const_cast<ResTevColorDL*>(&list), sizeof(ResTevColorDL));
    } else {
        GXFastCallDisplayList(const_cast<ResTevColorDL*>(&list), sizeof(ResTevColorDL));
    }
}

ResMatPix ResMatPix::CopyTo(void* target) const {
    detail::Copy32ByteBlocks(target, ptr(), sizeof(ResPixDL));
    return ResMatPix(target);
}

ResMatTevColor ResMatTevColor::CopyTo(void* target) const {
    detail::Copy32ByteBlocks(target, ptr(), sizeof(ResTevColorDL));
    return ResMatTevColor(target);
}

ResMatIndMtxAndScale ResMatIndMtxAndScale::CopyTo(void* target) const {
    detail::Copy32ByteBlocks(target, ptr(), sizeof(ResIndMtxAndScaleDL));
    return ResMatIndMtxAndScale(target);
}

ResMatTexCoordGen ResMatTexCoordGen::CopyTo(void* target) const {
    detail::Copy32ByteBlocks(target, ptr(), sizeof(ResTexCoordGenDL));
    return ResMatTexCoordGen(target);
}

const GXTexObj* ResTexObj::GetTexObj(GXTexMapID map) const {
    if (IsValid() && map >= GX_TEXMAP0 && map <= GX_TEXMAP7) {
        return &ptr()->textures[map];
    }
    return NULL;
}

GXTexObj* ResTexObj::GetTexObj(GXTexMapID map) {
    if (IsValid() && map >= GX_TEXMAP0 && map <= GX_TEXMAP7) {
        return &ptr()->textures[map];
    }
    return NULL;
}

bool ResTexObj::IsValidTexObj(GXTexMapID map) const {
    if (IsValid() && map >= GX_TEXMAP0 && map <= GX_TEXMAP7) {
        return ptr()->usedMaps & (1 << map);
    }
    return false;
}

void ResTexObj::Validate(GXTexMapID map) {
    if (IsValid() && map >= GX_TEXMAP0 && map <= GX_TEXMAP7) {
        ptr()->usedMaps |= (1 << map);
    }
}

void ResTexObj::Invalidate(GXTexMapID map) {
    if (IsValid() && map >= GX_TEXMAP0 && map <= GX_TEXMAP7) {
        ptr()->usedMaps &= ~(1 << map);
    }
}

ResTexObj ResTexObj::CopyTo(void* target) const {
    ResTexObjData* data = static_cast<ResTexObjData*>(target);
    const ResTexObjData& source = ref();
    u32 i = 0;
    u32 usedMaps = source.usedMaps;
    data->usedMaps = usedMaps;
    for (; usedMaps != 0; usedMaps >>= 1, i++) {
        if (!(usedMaps & 1)) {
            continue;
        }
        detail::Copy32ByteBlocks(&data->textures[i], &source.textures[i], sizeof(GXTexObj));
    }
    return ResTexObj(data);
}

const GXTlutObj* ResTlutObj::GetTlut(GXTlut tlut) const {
    if (IsValid() && tlut >= GX_TLUT0 && tlut <= GX_TLUT7) {
        return &ptr()->palettes[tlut];
    }
    return NULL;
}

GXTlutObj* ResTlutObj::GetTlut(GXTlut tlut) {
    if (IsValid() && tlut >= GX_TLUT0 && tlut <= GX_TLUT7) {
        return &ptr()->palettes[tlut];
    }
    return NULL;
}

bool ResTlutObj::IsValidTlut(GXTlut tlut) const {
    if (IsValid() && tlut >= GX_TLUT0 && tlut <= GX_TLUT7) {
        return ptr()->usedTluts & (1 << tlut);
    }
    return false;
}

void ResTlutObj::Validate(GXTlut tlut) {
    if (IsValid() && tlut >= GX_TLUT0 && tlut <= GX_TLUT7) {
        ptr()->usedTluts |= (1 << tlut);
    }
}

void ResTlutObj::Invalidate(GXTlut tlut) {
    if (IsValid() && tlut >= GX_TLUT0 && tlut <= GX_TLUT7) {
        ptr()->usedTluts &= ~(1 << tlut);
    }
}

// Copies by blocks of 32 bytes, so less palettes may need less blocks
ResTlutObj ResTlutObj::CopyTo(void* target) const {
    ResTlutObjData* data = static_cast<ResTlutObjData*>(target);
    const ResTlutObjData& source = ref();
    u32 usedTluts = source.usedTluts;
    data->usedTluts = usedTluts;
    if (usedTluts != 0) {
        if (!(usedTluts & 0xFC)) {
            detail::Copy32ByteBlocks(&data->palettes, &source.palettes, 32);
        } else if (!(usedTluts & 0xE0)) {
            detail::Copy32ByteBlocks(&data->palettes, &source.palettes, 64);
        } else {
            detail::Copy32ByteBlocks(&data->palettes, &source.palettes, sizeof(GXTlutObj) * (GX_TLUT7 + 1));
        }
    }
    return ResTlutObj(data);
}

ResTexSrt ResTexSrt::CopyTo(void* target) const {
    ResTexSrtData* data = static_cast<ResTexSrtData*>(target);
    const ResTexSrtData& source = ref();
    u32 flags = source.flags;
    data->flags = flags;
    data->matrixMode = source.matrixMode;
    for (u32 i = 0; flags != 0; flags >>= TexSrt::FLAG_COUNT, i++) {
        if (!(flags & TexSrt::FLAGS_IDENTITY)) {
            continue;
        }
        const TexSrt& from = source.transforms[i];
        const TexMtxEffect& fromEffect = source.effects[i];
        TexSrt& to = data->transforms[i];
        TexMtxEffect& toEffect = data->effects[i];
        to.scaleS = from.scaleS;
        to.scaleT = from.scaleT;
        to.rotation = from.rotation;
        to.translationS = from.translationS;
        to.translationT = from.translationT;
        toEffect.camera = fromEffect.camera;
        toEffect.light = fromEffect.light;
        toEffect.mapMode = fromEffect.mapMode;
        toEffect.flags = fromEffect.flags;
        math::MTX34Copy(static_cast<math::MTX34*>(&toEffect.transform),
                        static_cast<const math::MTX34*>(&fromEffect.transform));
    }
    return ResTexSrt(data);
}

bool ResTexSrt::SetEffectMtx(u32 index, const math::MTX34* matrix) {
    if (index < ResTexSrtData::TEXTURE_COUNT) {
        TexMtxEffect& effect = ref().effects[index];
        if (matrix != NULL) {
            math::MTX34Copy(static_cast<math::MTX34*>(&effect.transform), matrix);
            effect.flags &= ~TexMtxEffect::FLAG_IDENTITY;
        } else {
            math::MTX34Identity(static_cast<math::MTX34*>(&effect.transform));
            effect.flags |= TexMtxEffect::FLAG_IDENTITY;
        }
        return true;
    }
    return false;
}

bool ResTexSrt::SetMapMode(u32 index, u32 mode, int camera, int light) {
    if (index < ResTexSrtData::TEXTURE_COUNT && mode < G3DState::TEXTURE_MATRIX_FUNCTION_COUNT) {
        ResTexSrtData& data = ref();
        TexMtxEffect& effect = data.effects[index];
        effect.mapMode = mode;
        effect.camera = camera >= 0 && camera < G3DState::CAMERA_COUNT ? static_cast<s8>(camera) : -1;
        effect.light = light >= 0 && light < G3DState::LIGHT_COUNT ? static_cast<s8>(light) : -1;
        return true;
    }
    return false;
}

void ResGenMode::GXSetNumTexGens(u8 count) {
    if (IsValid()) {
        ref().texGenCount = count;
    }
}

void ResGenMode::GXSetNumTevStages(u8 count) {
    if (IsValid()) {
        ref().tevStageCount = count;
    }
}

ResGenMode ResGenMode::CopyTo(void* target) const {
    ResGenModeData* data = static_cast<ResGenModeData*>(target);
    const ResGenModeData& source = ref();
    *data = source;
    return ResGenMode(data);
}

GXBool ResMatMisc::GXGetZCompLoc() const {
    if (IsValid()) {
        return ptr()->isDepthFirst;
    }
    return FALSE;
}

int ResMatMisc::GetLightSetIdx() const {
    if (IsValid()) {
        return ptr()->lightSet;
    }
    return -1;
}

int ResMatMisc::GetFogIdx() const {
    if (IsValid()) {
        return ptr()->fog;
    }
    return -1;
}

void ResMatMisc::GetIndirectTexMtxCalcMethod(GXIndTexMtxID id, ResMatMiscData::IndirectMethod* method, s8* light) {
    if (IsValid() && id >= GX_ITM_0 && id <= GX_ITM_2) {
        ResMatMiscData& data = *ptr();
        if (method != NULL) {
            *method = static_cast<ResMatMiscData::IndirectMethod>(data.indirectMethods[id - GX_ITM_0]);
        }
        if (light != NULL) {
            *light = data.normalMapLights[id - GX_ITM_0];
        }
    }
}

ResMatMisc ResMatMisc::CopyTo(void* target) const {
    ResMatMiscData* data = static_cast<ResMatMiscData*>(target);
    const ResMatMiscData& source = ref();
    *data = source;
    return ResMatMisc(data);
}

// How far the layer is from the skin, from 0 to 1
float ResMatFur::GetLyrRate(u32 layer) const {
    0.0f;
    1.0f;
    if (IsValid()) {
        u32 layerCount = ref().layerCount;
        switch (ref().interval) {
            case ResMatFurData::INTERVAL_UNIFORM:
                return float(layer + 1) / layerCount;
            case ResMatFurData::INTERVAL_TIP:
                return pow(float(layer + 1) / layerCount, 0.6f);
            default:
                return 0.0f;
        }
    }
    return 0.0f;
}

void ResMatPix::GXSetDstAlpha(GXBool isEnabled, u8 alpha) {
    u8* command = ref().constantAlpha;
    u32 value = GX_BITS(DSTALPHA_VALUE, alpha) | GX_BITS(DSTALPHA_ENABLE, isEnabled) | GX_BITS(BP_ID, BP_DST_ALPHA);
    detail::ResWriteBPCmd(command, value);
}

// This and the next getter mix the alpha and the green, in the original too
bool ResMatTevColor::GXGetTevColor(GXTevRegID id, GXColor* color) const {
    const u8(*commands)[RES_BP_COMMAND_SIZE] = ref().colors[id - 1];
    if (commands[0][0] == 0) {
        return false;
    }
    u32 regRA;
    detail::ResReadBPCmd(commands[0], &regRA);
    u32 regBG;
    detail::ResReadBPCmd(commands[1], &regBG);
    *color = detail::GetRGBA(RES_GET(regRA, TEVREG_LO), RES_GET(regBG, TEVREG_HI), RES_GET(regBG, TEVREG_LO),
                             RES_GET(regRA, TEVREG_HI));
    return true;
}

void ResMatTevColor::GXSetTevColor(GXTevRegID id, GXColor color) {
    u8(*commands)[RES_BP_COMMAND_SIZE] = ref().colors[id - 1];
    u32 regRA = GX_BITS(TEVREG_LO, color.r) | GX_BITS(TEVREG_HI, color.a) |
                GX_BITS(BP_ID, id * 2 + BP_TEV_REG_RA);
    u32 regBG = GX_BITS(TEVREG_LO, color.b) | GX_BITS(TEVREG_HI, color.g) |
                GX_BITS(BP_ID, id * 2 + BP_TEV_REG_BG);
    detail::ResWriteBPCmd(commands[0], regRA);
    detail::ResWriteBPCmd(commands[1], regBG);
    detail::ResWriteBPCmd(commands[2], regBG);
    detail::ResWriteBPCmd(commands[3], regBG);
}

bool ResMatTevColor::GXGetTevKColor(GXTevKColorID id, GXColor* color) const {
    const u8(*commands)[RES_BP_COMMAND_SIZE] = ref().constants[id];
    if (commands[0][0] == 0) {
        return false;
    }
    u32 regRA;
    detail::ResReadBPCmd(commands[0], &regRA);
    u32 regBG;
    detail::ResReadBPCmd(commands[1], &regBG);
    *color = detail::GetRGBA(RES_GET(regRA, TEVREG_LO), RES_GET(regBG, TEVREG_HI), RES_GET(regBG, TEVREG_LO),
                             RES_GET(regRA, TEVREG_HI));
    return true;
}

void ResMatTevColor::GXSetTevKColor(GXTevKColorID id, GXColor color) {
    u8(*commands)[RES_BP_COMMAND_SIZE] = ref().constants[id];
    u32 regRA = GX_BITS(TEVREG_LO, color.r) | GX_BITS(TEVREG_HI, color.a) | GX_BITS(TEVREG_KONST, 8) |
                GX_BITS(BP_ID, id * 2 + BP_TEV_REG_RA);
    u32 regBG = GX_BITS(TEVREG_LO, color.b) | GX_BITS(TEVREG_HI, color.g) | GX_BITS(TEVREG_KONST, 8) |
                GX_BITS(BP_ID, id * 2 + BP_TEV_REG_BG);
    detail::ResWriteBPCmd(commands[0], regRA);
    detail::ResWriteBPCmd(commands[1], regBG);
}

void ResMatIndMtxAndScale::CallDisplayList(u8 stageCount, bool isSync) const {
    if (stageCount == 0) {
        return;
    }
    const ResIndMtxAndScaleDL& list = ref();
    if (isSync) {
        GXCallDisplayList(const_cast<ResIndMtxAndScaleDL*>(&list), sizeof(ResIndMtxAndScaleDL));
    } else {
        GXFastCallDisplayList(const_cast<ResIndMtxAndScaleDL*>(&list), sizeof(ResIndMtxAndScaleDL));
    }
}

bool ResMatIndMtxAndScale::GXGetIndTexMtx(GXIndTexMtxID id, math::MTX34* matrix) const {
    s8 exponent;
    const u8(*commands)[RES_BP_COMMAND_SIZE];
    const ResIndMtxAndScaleDL& list = ref();
    switch (id) {
        case GX_ITM_0:
            commands = list.matrix0;
            break;
        case GX_ITM_1:
            commands = list.matrix1;
            break;
        case GX_ITM_2:
            commands = list.matrix2;
            break;
        default:
            return false;
    }
    if (commands[0][0] == 0) {
        return false;
    }
    u32 regA;
    detail::ResReadBPCmd(commands[0], &regA);
    u32 regB;
    detail::ResReadBPCmd(commands[1], &regB);
    u32 regC;
    detail::ResReadBPCmd(commands[2], &regC);
    u32 bits = RES_GET(regA, INDMTX_SCALE) << 0 | RES_GET(regB, INDMTX_SCALE) << 2 | RES_GET(regC, INDMTX_SCALE) << 4;
    exponent = static_cast<s8>(bits - INDIRECT_EXPONENT_BASE);
    float scale = 1.0f;
    if (exponent > 0) {
        while (exponent != 0) {
            exponent--;
            scale *= 2.0f;
        }
    } else if (exponent < 0) {
        while (exponent != 0) {
            exponent++;
            scale /= 2.0f;
        }
    }
    if (matrix != NULL) {
        matrix->m[0][0] = scale * INDIRECT_NUMBER(regA, INDMTX_ROW0);
        matrix->m[0][1] = scale * INDIRECT_NUMBER(regB, INDMTX_ROW0);
        matrix->m[0][2] = scale * INDIRECT_NUMBER(regC, INDMTX_ROW0);
        matrix->m[0][3] = 0.0f;
        matrix->m[1][0] = scale * INDIRECT_NUMBER(regA, INDMTX_ROW1);
        matrix->m[1][1] = scale * INDIRECT_NUMBER(regB, INDMTX_ROW1);
        matrix->m[1][2] = scale * INDIRECT_NUMBER(regC, INDMTX_ROW1);
        matrix->m[1][3] = 0.0f;
        matrix->m[2][0] = 0.0f;
        matrix->m[2][1] = 0.0f;
        matrix->m[2][2] = 1.0f;
        matrix->m[2][3] = 0.0f;
    }
    return true;
}

bool ResMatIndMtxAndScale::GXGetIndTexMtx(GXIndTexMtxID id, math::MTX34* matrix, s8* exponent) const {
    s8 unused;
    const u8(*commands)[RES_BP_COMMAND_SIZE];
    const ResIndMtxAndScaleDL& list = ref();
    switch (id) {
        case GX_ITM_0:
            commands = list.matrix0;
            break;
        case GX_ITM_1:
            commands = list.matrix1;
            break;
        case GX_ITM_2:
            commands = list.matrix2;
            break;
        default:
            return false;
    }
    if (commands[0][0] == 0) {
        return false;
    }
    u32 regA;
    detail::ResReadBPCmd(commands[0], &regA);
    u32 regB;
    detail::ResReadBPCmd(commands[1], &regB);
    u32 regC;
    detail::ResReadBPCmd(commands[2], &regC);
    u32 bits = RES_GET(regA, INDMTX_SCALE) << 0 | RES_GET(regB, INDMTX_SCALE) << 2 | RES_GET(regC, INDMTX_SCALE) << 4;
    if (exponent) {
        *exponent = static_cast<s8>(bits - INDIRECT_EXPONENT_BASE);
    }
    if (matrix != NULL) {
        matrix->m[0][0] = INDIRECT_NUMBER(regA, INDMTX_ROW0);
        matrix->m[0][1] = INDIRECT_NUMBER(regB, INDMTX_ROW0);
        matrix->m[0][2] = INDIRECT_NUMBER(regC, INDMTX_ROW0);
        matrix->m[0][3] = 0.0f;
        matrix->m[1][0] = INDIRECT_NUMBER(regA, INDMTX_ROW1);
        matrix->m[1][1] = INDIRECT_NUMBER(regB, INDMTX_ROW1);
        matrix->m[1][2] = INDIRECT_NUMBER(regC, INDMTX_ROW1);
        matrix->m[1][3] = 0.0f;
        matrix->m[2][0] = 0.0f;
        matrix->m[2][1] = 0.0f;
        matrix->m[2][2] = 1.0f;
        matrix->m[2][3] = 0.0f;
    }
    return true;
}

void ResMatIndMtxAndScale::GXSetIndTexMtx(GXIndTexMtxID id, const math::MTX34& matrix, s8 exponent) {
    u32 offset;
    u8(*commands)[RES_BP_COMMAND_SIZE];
    ResIndMtxAndScaleDL& list = ref();
    switch (id) {
        case GX_ITM_0:
            commands = list.matrix0;
            offset = 0;
            break;
        case GX_ITM_1:
            commands = list.matrix1;
            offset = 3;
            break;
        case GX_ITM_2:
            commands = list.matrix2;
            offset = 6;
            break;
        default:
            return;
    }
    exponent += static_cast<s8>(INDIRECT_EXPONENT_BASE);
    detail::ResWriteBPCmd(commands[0], GX_BITS(INDMTX_ROW0, INDIRECT_BITS(matrix.m[0][0])) |
                                           GX_BITS(INDMTX_ROW1, INDIRECT_BITS(matrix.m[1][0])) |
                                           GX_BITS(INDMTX_SCALE, exponent >> 0 & 3) |
                                           GX_BITS(BP_ID, offset + BP_IND_MTX_A));
    detail::ResWriteBPCmd(commands[1], GX_BITS(INDMTX_ROW0, INDIRECT_BITS(matrix.m[0][1])) |
                                           GX_BITS(INDMTX_ROW1, INDIRECT_BITS(matrix.m[1][1])) |
                                           GX_BITS(INDMTX_SCALE, exponent >> 2 & 3) |
                                           GX_BITS(BP_ID, offset + BP_IND_MTX_B));
    detail::ResWriteBPCmd(commands[2], GX_BITS(INDMTX_ROW0, INDIRECT_BITS(matrix.m[0][2])) |
                                           GX_BITS(INDMTX_ROW1, INDIRECT_BITS(matrix.m[1][2])) |
                                           GX_BITS(INDMTX_SCALE, exponent >> 4 & 3) |
                                           GX_BITS(BP_ID, offset + BP_IND_MTX_C));
}

bool ResMatChan::GXGetChanMatColor(GXChannelID id, GXColor* color) const {
    *color = ref().channels[id & 1].materialColor;
    return true;
}

bool ResMatChan::GXGetChanCtrl(GXChannelID id, GXBool* isEnabled, GXColorSrc* ambientSource,
                               GXColorSrc* materialSource, GXLightID* lights, GXDiffuseFn* diffuse,
                               GXAttnFn* attenuation) const {
    const ResChanData::Channel& channel = ref().channels[id & 1];
    u32 control;
    if ((id & 2) == 0) {
        control = channel.colorControl;
    } else {
        control = channel.alphaControl;
    }
    if (isEnabled != NULL) {
        *isEnabled = RES_GET(control, CHAN_ENABLE);
    }
    if (ambientSource != NULL) {
        *ambientSource = static_cast<GXColorSrc>(RES_GET(control, CHAN_AMB_SRC));
    }
    if (materialSource != NULL) {
        *materialSource = static_cast<GXColorSrc>(RES_GET(control, CHAN_MAT_SRC));
    }
    u32 lowLights = RES_GET(control, CHAN_LIGHTS_LO);
    u32 highLights = RES_GET(control, CHAN_LIGHTS_HI);
    if (lights != NULL) {
        *lights = static_cast<GXLightID>(lowLights | highLights << 4);
    }
    GXDiffuseFn channelDiffuse;
    GXAttnFn channelAttenuation;
    if (!RES_GET(control, CHAN_ATTN_SPOT)) {
        channelAttenuation = GX_AF_SPEC;
        channelDiffuse = GX_DF_NONE;
    } else if (!RES_GET(control, CHAN_ATTN_ENABLE)) {
        channelAttenuation = GX_AF_NONE;
        channelDiffuse = static_cast<GXDiffuseFn>(RES_GET(control, CHAN_DIFFUSE));
    } else {
        channelAttenuation = GX_AF_SPOT;
        channelDiffuse = static_cast<GXDiffuseFn>(RES_GET(control, CHAN_DIFFUSE));
    }
    if (diffuse != NULL) {
        *diffuse = channelDiffuse;
    }
    if (attenuation != NULL) {
        *attenuation = channelAttenuation;
    }
    return true;
}

ResMatChan ResMatChan::CopyTo(void* target) const {
    ResChanData* data = static_cast<ResChanData*>(target);
    const ResChanData& source = ref();
    *data = source;
    return ResMatChan(data);
}

void ResMatTexCoordGen::CallDisplayList(u8 count, bool isSync) const {
    if (count == 0) {
        return;
    }
    const ResTexCoordGenDL& list = ref();
    if (isSync) {
        if (count < 2) {
            GXCallDisplayList(const_cast<ResTexCoordGenDL*>(&list), 32);
        } else if (count < 4) {
            GXCallDisplayList(const_cast<ResTexCoordGenDL*>(&list), 64);
        } else if (count < 8) {
            GXCallDisplayList(const_cast<ResTexCoordGenDL*>(&list), 128);
        } else {
            GXCallDisplayList(const_cast<ResTexCoordGenDL*>(&list), sizeof(ResTexCoordGenDL));
        }
    } else {
        if (count < 2) {
            GXFastCallDisplayList(const_cast<ResTexCoordGenDL*>(&list), 32);
        } else if (count < 4) {
            GXFastCallDisplayList(const_cast<ResTexCoordGenDL*>(&list), 64);
        } else if (count < 8) {
            GXFastCallDisplayList(const_cast<ResTexCoordGenDL*>(&list), 128);
        } else {
            GXFastCallDisplayList(const_cast<ResTexCoordGenDL*>(&list), sizeof(ResTexCoordGenDL));
        }
    }
}

void ResMatTexCoordGen::GXSetTexCoordGen2(GXTexCoordID id, GXTexGenType type, GXTexGenSrc source,
                                          GXBool isNormalized, u32 postMatrix) {
    u8(*commands)[RES_XF_COMMAND_SIZE] = ref().generators[id];
    u32 hasThreeComponents = 0;
    u32 kind;
    u32 projection = 0;
    u32 row = 5;
    u32 bumpCoordinate = 5;
    u32 bumpLight = 0;
    switch (source) {
        case GX_TG_POS:
            row = 0;
            hasThreeComponents = 1;
            break;
        case GX_TG_NRM:
            row = 1;
            hasThreeComponents = 1;
            break;
        case GX_TG_BINRM:
            row = 3;
            hasThreeComponents = 1;
            break;
        case GX_TG_TANGENT:
            row = 4;
            hasThreeComponents = 1;
            break;
        case GX_TG_COLOR0:
            row = 2;
            break;
        case GX_TG_COLOR1:
            row = 2;
            break;
        case GX_TG_TEX0:
            row = 5;
            break;
        case GX_TG_TEX1:
            row = 6;
            break;
        case GX_TG_TEX2:
            row = 7;
            break;
        case GX_TG_TEX3:
            row = 8;
            break;
        case GX_TG_TEX4:
            row = 9;
            break;
        case GX_TG_TEX5:
            row = 10;
            break;
        case GX_TG_TEX6:
            row = 11;
            break;
        case GX_TG_TEX7:
            row = 12;
            break;
        case GX_TG_TEXCOORD0:
            bumpCoordinate = 0;
            break;
        case GX_TG_TEXCOORD1:
            bumpCoordinate = 1;
            break;
        case GX_TG_TEXCOORD2:
            bumpCoordinate = 2;
            break;
        case GX_TG_TEXCOORD3:
            bumpCoordinate = 3;
            break;
        case GX_TG_TEXCOORD4:
            bumpCoordinate = 4;
            break;
        case GX_TG_TEXCOORD5:
            bumpCoordinate = 5;
            break;
        case GX_TG_TEXCOORD6:
            bumpCoordinate = 6;
            break;
        default:
            break;
    }
    switch (type) {
        case GX_TG_MTX2x4:
            kind = TEXGEN_TYPE_REGULAR;
            break;
        case GX_TG_MTX3x4:
            kind = TEXGEN_TYPE_REGULAR;
            projection = 1;
            break;
        case GX_TG_BUMP0:
        case GX_TG_BUMP1:
        case GX_TG_BUMP2:
        case GX_TG_BUMP3:
        case GX_TG_BUMP4:
        case GX_TG_BUMP5:
        case GX_TG_BUMP6:
        case GX_TG_BUMP7:
            kind = TEXGEN_TYPE_BUMP;
            bumpLight = type - GX_TG_BUMP0;
            break;
        case GX_TG_SRTG:
            if (source == GX_TG_COLOR0) {
                kind = TEXGEN_TYPE_COLOR0;
            } else {
                kind = TEXGEN_TYPE_COLOR1;
            }
            break;
        default:
            return;
    }
    detail::ResWriteXFCmd(commands[0], id + XF_REG_TEX_GEN,
                          GX_BITS(TEXGEN_PROJECTION, projection) | GX_BITS(TEXGEN_THREE_COMP, hasThreeComponents) |
                              GX_BITS(TEXGEN_TYPE, kind) | GX_BITS(TEXGEN_SOURCE_ROW, row) |
                              GX_BITS(TEXGEN_BUMP_COORD, bumpCoordinate) | GX_BITS(TEXGEN_BUMP_LIGHT, bumpLight));
    detail::ResWriteXFCmd(commands[1], id + XF_REG_POST_TEX_GEN,
                          GX_BITS(POSTTEX_MTX, postMatrix - GX_PTTEXMTX0) |
                              GX_BITS(POSTTEX_NORMALIZE, isNormalized));
}

bool ResMat::Bind(const ResFile file) {
    u32 i;
    u32 boundCount = 0;
    u32 textureCount = GetNumResTexPlttInfo();
    for (i = 0; i < textureCount; i++) {
        if (GetResTexPlttInfo(i).Bind(file, GetResTexObj(), GetResTlutObj())) {
            boundCount++;
        }
    }
    return boundCount == textureCount;
}

void ResMat::Init() {
    DC::StoreRangeNoSync(GetResMatDLData(), sizeof(ResMatDLData));
}

ResTev ResMat::GetResTev() {
    return GetObject<ResTev>(ref().tevOffset);
}

ResMatFur ResMat::GetResMatFur() {
    return GetObject<ResMatFur>(ref().furOffset);
}

ResUserData ResMat::GetResUserData() {
    return GetObject<ResUserData>(ref().userDataOffset);
}

void ResTexPlttInfo::BindTex_(const ResTex texture, ResTexObj textures) {
    ResTexPlttInfoData& data = ref();
    data.texture = const_cast<ResTexData*>(&texture.ref());
    void* image;
    u16 width, height;
    float minLod, maxLod;
    GXBool mipmap;
    GXTexObj* object = textures.GetTexObj(data.map);
    if (HasPalette()) {
        GXCITexFmt format;
        texture.GetTexObjCIParam(&image, &width, &height, &format, &minLod, &maxLod, &mipmap);
        GXInitTexObjCI(object, image, width, height, format, data.wrapS, data.wrapT, mipmap, data.tlut);
    } else {
        GXTexFmt format;
        texture.GetTexObjParam(&image, &width, &height, &format, &minLod, &maxLod, &mipmap);
        GXInitTexObj(object, image, width, height, format, data.wrapS, data.wrapT, mipmap);
    }
    GXInitTexObjLOD(object, data.minFilter, data.magFilter, minLod, maxLod, data.lodBias, data.clampsBias,
                    data.hasEdgeLod, data.anisotropy);
    textures.Validate(data.map);
}

void ResTexPlttInfo::BindPltt_(const ResPltt palette, ResTlutObj palettes) {
    ResTexPlttInfoData& data = ref();
    data.palette = const_cast<ResPlttData*>(&palette.ref());
    GXTlutObj* object = palettes.GetTlut(static_cast<GXTlut>(data.map));
    GXInitTlutObj(object, const_cast<u16*>(palette.GetPlttData()), palette.GetFmt(), palette.GetNumEntries());
    palettes.Validate(static_cast<GXTlut>(data.map));
}

bool ResTexPlttInfo::Bind(const ResFile file, ResTexObj textures, ResTlutObj palettes) {
    bool isComplete = true;
    ResName textureName = GetTexResName();
    if (ref().texture == NULL) {
        ResTex texture = file.GetResTex(textureName);
        if (texture.IsValid() && (!HasPalette() || texture.HasPalette())) {
            BindTex_(texture, textures);
        } else {
            isComplete = false;
        }
    }
    if (ref().palette == NULL) {
        ResName paletteName = GetPlttResName();
        if (paletteName.IsValid()) {
            ResPltt palette = file.GetResPltt(paletteName);
            if (palette.IsValid()) {
                BindPltt_(palette, palettes);
            } else {
                isComplete = false;
            }
        }
    }
    return isComplete;
}

} // namespace g3d
} // namespace nw4r
