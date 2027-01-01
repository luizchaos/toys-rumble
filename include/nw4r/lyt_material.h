#ifndef NW4R_LYT_MATERIAL_H
#define NW4R_LYT_MATERIAL_H

#include "nw4r/lyt_files.h"
#include "nw4r/ut.h"
#include "revolution/gx.h"
#include "types.h"

// An image file (.tpl)
struct TPLDescriptor;
struct TPLPalette;

namespace nw4r {
namespace lyt {

class AnimResource;
class AnimTransform;

// The connection of an animation with a pane or with a material, which has a list of them
class AnimationLink {
public:
    AnimationLink() { Reset(); }

    void Set(AnimTransform* animation, u16 index, bool disable) {
        animation_ = animation;
        index_ = index;
        isDisabled_ = disable;
    }
    void Reset() { Set(NULL, 0, false); }

    AnimTransform* GetAnimTransform() const { return animation_; }
    u16 GetIndex() const { return index_; }
    bool IsEnable() const { return !isDisabled_; }
    void SetEnable(bool enable) { isDisabled_ = !enable; }

private:
    ut::LinkListNode node_;
    AnimTransform* animation_;
    u16 index_; // Of the content in the file
    bool isDisabled_;
};

typedef ut::LinkList<AnimationLink, 0> AnimationLinkList;

// A texture and how to read it
class TexMap {
public:
    TexMap() : image_(NULL), width_(0), height_(0) {
        flags_.textureFormat = 0;
        flags_.mipmap = 0;
        flags_.wrapS = 0;
        flags_.wrapT = 0;
        flags_.minFilter = 1;
        flags_.magFilter = 1;
        minLod_ = 0.0f;
        maxLod_ = 0.0f;
        lodBias_ = 0;
        flags_.biasClampEnable = 0;
        flags_.edgeLodEnable = 0;
        palette_ = NULL;
        flags_.anisotropy = 0;
        flags_.paletteFormat = 0;
        paletteEntryCount_ = 0;
    }
    TexMap(TPLPalette* file, u32 index) { Set(file, index); }
    TexMap(const GXTexObj& texture) { Set(texture); }

    void Set(TPLPalette* file, u32 index);
    void Set(const TPLDescriptor* image);
    void Set(const GXTexObj& texture); // Without the palette
    void ReplaceImage(TPLPalette* file, u32 index);
    void ReplaceImage(const TPLDescriptor* image);

    void Get(GXTexObj* texture) const;
    void Get(GXTlutObj* palette) const;

    void* GetImage() const { return image_; }
    void* GetPalette() const { return palette_; }
    u16 GetWidth() const { return width_; }
    u16 GetHeight() const { return height_; }
    float GetMinLOD() const { return minLod_; }
    float GetMaxLOD() const { return maxLod_; }
    float GetLODBias() const { return lodBias_ / 256.0f; }
    u16 GetPaletteEntryNum() const { return paletteEntryCount_; }
    GXTexFmt GetTexelFormat() const { return static_cast<GXTexFmt>(flags_.textureFormat); }
    bool IsMipMap() const { return flags_.mipmap; }
    GXTexWrapMode GetWrapModeS() const { return static_cast<GXTexWrapMode>(flags_.wrapS); }
    GXTexWrapMode GetWrapModeT() const { return static_cast<GXTexWrapMode>(flags_.wrapT); }
    GXTexFilter GetMinFilter() const { return static_cast<GXTexFilter>(flags_.minFilter); }
    GXTexFilter GetMagFilter() const { return static_cast<GXTexFilter>(flags_.magFilter); }
    bool IsBiasClampEnable() const { return flags_.biasClampEnable; }
    bool IsEdgeLODEnable() const { return flags_.edgeLodEnable; }
    GXAnisotropy GetAnisotropy() const { return static_cast<GXAnisotropy>(flags_.anisotropy); }
    GXTlutFmt GetPaletteFormat() const { return static_cast<GXTlutFmt>(flags_.paletteFormat); }

