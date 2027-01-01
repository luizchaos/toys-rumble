#include "nw4hbm/lyt.h"
#include "nw4hbm/lyt_animation.h"

#include "nw4hbm/math.h"
#include "revolution/gx.h"
#include <string.h>

namespace nw4hbm {
namespace lyt {

namespace {

const GXColorS10 BLACK = {0, 0, 0, 0};
const GXColorS10 WHITE = {0xFF, 0xFF, 0xFF, 0xFF};

bool operator==(const GXColorS10& a, const GXColorS10& b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

bool operator!=(const GXColorS10& a, const GXColorS10& b) {
    return !(a == b);
}

// The rotation and the scale are around the center of the texture
void CalcTextureMtx(math::MTX34* matrix, const TexSRT& srt) {
    math::VEC2 center(0.5f, 0.5f);
    float cosine = math::CosDeg(srt.rotation);
    float sine = math::SinDeg(srt.rotation);
    float x;
    float y;

    x = cosine * srt.scale.x;
    y = -sine * srt.scale.y;
    matrix->m[0][0] = x;
    matrix->m[0][1] = y;
    matrix->m[0][2] = 0.0f;
    matrix->m[0][3] = srt.translation.x + center.x + x * -center.x + y * -center.y;

    x = sine * srt.scale.x;
    y = cosine * srt.scale.y;
    matrix->m[1][0] = x;
    matrix->m[1][1] = y;
    matrix->m[1][2] = 0.0f;
    matrix->m[1][3] = srt.translation.y + center.y + x * -center.x + y * -center.y;

    matrix->m[2][0] = 0.0f;
    matrix->m[2][1] = 0.0f;
    matrix->m[2][2] = 1.0f;
    matrix->m[2][3] = 0.0f;
}

void CalcIndTexMtx(float (*matrix)[3], const TexSRT& srt) {
    float cosine = math::CosDeg(srt.rotation);
    float sine = math::SinDeg(srt.rotation);
    matrix[0][0] = cosine * srt.scale.x;
    matrix[0][1] = -sine * srt.scale.y;
    matrix[0][2] = srt.translation.x;
    matrix[1][0] = sine * srt.scale.x;
    matrix[1][1] = cosine * srt.scale.y;
    matrix[1][2] = srt.translation.y;
}

void SetColorComponent(ut::Color* color, u32 component, s16 value) {
    u8 clamped = ut::Min<s16>(ut::Max<s16>(value, 0), 0xFF);
    switch (component) {
    case 0:
        color->r = clamped;
        break;
    case 1:
        color->g = clamped;
        break;
    case 2:
        color->b = clamped;
        break;
    case 3:
        color->a = clamped;
        break;
    }
}

// The hardware wants numbers between -1 and 1, and an exponent for all of them
void SetIndTexMtx(GXIndTexMtxID id, const float (*matrix)[3]) {
    s8 exponent = 0;
    float m00 = matrix[0][0];
    float m01 = matrix[0][1];
    float m02 = matrix[0][2];
    float m10 = matrix[1][0];
    float m11 = matrix[1][1];
    float m12 = matrix[1][2];
    float a00 = math::FAbs(m00);
    float a01 = math::FAbs(m01);
    float a02 = math::FAbs(m02);
    float a10 = math::FAbs(m10);
    float a11 = math::FAbs(m11);
    float a12 = math::FAbs(m12);

    if (a00 >= 1.0f || a01 >= 1.0f || a02 >= 1.0f || a10 >= 1.0f || a11 >= 1.0f || a12 >= 1.0f) {
        do {
            if (exponent >= 46) {
                break;
            }
            exponent++;
            m00 /= 2.0f;
            m01 /= 2.0f;
            m02 /= 2.0f;
            m10 /= 2.0f;
            m11 /= 2.0f;
            m12 /= 2.0f;
            a00 /= 2.0f;
            a01 /= 2.0f;
            a02 /= 2.0f;
            a10 /= 2.0f;
            a11 /= 2.0f;
            a12 /= 2.0f;
        } while (a00 >= 1.0f || a01 >= 1.0f || a02 >= 1.0f || a10 >= 1.0f || a11 >= 1.0f || a12 >= 1.0f);
    } else if (a00 < 0.5f && a01 < 0.5f && a02 < 0.5f && a10 < 0.5f && a11 < 0.5f && a12 < 0.5f) {
        do {
            exponent--;
            m00 *= 2.0f;
            m01 *= 2.0f;
            m02 *= 2.0f;
            m10 *= 2.0f;
            m11 *= 2.0f;
            m12 *= 2.0f;
            a00 *= 2.0f;
            a01 *= 2.0f;
            a02 *= 2.0f;
            a10 *= 2.0f;
            a11 *= 2.0f;
            a12 *= 2.0f;
        } while (a00 < 0.5f && a01 < 0.5f && a02 < 0.5f && a10 < 0.5f && a11 < 0.5f && a12 < 0.5f &&
                 exponent > -17);
    }
    float scaled[2][3] = {{m00, m01, m02}, {m10, m11, m12}};
    GXSetIndTexMtx(id, scaled, exponent);
}

void InitTexSRT(TexSRT* items, u32 count) {
    for (u32 i = 0; i < count; i++) {
        items[i].translation = math::VEC2(0.0f, 0.0f);
        items[i].rotation = 0.0f;
        items[i].scale = math::VEC2(1.0f, 1.0f);
    }
}

// Where each part starts in the memory of a material: after the one before it
u32 CalcOffsetTexSRT(const detail::MaterialCounts& counts) {
    return sizeof(GXTexObj) * counts.texMap;
}

u32 CalcOffsetTexCoordGen(const detail::MaterialCounts& counts) {
    return CalcOffsetTexSRT(counts) + sizeof(TexSRT) * counts.texSrt;
}

u32 CalcOffsetChanCtrl(const detail::MaterialCounts& counts) {
    return CalcOffsetTexCoordGen(counts) + sizeof(TexCoordGen) * counts.texCoordGen;
}

u32 CalcOffsetMatCol(const detail::MaterialCounts& counts) {
    return CalcOffsetChanCtrl(counts) + sizeof(ChanCtrl) * counts.chanCtrl;
}

u32 CalcOffsetTevSwap(const detail::MaterialCounts& counts) {
    return CalcOffsetMatCol(counts) + sizeof(ut::Color) * counts.materialColor;
}

u32 CalcOffsetAlphaCompare(const detail::MaterialCounts& counts) {
    return CalcOffsetTevSwap(counts) + sizeof(TevSwapMode) * 4 * counts.tevSwap;
}

u32 CalcOffsetBlendMode(const detail::MaterialCounts& counts) {
    return CalcOffsetAlphaCompare(counts) + sizeof(AlphaCompare) * counts.alphaCompare;
}

u32 CalcOffsetIndirectStage(const detail::MaterialCounts& counts) {
    return CalcOffsetBlendMode(counts) + sizeof(BlendMode) * counts.blendMode;
}

u32 CalcOffsetIndTexSRT(const detail::MaterialCounts& counts) {
    return CalcOffsetIndirectStage(counts) + sizeof(IndirectStage) * counts.indirectStage;
}

u32 CalcOffsetTevStage(const detail::MaterialCounts& counts) {
    return CalcOffsetIndTexSRT(counts) + sizeof(TexSRT) * counts.indirectSrt;
}

// The data of the user is the palette of the file, so a copy does not keep it
void CopyTexture(GXTexObj* target, const GXTexObj* source) {
    *target = *source;
    GXInitTexObjUserData(target, NULL);
}

u32 GetTexMtx(u32 index) {
    return GX_TEXMTX0 + index * 3;
}

u32 GetTexMtxIdx(u32 matrix) {
    return (matrix - GX_TEXMTX0) / 3;
}

} // namespace

Material::Material() {
    Init();
    memset(name_, 0, sizeof(name_));
}

Material::Material(const res::Material* file, const ResBlockSet& blocks) {
    Init();
    SetName(file->name);
    for (int i = 0; i < 3; i++) {
        tevColors_[i] = file->tevColors[i];
    }
    for (int i = 0; i < 4; i++) {
        tevKColors_[i] = static_cast<u32>(file->tevKColors[i]);
    }

    u32 offset = sizeof(res::Material);
    const res::TexMap* fileTexMaps = detail::AtOffset<res::TexMap>(file, offset);
    offset += file->counts.GetTexMapNum() * sizeof(res::TexMap);
    const TexSRT* fileSrts = detail::AtOffset<TexSRT>(file, offset);
    offset += file->counts.GetTexSRTNum() * sizeof(TexSRT);
    const TexCoordGen* fileTexCoordGens = detail::AtOffset<TexCoordGen>(file, offset);
    offset += file->counts.GetTexCoordGenNum() * sizeof(TexCoordGen);

    u8 texMapCount = ut::Min<u8>(file->counts.GetTexMapNum(), 8);
    u8 srtCount = ut::Min<u8>(file->counts.GetTexSRTNum(), 10);
    u8 texCoordGenCount = ut::Min<u8>(file->counts.GetTexCoordGenNum(), 8);
    bool hasChanCtrl = file->counts.GetChanCtrlNum() != 0;
    bool hasMaterialColor = file->counts.GetMatColNum() != 0;
    bool hasTevSwap = file->counts.HasTevSwapTable();
    bool hasAlphaCompare = file->counts.HasAlphaCompare();
    bool hasBlendMode = file->counts.HasBlendMode();
    u8 indirectSrtCount = ut::Min<u8>(file->counts.GetIndTexSRTNum(), 3);
    u8 indirectStageCount = ut::Min<u8>(file->counts.GetIndTexStageNum(), 4);
    u8 tevStageCount = ut::Min<u8>(file->counts.GetTevStageNum(), 16);
    ReserveGXMem(texMapCount, srtCount, texCoordGenCount, tevStageCount, hasTevSwap, indirectStageCount,
                 indirectSrtCount, hasChanCtrl, hasMaterialColor, hasAlphaCompare, hasBlendMode);

    if (memory_ != NULL) {
        SetTextureNum(texMapCount);
        if (texMapCount != 0) {
            const res::Texture* const textures = detail::AtOffset<res::Texture>(blocks.textures, sizeof(res::TextureList));
            GXTexObj* const texMaps = GetTexMapAry();
            for (u8 i = 0; i < counts_.texMap; i++) {
                const char* name = detail::AtOffset<char>(textures, textures[fileTexMaps[i].texture].nameOffset);
                void* image = blocks.accessor->GetResource('timg', name, NULL);
                SetTexture(i, static_cast<TPLPalette*>(image));
                GXInitTexObjWrapMode(&texMaps[i], static_cast<GXTexWrapMode>(fileTexMaps[i].wrapS),
                                     static_cast<GXTexWrapMode>(fileTexMaps[i].wrapT));
            }
        }

        TexSRT* srts = GetTexSRTAry();
        for (int i = 0; i < srtCount; i++) {
            srts[i].translation = fileSrts[i].translation;
            srts[i].rotation = fileSrts[i].rotation;
            srts[i].scale = fileSrts[i].scale;
        }

        TexCoordGen* texCoordGens = GetTexCoordGenAry();
        if (texCoordGenCount != 0) {
            for (u32 i = counts_.texCoordGen; i < texCoordGenCount; i++) {
                texCoordGens[i] = TexCoordGen();
            }
            counts_.texCoordGen = texCoordGenCount;
        }
        for (int i = 0; i < counts_.texCoordGen; i++) {
            texCoordGens[i] = fileTexCoordGens[i];
        }

        if (hasChanCtrl) {
            *GetChanCtrlAry() = *detail::AtOffset<ChanCtrl>(file, offset);
            offset += sizeof(ChanCtrl);
        }
        if (hasMaterialColor) {
            *GetMatColAry() = *detail::AtOffset<ut::Color>(file, offset);
            offset += sizeof(ut::Color);
        }
        if (hasTevSwap) {
            const TevSwapMode* source = detail::AtOffset<TevSwapMode>(file, offset);
            TevSwapMode* modes = GetTevSwapAry();
            for (int i = 0; i < 4; i++) {
                modes[i] = source[i];
            }
            offset += 4 * sizeof(TevSwapMode);
        }
        if (indirectSrtCount != 0) {
            TexSRT* srts = GetIndTexSRTAry();
            const TexSRT* source = detail::AtOffset<TexSRT>(file, offset);
            for (int i = 0; i < indirectSrtCount; i++) {
                srts[i] = source[i];
            }
        }
        offset += file->counts.GetIndTexSRTNum() * sizeof(TexSRT);
        if (indirectStageCount != 0) {
            SetIndStageNum(indirectStageCount);
            IndirectStage* stages = GetIndirectStageAry();
            const IndirectStage* source = detail::AtOffset<IndirectStage>(file, offset);
            for (int i = 0; i < indirectStageCount; i++) {
                stages[i] = source[i];
            }
        }
        offset += file->counts.GetIndTexStageNum() * sizeof(IndirectStage);
        if (tevStageCount != 0) {
            SetTevStageNum(tevStageCount);
            TevStage* stages = GetTevStageAry();
            const TevStage* source = detail::AtOffset<TevStage>(file, offset);
            for (int i = 0; i < tevStageCount; i++) {
                stages[i] = source[i];
            }
        }
        offset += file->counts.GetTevStageNum() * sizeof(TevStage);
        if (hasAlphaCompare) {
            *GetAlphaComparePtr() = *detail::AtOffset<AlphaCompare>(file, offset);
            offset += sizeof(AlphaCompare);
        }
        if (hasBlendMode) {
            *GetBlendModePtr() = *detail::AtOffset<BlendMode>(file, offset);
        }
    }
}

void Material::Init() {
    tevColors_[0] = BLACK;
    tevColors_[1] = WHITE;
    tevColors_[2] = WHITE;
    InitCounts(&capacities_);
    InitCounts(&counts_);
    isUserAllocated_ = false;
    memory_ = NULL;
}

Material::~Material() {
    UnbindAllAnimation();
    if (memory_ != NULL) {
        Layout::FreeMemory(memory_);
        memory_ = NULL;
    }
}

void Material::InitCounts(detail::MaterialCounts* counts) {
    counts->texMap = 0;
    counts->texSrt = 0;
    counts->texCoordGen = 0;
    counts->indirectSrt = 0;
    counts->indirectStage = 0;
    counts->tevSwap = 0;
    counts->tevStage = 0;
    counts->chanCtrl = 0;
    counts->materialColor = 0;
    counts->alphaCompare = 0;
    counts->blendMode = 0;
}

// Only if something does not fit in the memory that it already has
void Material::ReserveGXMem(u8 texMaps, u8 texSrts, u8 texCoordGens, u8 tevStages, bool hasTevSwap, u8 indirectStages,
                            u8 indirectSrts, bool hasChanCtrl, bool hasMaterialColor, bool hasAlphaCompare,
                            bool hasBlendMode) {
    int tevSwaps = hasTevSwap ? 1 : 0;
    int chanCtrls = hasChanCtrl ? 1 : 0;
    int materialColors = hasMaterialColor ? 1 : 0;
    int alphaCompares = hasAlphaCompare ? 1 : 0;
    int blendModes = hasBlendMode ? 1 : 0;
    if (capacities_.texMap >= texMaps && capacities_.texSrt >= texSrts && capacities_.texCoordGen >= texCoordGens &&
        capacities_.tevStage >= tevStages && capacities_.tevSwap >= tevSwaps &&
        capacities_.indirectStage >= indirectStages && capacities_.indirectSrt >= indirectSrts &&
        capacities_.chanCtrl >= chanCtrls && capacities_.materialColor >= materialColors &&
        capacities_.alphaCompare >= alphaCompares && capacities_.blendMode >= blendModes) {
        return;
    }
    if (memory_ != NULL) {
        Layout::FreeMemory(memory_);
        memory_ = NULL;
        InitCounts(&capacities_);
        InitCounts(&counts_);
    }
    memory_ = Layout::AllocMemory(
        4 * (materialColors + chanCtrls + texCoordGens + tevSwaps + alphaCompares + blendModes + indirectStages) +
        static_cast<int>(sizeof(TexSRT)) * texSrts + static_cast<int>(sizeof(GXTexObj)) * texMaps +
        static_cast<int>(sizeof(TexSRT)) * indirectSrts + static_cast<int>(sizeof(TevStage)) * tevStages);
    if (memory_ == NULL) {
        return;
    }

    capacities_.texMap = texMaps;
    capacities_.texSrt = texSrts;
    capacities_.texCoordGen = texCoordGens;
    capacities_.indirectSrt = indirectSrts;
    capacities_.indirectStage = indirectStages;
    capacities_.tevSwap = tevSwaps;
    capacities_.tevStage = tevStages;
    capacities_.chanCtrl = chanCtrls;
    capacities_.materialColor = materialColors;
    capacities_.alphaCompare = alphaCompares;
    capacities_.blendMode = blendModes;

    counts_.texSrt = capacities_.texSrt;
    InitTexSRT(GetTexSRTAry(), counts_.texSrt);
    counts_.indirectSrt = capacities_.indirectSrt;
    InitTexSRT(GetIndTexSRTAry(), counts_.indirectSrt);
    counts_.chanCtrl = capacities_.chanCtrl;
    if (counts_.chanCtrl != 0) {
        *GetChanCtrlAry() = ChanCtrl();
    }
    counts_.materialColor = capacities_.materialColor;
    if (counts_.materialColor != 0) {
        *GetMatColAry() = 0xFFFFFFFF;
    }
    counts_.tevSwap = capacities_.tevSwap;
    if (counts_.tevSwap != 0) {
        TevSwapMode* modes = GetTevSwapAry();
        modes[0].Set(GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
        modes[1].Set(GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_ALPHA);
        modes[2].Set(GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN, GX_CH_ALPHA);
        modes[3].Set(GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE, GX_CH_ALPHA);
    }
    counts_.alphaCompare = capacities_.alphaCompare;
    if (counts_.alphaCompare != 0) {
        *GetAlphaComparePtr() = AlphaCompare();
    }
    counts_.blendMode = capacities_.blendMode;
    if (counts_.blendMode != 0) {
        *GetBlendModePtr() = BlendMode();
    }
}

const GXTexObj* Material::GetTexMapAry() const {
    return detail::AtOffset<GXTexObj>(memory_, 0);
}

GXTexObj* Material::GetTexMapAry() {
    return detail::AtOffset<GXTexObj>(memory_, 0);
}

TexSRT* Material::GetTexSRTAry() {
    return detail::AtOffset<TexSRT>(memory_, CalcOffsetTexSRT(capacities_));
}

TexCoordGen* Material::GetTexCoordGenAry() {
    return detail::AtOffset<TexCoordGen>(memory_, CalcOffsetTexCoordGen(capacities_));
}

ChanCtrl* Material::GetChanCtrlAry() {
    return detail::AtOffset<ChanCtrl>(memory_, CalcOffsetChanCtrl(capacities_));
}

ut::Color* Material::GetMatColAry() {
    return detail::AtOffset<ut::Color>(memory_, CalcOffsetMatCol(capacities_));
}

TevSwapMode* Material::GetTevSwapAry() {
    return detail::AtOffset<TevSwapMode>(memory_, CalcOffsetTevSwap(capacities_));
}

AlphaCompare* Material::GetAlphaComparePtr() {
    return detail::AtOffset<AlphaCompare>(memory_, CalcOffsetAlphaCompare(capacities_));
}

BlendMode* Material::GetBlendModePtr() {
    return detail::AtOffset<BlendMode>(memory_, CalcOffsetBlendMode(capacities_));
}

IndirectStage* Material::GetIndirectStageAry() {
    return detail::AtOffset<IndirectStage>(memory_, CalcOffsetIndirectStage(capacities_));
}

TexSRT* Material::GetIndTexSRTAry() {
    return detail::AtOffset<TexSRT>(memory_, CalcOffsetIndTexSRT(capacities_));
}

TevStage* Material::GetTevStageAry() {
    return detail::AtOffset<TevStage>(memory_, CalcOffsetTevStage(capacities_));
}

void Material::SetName(const char* name) {
    strncpy(name_, name, sizeof(name_));
}

void Material::SetTextureNum(u8 count) {
    if (count != 0) {
        GXTexObj* const items = GetTexMapAry();
        for (u32 i = counts_.texMap; i < count; i++) {
            memset(&items[i], 0, sizeof(items[i]));
        }
        counts_.texMap = count;
    }
}

void Material::SetTexCoordGenNum(u8 count) {
    if (count != 0) {
        TexCoordGen* const items = GetTexCoordGenAry();
        for (u32 i = counts_.texCoordGen; i < count; i++) {
            items[i] = TexCoordGen();
        }
        counts_.texCoordGen = count;
    }
}

void Material::SetTevStageNum(u8 count) {
    if (count != 0) {
        TevStage* items = GetTevStageAry();
        for (u32 i = counts_.tevStage; i < count; i++) {
            items[i] = TevStage();
        }
        counts_.tevStage = count;
    }
}

void Material::SetIndStageNum(u8 count) {
    if (count != 0) {
        IndirectStage* items = GetIndirectStageAry();
        for (u32 i = counts_.indirectStage; i < count; i++) {
            items[i] = IndirectStage();
        }
        counts_.indirectStage = count;
    }
}

void Material::GetTexture(GXTexObj* texture, u8 index) const {
    CopyTexture(texture, &GetTexMapAry()[index]);
}

void Material::SetTexture(u8 index, TPLPalette* file) {
    GXTexObj* texture = &GetTexMapAry()[index];
    detail::InitGXTexObjFromTPL(texture, file, 0);
}

void Material::SetTextureNoWrap(u8 index, TPLPalette* file) {
    GXTexObj* texture = &GetTexMapAry()[index];
    GXTexWrapMode wrapS = GXGetTexObjWrapS(texture);
    GXTexWrapMode wrapT = GXGetTexObjWrapT(texture);
    detail::InitGXTexObjFromTPL(texture, file, 0);
    GXInitTexObjWrapMode(texture, wrapS, wrapT);
}

void Material::SetTexture(u8 index, const GXTexObj& texture) {
    GXTexObj* target = &GetTexMapAry()[index];
    CopyTexture(target, &texture);
}

// The material color, and then the colors of the registers and the constant ones
void Material::SetColorElement(u32 index, s16 value) {
    switch (index) {
    case 0:
    case 1:
    case 2:
    case 3:
        if (counts_.materialColor >= 1) {
            SetColorComponent(GetMatColAry(), index & 3, value);
        }
        break;
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
    case 13:
    case 14:
    case 15: {
        u32 tevColor = (index - 4) / 4;
        switch ((index - 4) & 3) {
        case 0:
            tevColors_[tevColor].r = value;
            break;
        case 1:
            tevColors_[tevColor].g = value;
            break;
        case 2:
            tevColors_[tevColor].b = value;
            break;
        case 3:
            tevColors_[tevColor].a = value;
            break;
        }
        break;
    }
    case 16:
    case 17:
    case 18:
    case 19:
    case 20:
    case 21:
    case 22:
    case 23:
    case 24:
    case 25:
    case 26:
    case 27:
    case 28:
    case 29:
    case 30:
    case 31: {
        u32 tevKColor = (index - 16) / 4;
        SetColorComponent(&tevKColors_[tevKColor], (index - 16) & 3, value);
        break;
    }
    }
}

bool Material::SetupGX(bool hasVertexColors, u8 alpha) {
    // For the textures after the first one, when the file has no stages
    static GXTevKColorSel constantColors[8] = {
        GX_TEV_KCSEL_K3_A, GX_TEV_KCSEL_K3_B, GX_TEV_KCSEL_K3_G, GX_TEV_KCSEL_K3_R,
        GX_TEV_KCSEL_K2_A, GX_TEV_KCSEL_K2_B, GX_TEV_KCSEL_K2_G, GX_TEV_KCSEL_K2_R,
    };
    static GXTevKAlphaSel constantAlphas[8] = {
        GX_TEV_KASEL_K3_A, GX_TEV_KASEL_K3_B, GX_TEV_KASEL_K3_G, GX_TEV_KASEL_K3_R,
        GX_TEV_KASEL_K2_A, GX_TEV_KASEL_K2_B, GX_TEV_KASEL_K2_G, GX_TEV_KASEL_K2_R,
    };

    // The color of the rasterizer, from the vertices or from the material
    bool usesVertexColor = true;
    bool usesMaterialColor = false;
    GXSetNumChans(1);
    if (IsChanCtrlCap()) {
        ChanCtrl* control = GetChanCtrlAry();
        GXSetChanCtrl(GX_COLOR0, false, GX_SRC_REG, control->GetColorSrc(), GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
        GXSetChanCtrl(GX_ALPHA0, false, GX_SRC_REG, control->GetAlphaSrc(), GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
        usesVertexColor = control->GetColorSrc() == GX_SRC_VTX || control->GetAlphaSrc() == GX_SRC_VTX;
        usesMaterialColor = control->GetColorSrc() == GX_SRC_REG || control->GetAlphaSrc() == GX_SRC_REG;
    } else {
        GXSetChanCtrl(GX_COLOR0A0, FALSE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    }
    bool usesRasterizer = false;
    if (usesVertexColor) {
        usesRasterizer = usesRasterizer || hasVertexColors;
    }
    if (usesMaterialColor) {
        ut::Color color = 0xFFFFFFFF;
        if (IsMatColorCap()) {
            color = *GetMatColAry();
        }
        color = detail::MultipleAlpha(color, alpha);
        GXSetChanMatColor(GX_COLOR0A0, color);
        usesRasterizer = usesRasterizer || color != 0xFFFFFFFF;
    }

    // The coordinates of the textures
    bool usesMatrices = false;
    bool isMatrixUsed[10];
    for (int i = 0; i < 10; i++) {
        isMatrixUsed[i] = false;
    }
    GXSetNumTexGens(counts_.texCoordGen);
    if (counts_.texCoordGen != 0) {
        TexCoordGen* texCoordGens = GetTexCoordGenAry();
        for (int i = 0; i < counts_.texCoordGen; i++) {
            u32 matrix = texCoordGens[i].GetTexMtx();
            if (texCoordGens[i].GetTexGenType() == GX_TG_MTX2x4 && matrix != GX_IDENTITY) {
                isMatrixUsed[GetTexMtxIdx(matrix)] = true;
                usesMatrices = true;
            }
            GXSetTexCoordGen((GXTexCoordID)i, texCoordGens[i].GetTexGenType(), texCoordGens[i].GetTexGenSrc(), matrix);
        }
    }
    if (usesMatrices) {
        TexSRT* const srts = GetTexSRTAry();
        for (u8 i = 0; i < counts_.texSrt; i++) {
            if (isMatrixUsed[i]) {
                math::MTX34 matrix;
                CalcTextureMtx(&matrix, srts[i]);
                GXLoadTexMtxImm(matrix, GetTexMtx(i), GX_MTX2x4);
            }
        }
    }

    // The textures, and their palettes
    if (counts_.texMap != 0) {
        u32 nextPalette = GX_TLUT0;
        GXTexObj* texMaps = GetTexMapAry();
        for (int i = 0; i < counts_.texMap; i++) {
            GXTexObj texture = texMaps[i];
            int format = GXGetTexObjFmt(&texture);
            if (format == GX_TF_C4 || format == GX_TF_C8) {
                TPLClutHeader* header = static_cast<TPLClutHeader*>(GXGetTexObjUserData(&texture));
                if (header != NULL) {
                    GXTlutObj palette;
                    GXInitTlutObj(&palette, header->data, header->format, header->numEntries);
                    GXLoadTlut(&palette, nextPalette);
                    GXInitTexObjTlut(&texture, nextPalette);
                    nextPalette++;
                }
            }
            GXLoadTexObj(&texture, (GXTexMapID)i);
        }
    }

    // The colors of the stages
    GXSetTevColorS10(GX_TEVREG0, tevColors_[0]);
    GXSetTevColorS10(GX_TEVREG1, tevColors_[1]);
    GXSetTevColorS10(GX_TEVREG2, tevColors_[2]);
    GXSetTevKColor(GX_KCOLOR0, tevKColors_[0]);
    GXSetTevKColor(GX_KCOLOR1, tevKColors_[1]);
    GXSetTevKColor(GX_KCOLOR2, tevKColors_[2]);
    GXSetTevKColor(GX_KCOLOR3, tevKColors_[3]);
    if (IsTevSwapCap()) {
        TevSwapMode* modes = GetTevSwapAry();
        for (int i = 0; i < 4; i++) {
            GXSetTevSwapModeTable((GXTevSwapSel)i, modes[i].GetR(), modes[i].GetG(), modes[i].GetB(), modes[i].GetA());
        }
    } else {
        GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
        GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_ALPHA);
        GXSetTevSwapModeTable(GX_TEV_SWAP2, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN, GX_CH_ALPHA);
        GXSetTevSwapModeTable(GX_TEV_SWAP3, GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE, GX_CH_ALPHA);
    }

    // The stages
    bool usesIndirectMatrices = false;
    bool isIndirectMatrixUsed[3];
    for (int i = 0; i < 3; i++) {
        isIndirectMatrixUsed[i] = false;
    }
    if (counts_.tevStage != 0) {
        GXSetNumTevStages(counts_.tevStage);
        TevStage* stages = GetTevStageAry();
        for (int i = 0; i < counts_.tevStage; i++) {
            GXTevStageID id = (GXTevStageID)i;
            GXSetTevOrder(id, stages[i].GetTexCoordGen(), stages[i].GetTexMap(), stages[i].GetColorChan());
            GXSetTevSwapMode(id, stages[i].GetRasSwapSel(), stages[i].GetTexSwapSel());
            GXSetTevColorIn(id, stages[i].GetColorInA(), stages[i].GetColorInB(), stages[i].GetColorInC(),
                            stages[i].GetColorInD());
            GXSetTevColorOp(id, stages[i].GetColorOp(), stages[i].GetColorBias(), stages[i].GetColorScale(),
                            stages[i].IsColorClamp(), stages[i].GetColorOutReg());
            GXSetTevKColorSel(id, stages[i].GetKColorSel());
            GXSetTevAlphaIn(id, stages[i].GetAlphaInA(), stages[i].GetAlphaInB(), stages[i].GetAlphaInC(),
                            stages[i].GetAlphaInD());
            GXSetTevAlphaOp(id, stages[i].GetAlphaOp(), stages[i].GetAlphaBias(), stages[i].GetAlphaScale(),
                            stages[i].IsAlphaClamp(), stages[i].GetAlphaOutReg());
            GXSetTevKAlphaSel(id, stages[i].GetKAlphaSel());
            GXIndTexMtxID matrix = stages[i].GetIndMtxSel();
            GXSetTevIndirect(id, stages[i].GetIndStage(), stages[i].GetIndFormat(), stages[i].GetIndBiasSel(), matrix,
                             stages[i].GetIndWrapS(), stages[i].GetIndWrapT(), stages[i].IsIndAddPrev(),
                             stages[i].IsIndUtcLod(), stages[i].GetIndAlphaSel());
            if (GX_ITM_0 <= matrix && matrix <= GX_ITM_2) {
                isIndirectMatrixUsed[matrix - GX_ITM_0] = true;
                usesIndirectMatrices = true;
            }
        }
        usesRasterizer = true;
    } else {
        // Without stages in the file, the usual ones: the textures, mixed by the constant colors when there are some,
        // then the two colors of the material and at last the color of the vertices
        u8 stage = 0;
        if (counts_.texMap == 0) {
            GXTevStageID id = (GXTevStageID)stage;
            GXSetTevOrder(id, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
            GXSetTevColorIn(id, GX_CC_ZERO, GX_CC_C1, GX_CC_RASC, GX_CC_ZERO);
            GXSetTevAlphaIn(id, GX_CA_ZERO, GX_CA_A1, GX_CA_RASA, GX_CA_ZERO);
            usesRasterizer = true;
            stage++;
        } else {
            if (counts_.texMap == 1) {
                GXTevStageID id = (GXTevStageID)stage;
                GXSetTevOrder(id, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
                GXSetTevColorIn(id, GX_CC_C0, GX_CC_C1, GX_CC_TEXC, GX_CC_ZERO);
                GXSetTevAlphaIn(id, GX_CA_A0, GX_CA_A1, GX_CA_TEXA, GX_CA_ZERO);
                stage++;
            } else {
                if (counts_.texMap == 2) {
                    GXTevStageID id = (GXTevStageID)stage;
                    GXSetTevOrder(id, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR_NULL);
                    GXSetTevColorIn(id, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC);
                    GXSetTevAlphaIn(id, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
                    stage++;
                    id = (GXTevStageID)stage;
                    GXSetTevOrder(id, GX_TEXCOORD1, GX_TEXMAP1, GX_COLOR_NULL);
                    GXSetTevColorIn(id, GX_CC_TEXC, GX_CC_CPREV, GX_CC_KONST, GX_CC_ZERO);
                    GXSetTevAlphaIn(id, GX_CA_TEXA, GX_CA_APREV, GX_CA_KONST, GX_CA_ZERO);
                    GXSetTevKColorSel(id, constantColors[0]);
                    GXSetTevKAlphaSel(id, constantAlphas[0]);
                    stage++;
                } else {
                    for (int i = 0; i < counts_.texMap; i++) {
                        GXTevStageID id = (GXTevStageID)stage;
                        GXSetTevOrder(id, (GXTexCoordID)i, (GXTexMapID)i, GX_COLOR_NULL);
                        GXTevColorArg lastColor = i == 0 ? GX_CC_ZERO : GX_CC_CPREV;
                        GXTevAlphaArg lastAlpha = i == 0 ? GX_CA_ZERO : GX_CA_APREV;
                        GXSetTevColorIn(id, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, lastColor);
                        GXSetTevAlphaIn(id, GX_CA_ZERO, GX_CA_TEXA, GX_CA_KONST, lastAlpha);
                        GXSetTevKColorSel(id, constantColors[i]);
                        GXSetTevKAlphaSel(id, constantAlphas[i]);
                        stage++;
                    }
                }
                if (tevColors_[0] != BLACK || tevColors_[1] != WHITE) {
                    GXTevStageID id = (GXTevStageID)stage;
                    GXSetTevOrder(id, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
                    GXSetTevColorIn(id, GX_CC_C0, GX_CC_C1, GX_CC_CPREV, GX_CC_ZERO);
                    GXSetTevAlphaIn(id, GX_CA_A0, GX_CA_A1, GX_CA_APREV, GX_CA_ZERO);
                    stage++;
                }
            }
            if (usesRasterizer) {
                GXTevStageID id = (GXTevStageID)stage;
                GXSetTevOrder(id, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
                GXSetTevColorIn(id, GX_CC_ZERO, GX_CC_CPREV, GX_CC_RASC, GX_CC_ZERO);
                GXSetTevAlphaIn(id, GX_CA_ZERO, GX_CA_APREV, GX_CA_RASA, GX_CA_ZERO);
                stage++;
            }
        }
        const u8 count = stage;
        for (u8 i = 0; i < count; i++) {
            GXTevStageID id = (GXTevStageID)i;
            GXSetTevColorOp(id, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, TRUE, GX_TEVPREV);
            GXSetTevAlphaOp(id, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, TRUE, GX_TEVPREV);
            GXSetTevDirect(id);
            GXSetTevSwapMode(id, GX_TEV_SWAP0, GX_TEV_SWAP0);
        }
        GXSetNumTevStages(count);
    }

    // The textures that move the coordinates of the others
    if (usesIndirectMatrices) {
        TexSRT* srts = GetIndTexSRTAry();
        for (int i = 0; i < counts_.indirectSrt; i++) {
            if (isIndirectMatrixUsed[i]) {
                float matrix[2][3];
                CalcIndTexMtx(matrix, srts[i]);
                SetIndTexMtx((GXIndTexMtxID)(GX_ITM_0 + i), matrix);
            }
        }
    }
    GXSetNumIndStages(counts_.indirectStage);
    if (counts_.indirectStage != 0) {
        IndirectStage* stages = GetIndirectStageAry();
        for (int i = 0; i < counts_.indirectStage; i++) {
            GXIndTexStageID id = (GXIndTexStageID)i;
            GXSetIndTexOrder(id, stages[i].GetTexCoordGen(), stages[i].GetTexMap());
            GXSetIndTexCoordScale(id, stages[i].GetScaleS(), stages[i].GetScaleT());
        }
    }

    if (IsAlphaCompareCap()) {
        AlphaCompare* compare = GetAlphaComparePtr();
        GXSetAlphaCompare(compare->GetComp0(), compare->GetRef0(), compare->GetOp(), compare->GetComp1(),
                          compare->GetRef1());
    } else {
        GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
    }
    if (IsBlendModeCap()) {
        BlendMode* mode = GetBlendModePtr();
        GXSetBlendMode(mode->GetType(), mode->GetSrcFactor(), mode->GetDstFactor(), mode->GetOp());
    } else {
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET);
    }
    return usesRasterizer && usesVertexColor;
}

void Material::BindAnimation(AnimTransform* animation) {
    animation->Bind(this);
}

void Material::UnbindAnimation(AnimTransform* animation) {
    for (AnimationLinkList::Iterator it = animations_.GetBeginIter(); it != animations_.GetEndIter();) {
        AnimationLinkList::Iterator current = it++;
        if (animation == NULL || current->GetAnimTransform() == animation) {
            animations_.Erase(current);
            current->Reset();
        }
    }
}

void Material::UnbindAllAnimation() {
    UnbindAnimation(NULL);
}

void Material::Animate() {
    for (AnimationLinkList::Iterator it = animations_.GetBeginIter(); it != animations_.GetEndIter(); ++it) {
        if (it->IsEnable()) {
            AnimTransform* animation = it->GetAnimTransform();
            animation->Animate(it->GetIndex(), this);
        }
    }
}

void Material::AddAnimationLink(AnimationLink* link) {
    animations_.PushBack(link);
}

AnimationLink* Material::FindAnimationLink(AnimTransform* animation) {
    return detail::FindAnimationLink(&animations_, animation);
}

void Material::SetAnimationEnable(AnimTransform* animation, bool enable) {
    AnimationLink* link = FindAnimationLink(animation);
    if (link != NULL) {
        link->SetEnable(enable);
    }
}

namespace detail {

Size GetTextureSize(Material* material, u8 texture) {
    if (texture >= material->GetTextureNum()) {
        return Size(0.0f, 0.0f);
    }
    GXTexObj object;
    material->GetTexture(&object, texture);
    return Size(GXGetTexObjWidth(&object), GXGetTexObjHeight(&object));
}

} // namespace detail

} // namespace lyt
} // namespace nw4hbm