    void SetImage(void* image) { image_ = image; }
    void SetSize(u16 width, u16 height) {
        width_ = width;
        height_ = height;
    }
    void SetTexelFormat(GXTexFmt format) { flags_.textureFormat = format; }
    void SetPalette(void* palette) { palette_ = palette; }
    void SetPaletteFormat(GXTlutFmt format) { flags_.paletteFormat = format; }
    void SetPaletteEntryNum(u16 count) { paletteEntryCount_ = count; }
    void SetWrapMode(GXTexWrapMode s, GXTexWrapMode t) {
        flags_.wrapS = s;
        flags_.wrapT = t;
    }
    void SetMipMap(bool value) { flags_.mipmap = value; }
    void SetFilter(GXTexFilter min, GXTexFilter mag) {
        flags_.minFilter = min;
        flags_.magFilter = mag;
    }
    void SetLOD(float min, float max) {
        minLod_ = min;
        maxLod_ = max;
    }
    void SetLODBias(float bias) { lodBias_ = static_cast<u16>(bias * 256.0f); }
    void SetEdgeLODEnable(bool value) { flags_.edgeLodEnable = value; }
    void SetBiasClampEnable(bool value) { flags_.biasClampEnable = value; }
    void SetAnisotropy(GXAnisotropy anisotropy) { flags_.anisotropy = anisotropy; }

private:
    void* image_;
    void* palette_;
    u16 width_;
    u16 height_;
    float minLod_;
    float maxLod_;
    u16 lodBias_;
    u16 paletteEntryCount_;
    struct {
        u32 textureFormat : 4;
        u32 mipmap : 1;
        u32 wrapS : 2;
        u32 wrapT : 2;
        u32 minFilter : 3;
        u32 magFilter : 1;
        u32 biasClampEnable : 1;
        u32 edgeLodEnable : 1;
        u32 anisotropy : 2;
        u32 paletteFormat : 2;
    } flags_;
};

// The parts of a material, as they are in the files too

struct TexSRT {
    math::VEC2 translation;
    float rotation;
    math::VEC2 scale;
};

struct TexCoordGen {
    TexCoordGen() {
        reserved = 0;
        Set(GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    }

    void Set(GXTexGenType newType, GXTexGenSrc newSource, u32 newMatrix) {
        type = newType;
        source = newSource;
        matrix = newMatrix;
    }

    GXTexGenType GetTexGenType() const { return static_cast<GXTexGenType>(type); }
    GXTexGenSrc GetTexGenSrc() const { return static_cast<GXTexGenSrc>(source); }
    u32 GetTexMtx() const { return matrix; }

    u8 type;
    u8 source;
    u8 matrix;
    u8 reserved;
};

// Where the color and the alpha of the vertices come from
struct ChanCtrl {
    ChanCtrl() : reserved1(0), reserved2(0) { Set(GX_SRC_VTX, GX_SRC_VTX); }

    void Set(GXColorSrc newColor, GXColorSrc newAlpha) {
        color = newColor;
        alpha = newAlpha;
    }

    GXColorSrc GetColorSrc() const { return static_cast<GXColorSrc>(color); }
    GXColorSrc GetAlphaSrc() const { return static_cast<GXColorSrc>(alpha); }

    u8 color;
    u8 alpha;
    u8 reserved1;
    u8 reserved2;
};

struct TevSwapMode {
    void Set(GXTevColorChan r, GXTevColorChan g, GXTevColorChan b, GXTevColorChan a) {
        bits = (r << 0) | (g << 2) | (b << 4) | (a << 6);
    }

    GXTevColorChan GetR() const { return static_cast<GXTevColorChan>((bits >> 0) & 3); }
    GXTevColorChan GetG() const { return static_cast<GXTevColorChan>((bits >> 2) & 3); }
    GXTevColorChan GetB() const { return static_cast<GXTevColorChan>((bits >> 4) & 3); }
    GXTevColorChan GetA() const { return static_cast<GXTevColorChan>((bits >> 6) & 3); }

    u8 bits;
};

struct AlphaCompare {
    AlphaCompare() { Set(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0); }

    void Set(GXCompare compare0, u8 newReference0, GXAlphaOp newOperation, GXCompare compare1, u8 newReference1) {
        compares = (compare0 & 7) | ((compare1 & 7) << 4);
        operation = newOperation;
        reference0 = newReference0;
        reference1 = newReference1;
    }

    GXCompare GetComp0() const { return static_cast<GXCompare>((compares >> 0) & 0xF); }
    u8 GetRef0() const { return reference0; }
    GXAlphaOp GetOp() const { return static_cast<GXAlphaOp>(operation); }
    GXCompare GetComp1() const { return static_cast<GXCompare>((compares >> 4) & 0xF); }
    u8 GetRef1() const { return reference1; }

    u8 compares;
    u8 operation;
    u8 reference0;
    u8 reference1;
};

struct BlendMode {
    BlendMode() { Set(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_SET); }

    void Set(GXBlendMode newType, GXBlendFactor newSource, GXBlendFactor newTarget, GXLogicOp newOperation) {
        type = newType;
        source = newSource;
        target = newTarget;
        operation = newOperation;
    }

    GXBlendMode GetType() const { return static_cast<GXBlendMode>(type); }
    GXBlendFactor GetSrcFactor() const { return static_cast<GXBlendFactor>(source); }
    GXBlendFactor GetDstFactor() const { return static_cast<GXBlendFactor>(target); }
    GXLogicOp GetOp() const { return static_cast<GXLogicOp>(operation); }

    u8 type;
    u8 source;
    u8 target;
    u8 operation;
};

struct IndirectStage {
    IndirectStage() { Set(GX_TEXCOORD0, GX_TEXMAP0, GX_ITS_1, GX_ITS_1); }

    void Set(GXTexCoordID newTexCoord, GXTexMapID newTexMap, GXIndTexScale newScaleS, GXIndTexScale newScaleT) {
        texCoord = newTexCoord;
        texMap = newTexMap;
        scaleS = newScaleS;
        scaleT = newScaleT;
    }

    GXTexCoordID GetTexCoordGen() const { return static_cast<GXTexCoordID>(texCoord); }
    GXTexMapID GetTexMap() const { return static_cast<GXTexMapID>(texMap); }
    GXIndTexScale GetScaleS() const { return static_cast<GXIndTexScale>(scaleS); }
    GXIndTexScale GetScaleT() const { return static_cast<GXIndTexScale>(scaleT); }

    u8 texCoord;
    u8 texMap;
    u8 scaleS;
    u8 scaleT;
};

// The operation of a stage with the colors, or with the alphas
struct TevStageInOp {
    void SetIn(u8 a, u8 b, u8 c, u8 d) {
        ab = (a & 0xF) | ((b & 0xF) << 4);
        cd = (c & 0xF) | ((d & 0xF) << 4);
    }
    void SetOp(u8 operation, u8 bias, u8 scale, bool isClamped, u8 result, u8 constant) {
        operationBits = (operation & 0xF) | ((bias & 3) << 4) | ((scale & 3) << 6);
        resultBits = (isClamped & 1) | ((result & 3) << 1) | ((constant & 0x1F) << 3);
    }

    u8 GetA() const { return (ab >> 0) & 0xF; }
    u8 GetB() const { return (ab >> 4) & 0xF; }
    u8 GetC() const { return (cd >> 0) & 0xF; }
    u8 GetD() const { return (cd >> 4) & 0xF; }
    u8 GetOp() const { return (operationBits >> 0) & 0xF; }
    u8 GetBias() const { return (operationBits >> 4) & 3; }
    u8 GetScale() const { return (operationBits >> 6) & 3; }
    bool IsClamp() const { return (resultBits >> 0) & 1; }
    u8 GetOutReg() const { return (resultBits >> 1) & 3; }
    u8 GetKSel() const { return (resultBits >> 3) & 0x1F; }

    u8 ab;
    u8 cd;
    u8 operationBits;
    u8 resultBits;
};

struct TevStage {
    TevStage() {
        SetOrder(GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0, GX_TEV_SWAP0, GX_TEV_SWAP0);
        SetColorIn(GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
        SetAlphaIn(GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
        SetColorOp(GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, true, GX_TEVPREV, GX_TEV_KCSEL_K0);
        SetAlphaOp(GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, true, GX_TEVPREV, GX_TEV_KASEL_K0_R);
        SetIndirect(GX_INDTEXSTAGE0, GX_ITF_8, GX_ITB_NONE, GX_ITM_OFF, GX_ITW_OFF, GX_ITW_OFF, false, false,
                    GX_ITBA_OFF);
    }

    void SetOrder(GXTexCoordID newTexCoord, GXTexMapID newTexMap, GXChannelID newChannel, GXTevSwapSel rasterSwap,
                  GXTevSwapSel textureSwap) {
        texCoord = newTexCoord;
        channel = newChannel;
        texMap = newTexMap;
        swaps = ((rasterSwap & 3) << 1) | ((textureSwap & 3) << 3);
    }
    void SetColorIn(GXTevColorArg a, GXTevColorArg b, GXTevColorArg c, GXTevColorArg d) { color.SetIn(a, b, c, d); }
    void SetAlphaIn(GXTevAlphaArg a, GXTevAlphaArg b, GXTevAlphaArg c, GXTevAlphaArg d) { alpha.SetIn(a, b, c, d); }
    void SetColorOp(GXTevOp operation, GXTevBias bias, GXTevScale scale, bool isClamped, GXTevRegID result,
                    GXTevKColorSel constant) {
        color.SetOp(operation, bias, scale, isClamped, result, constant);
    }
    void SetAlphaOp(GXTevOp operation, GXTevBias bias, GXTevScale scale, bool isClamped, GXTevRegID result,
                    GXTevKAlphaSel constant) {
        alpha.SetOp(operation, bias, scale, isClamped, result, constant);
    }
    void SetIndirect(GXIndTexStageID stage, GXIndTexFormat format, GXIndTexBiasSel bias, GXIndTexMtxID matrix,
                     GXIndTexWrap wrapS, GXIndTexWrap wrapT, bool addPrevious, bool isLodOriginal,
                     GXIndTexAlphaSel alphaSelection) {
        indirectStage = stage;
        indirectMatrix = (bias & 7) | ((matrix & 0xF) << 4);
        indirectWrap = (wrapS & 7) | ((wrapT & 7) << 3);
        indirectFormat = (format & 3) | (addPrevious << 2) | (isLodOriginal << 3) | ((alphaSelection & 3) << 4);
    }

    GXTexCoordID GetTexCoordGen() const { return static_cast<GXTexCoordID>(texCoord); }
    GXTexMapID GetTexMap() const { return static_cast<GXTexMapID>(texMap | (swaps & 1) << 8); }
    GXChannelID GetColorChan() const { return static_cast<GXChannelID>(channel); }
    GXTevSwapSel GetRasSwapSel() const { return static_cast<GXTevSwapSel>((swaps >> 1) & 3); }
    GXTevSwapSel GetTexSwapSel() const { return static_cast<GXTevSwapSel>((swaps >> 3) & 3); }

    GXTevColorArg GetColorInA() const { return static_cast<GXTevColorArg>(color.GetA()); }
    GXTevColorArg GetColorInB() const { return static_cast<GXTevColorArg>(color.GetB()); }
    GXTevColorArg GetColorInC() const { return static_cast<GXTevColorArg>(color.GetC()); }
    GXTevColorArg GetColorInD() const { return static_cast<GXTevColorArg>(color.GetD()); }
    GXTevOp GetColorOp() const { return static_cast<GXTevOp>(color.GetOp()); }
    GXTevBias GetColorBias() const { return static_cast<GXTevBias>(color.GetBias()); }
    GXTevScale GetColorScale() const { return static_cast<GXTevScale>(color.GetScale()); }
    bool IsColorClamp() const { return color.IsClamp(); }
    GXTevRegID GetColorOutReg() const { return static_cast<GXTevRegID>(color.GetOutReg()); }
    GXTevKColorSel GetKColorSel() const { return static_cast<GXTevKColorSel>(color.GetKSel()); }

    GXTevAlphaArg GetAlphaInA() const { return static_cast<GXTevAlphaArg>(alpha.GetA()); }
    GXTevAlphaArg GetAlphaInB() const { return static_cast<GXTevAlphaArg>(alpha.GetB()); }
    GXTevAlphaArg GetAlphaInC() const { return static_cast<GXTevAlphaArg>(alpha.GetC()); }
    GXTevAlphaArg GetAlphaInD() const { return static_cast<GXTevAlphaArg>(alpha.GetD()); }
    GXTevOp GetAlphaOp() const { return static_cast<GXTevOp>(alpha.GetOp()); }
    GXTevBias GetAlphaBias() const { return static_cast<GXTevBias>(alpha.GetBias()); }
    GXTevScale GetAlphaScale() const { return static_cast<GXTevScale>(alpha.GetScale()); }
    bool IsAlphaClamp() const { return alpha.IsClamp(); }
    GXTevRegID GetAlphaOutReg() const { return static_cast<GXTevRegID>(alpha.GetOutReg()); }
    GXTevKAlphaSel GetKAlphaSel() const { return static_cast<GXTevKAlphaSel>(alpha.GetKSel()); }

    GXIndTexStageID GetIndStage() const { return static_cast<GXIndTexStageID>(indirectStage); }
    GXIndTexFormat GetIndFormat() const { return static_cast<GXIndTexFormat>((indirectFormat >> 0) & 3); }
    GXIndTexBiasSel GetIndBiasSel() const { return static_cast<GXIndTexBiasSel>((indirectMatrix >> 0) & 7); }
    GXIndTexMtxID GetIndMtxSel() const { return static_cast<GXIndTexMtxID>((indirectMatrix >> 3) & 0xF); }
    GXIndTexWrap GetIndWrapS() const { return static_cast<GXIndTexWrap>((indirectWrap >> 0) & 7); }
    GXIndTexWrap GetIndWrapT() const { return static_cast<GXIndTexWrap>((indirectWrap >> 3) & 7); }
    u8 IsIndAddPrev() const { return (indirectFormat >> 2) & 1; }
    u8 IsIndUtcLod() const { return (indirectFormat >> 3) & 1; }
    GXIndTexAlphaSel GetIndAlphaSel() const { return static_cast<GXIndTexAlphaSel>((indirectFormat >> 4) & 3); }

    u8 texCoord;
    u8 channel;
    u8 texMap;
    u8 swaps;
    TevStageInOp color;
    TevStageInOp alpha;
    u8 indirectStage;
    u8 indirectMatrix; // And the bias
    u8 indirectWrap;
    u8 indirectFormat; // And the rest
};

namespace detail {

template <typename T> inline bool TestBit(T bits, int index) {
    return (bits & (1 << index)) != 0;
}

inline bool IsCITexelFormat(GXTexFmt format) {
    return format == GX_TF_C4 || format == GX_TF_C8 || format == GX_TF_C14X2;
}

// How many parts of each type a material has
struct MaterialCounts {
    u32 texMap : 4;
    u32 texSrt : 4;
    u32 texCoordGen : 4;
    u32 indirectSrt : 2;
    u32 indirectStage : 3;
    u32 tevSwap : 1;
    u32 tevStage : 5;
    u32 chanCtrl : 1;
    u32 materialColor : 1;
    u32 alphaCompare : 1;
    u32 blendMode : 1;
};

} // namespace detail

// How a pane mixes its textures and colors. Its parts are one after the other in the same memory.
class Material {
public:
    Material();
    Material(const res::Material* file, const ResBlockSet& blocks);
    virtual ~Material();

    virtual bool SetupGX(bool hasVertexColors, u8 alpha); // True if it uses the colors of the vertices
    virtual void BindAnimation(AnimTransform* animation);
    virtual void UnbindAnimation(AnimTransform* animation);
    virtual void UnbindAllAnimation();
    virtual void Animate();
    virtual AnimationLink* FindAnimationLink(AnimTransform* animation);
    virtual AnimationLink* FindAnimationLink(const AnimResource& resource);
    virtual void SetAnimationEnable(AnimTransform* animation, bool enable);
    virtual void SetAnimationEnable(const AnimResource& resource, bool enable);

    void Init();
    static void InitCounts(detail::MaterialCounts* counts);
    void ReserveGXMem(u8 texMaps, u8 texSrts, u8 texCoordGens, u8 tevStages, bool hasTevSwap, u8 indirectStages,
                      u8 indirectSrts, bool hasChanCtrl, bool hasMaterialColor, bool hasAlphaCompare,
                      bool hasBlendMode);

    const TexMap* GetTexMapAry() const;
    TexMap* GetTexMapAry();
    const TexSRT* GetTexSRTAry() const;
    TexSRT* GetTexSRTAry();
    TexCoordGen* GetTexCoordGenAry();
    ChanCtrl* GetChanCtrlAry();
    ut::Color* GetMatColAry();
    TevSwapMode* GetTevSwapAry();
    AlphaCompare* GetAlphaComparePtr();
    BlendMode* GetBlendModePtr();
    IndirectStage* GetIndirectStageAry();
    TexSRT* GetIndTexSRTAry();
    TevStage* GetTevStageAry();

    const char* GetName() const { return name_; }
    void SetName(const char* name);
    bool IsUserAllocated() const { return isUserAllocated_; }

    u8 GetTextureCap() const { return capacities_.texMap; }
    u8 GetTexSRTCap() const { return capacities_.texSrt; }
    u8 GetTexCoordGenCap() const { return capacities_.texCoordGen; }
    u8 GetIndTexSRTCap() const { return capacities_.indirectSrt; }
    bool IsTevSwapCap() const { return capacities_.tevSwap; }
    bool IsChanCtrlCap() const { return capacities_.chanCtrl; }
    bool IsMatColorCap() const { return capacities_.materialColor; }
    bool IsAlphaCompareCap() const { return capacities_.alphaCompare; }
    bool IsBlendModeCap() const { return capacities_.blendMode; }

    u8 GetTextureNum() const { return counts_.texMap; }
    u8 GetTexCoordGenNum() const { return counts_.texCoordGen; }
    void SetTextureNum(u8 count);
    void SetTexCoordGenNum(u8 count);
    void SetTevStageNum(u8 count);
    void SetIndStageNum(u8 count);

    TexMap* GetTexturePtr(u8 index) { return &GetTexMapAry()[index]; }
    GXColorS10 GetTevColor(u32 index) const { return tevColors_[index]; }
    void SetTevColor(u32 index, const GXColorS10& color) { tevColors_[index] = color; }
    void SetTevKColor(u32 index, const ut::Color& color) { tevKColors_[index] = color; }
    void SetTexture(u32 index, const TexMap& texture) { GetTexMapAry()[index] = texture; }
    void SetTexSRT(u32 index, const TexSRT& srt) { GetTexSRTAry()[index] = srt; }
    void SetTexCoordGen(u32 index, TexCoordGen value) { GetTexCoordGenAry()[index] = value; }
    void SetChanControl(u32 index, const ChanCtrl& control) { GetChanCtrlAry()[index] = control; }
    void SetTevSwapMode(u32 index, const TevSwapMode& mode) { GetTevSwapAry()[index] = mode; }
    void SetAlphaCompare(const AlphaCompare& compare) { *GetAlphaComparePtr() = compare; }
    void SetBlendMode(const BlendMode& mode) { *GetBlendModePtr() = mode; }
    void SetIndirectStage(u32 index, const IndirectStage& stage) { GetIndirectStageAry()[index] = stage; }
    void SetTevStage(u32 index, const TevStage& stage) { GetTevStageAry()[index] = stage; }

    // For the animations: one number of a part
    void SetColorElement(u32 index, s16 value);
    void SetTexSRTElement(u32 index, u32 element, float value) {
        float* numbers = reinterpret_cast<float*>(&GetTexSRTAry()[index]);
        numbers[element] = value;
    }
    void SetIndTexSRTElement(u32 index, u32 element, float value) {
        float* numbers = reinterpret_cast<float*>(&GetIndTexSRTAry()[index]);
        numbers[element] = value;
    }

    AnimationLinkList* GetAnimationList() { return &animations_; }
    void AddAnimationLink(AnimationLink* link);

private:
    AnimationLinkList animations_;
    GXColorS10 tevColors_[3];
    ut::Color tevKColors_[4];
    detail::MaterialCounts capacities_;
    detail::MaterialCounts counts_;
    void* memory_;
    char name_[21];
    bool isUserAllocated_;
};

namespace detail {

Size GetTextureSize(Material* material, u8 texture);

} // namespace detail

} // namespace lyt
} // namespace nw4r

#endif
