#ifndef NW4R_LYT_H
#define NW4R_LYT_H

#include "nw4r/math.h"
#include "nw4r/ut.h"
#include "revolution/arc.h"
#include "revolution/gx.h"
#include "types.h"
#include <wchar.h>

// An image file (.tpl)
struct TPLPalette;

namespace nw4r {
namespace lyt {

class AnimationLink;
class AnimResource;
class AnimTransform;
class DrawInfo;
class GroupContainer;
class Material;
class Pane;

struct Size {
    Size() {}
    Size(float width, float height) : width(width), height(height) {}

    float width;
    float height;
};

// The parts of the files
namespace res {

struct AnimationBlock;
struct ExtUserDataList;

// A value that the designer of the layout wrote in a pane
struct ExtUserData {
    enum Type {
        TYPE_STRING,
        TYPE_INT,
        TYPE_FLOAT,
    };

    u32 nameOffset;
    u32 dataOffset;
    u16 count;
    u8 type;
    u8 padding;

    Type GetType() const { return static_cast<Type>(type); }
    const s32* GetIntArray() const {
        return reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(this) + dataOffset);
    }
};

} // namespace res

// Finds the images, animations and fonts of a layout by their names
class ResourceAccessor {
public:
    ResourceAccessor();
    virtual ~ResourceAccessor();

    // `type` has 4 letters: 'blyt' for a layout, 'anim' for an animation and 'timg' for an image
    virtual void* GetResource(u32 type, const char* name, u32* size) = 0;
    virtual ut::Font* GetFont(const char* name);
};

// An archive file that is in the list of a MultiArcResourceAccessor
class ArcResourceLink {
public:
    ArcResourceLink() {}
    ~ArcResourceLink() {}

    bool Set(void* archive, const char* rootDirectory);

private:
    ut::LinkListNode node_;
    ARCHandle handle_;
    char rootDirectory_[128];
};

// The same for a font
class FontRefLink {
public:
    FontRefLink();
    ~FontRefLink() {}

    void Set(const char* name, ut::Font* font);

private:
    ut::LinkListNode node_;
    char name_[128];
    ut::Font* font_;
};

// Looks in several archives. The caller remains the owner of the links.
class MultiArcResourceAccessor : public ResourceAccessor {
public:
    MultiArcResourceAccessor();
    virtual ~MultiArcResourceAccessor();

    virtual void* GetResource(u32 type, const char* name, u32* size);
    virtual ut::Font* GetFont(const char* name);

    void Attach(ArcResourceLink* archive);
    void RegistFont(FontRefLink* font);
    void UnregistFont(FontRefLink* font);

private:
    u32 archives_[3]; // A ut::LinkList<ArcResourceLink, 0>
    u32 fonts_[3];    // A ut::LinkList<FontRefLink, 0>
};

// What all the panes need to be drawn
class DrawInfo {
public:
    DrawInfo();
    virtual ~DrawInfo();

    void SetViewMtx(const math::MTX34& matrix) { viewMatrix_ = matrix; }
    void SetViewRect(const ut::Rect& rect) { viewRect_ = rect; }

    // The scale of the panes that keep their shape on wide screens
    const math::VEC2& GetLocationAdjustScale() const { return locationAdjustScale_; }
    void SetLocationAdjustScale(const math::VEC2& scale) { locationAdjustScale_ = scale; }
    void SetLocationAdjust(bool value) { flags_.locationAdjust = value; }

    float GetGlobalAlpha() const { return globalAlpha_; }
    void SetGlobalAlpha(float alpha) { globalAlpha_ = alpha; }
    bool IsInfluencedAlpha() const { return flags_.influencedAlpha; }
    void SetInfluencedAlpha(bool value) { flags_.influencedAlpha = value; }

private:
    math::MTX34 viewMatrix_;
    ut::Rect viewRect_;
    math::VEC2 locationAdjustScale_;
    float globalAlpha_;
    struct {
        u8 multipleViewMtxOnDraw : 1;
        u8 influencedAlpha : 1; // The panes use the global alpha
        u8 locationAdjust : 1;
        u8 invisiblePaneCalculateMtx : 1;
        u8 debugDrawMode : 1;
    } flags_;
};

// An animation of a layout
class AnimTransform {
public:
    AnimTransform();
    virtual ~AnimTransform() = 0;

    virtual void SetResource(const res::AnimationBlock* block, ResourceAccessor* accessor) = 0;
    virtual void SetResource(const res::AnimationBlock* block, ResourceAccessor* accessor, u16 linkCount) = 0;
    virtual void Bind(Pane* pane, bool recursive, bool disable) = 0;
    virtual void Bind(Material* material, bool disable) = 0;
    virtual void Animate(u32 index, Pane* pane) = 0;
    virtual void Animate(u32 index, Material* material) = 0;

    u16 GetFrameSize() const;
    bool IsLoopData() const;

    float GetFrame() const { return frame_; }
    void SetFrame(float frame) { frame_ = frame; }

protected:
    ut::LinkListNode node_;
    const res::AnimationBlock* block_;
    float frame_;
};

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
    void Set(const GXTexObj& texture); // Without the palette

    void SetImage(void* image) { image_ = image; }
    void SetSize(u16 width, u16 height) {
        width_ = width;
        height_ = height;
    }
    void SetTexelFormat(GXTexFmt format) { flags_.textureFormat = format; }
    void SetPalette(void* palette) { palette_ = palette; }
    void SetPaletteFormat(GXTlutFmt format) { flags_.paletteFormat = format; }
    void SetPaletteEntryNum(u16 count) { paletteEntryCount_ = count; }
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

// How a pane mixes its textures and colors
class Material {
public:
    virtual ~Material();

    const TexMap* GetTexMapAry() const;
    TexMap* GetTexMapAry();
    TexMap* GetTexturePtr(u8 index) { return &GetTexMapAry()[index]; }
    u8 GetTexCoordGenNum() const { return counts_.texCoordGen; }

private:
    struct Counts {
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

    u32 animations_[3]; // A ut::LinkList<AnimationLink, 0>
    GXColorS10 tevColors_[3];
    GXColor tevKColors_[4];
    Counts capacities_;
    Counts counts_;
    void* memory_;
    char name_[21];
    bool isUserAllocated_;
};

namespace detail {

class PaneBase {
public:
    PaneBase();
    virtual ~PaneBase();

private:
    ut::LinkListNode node_;
};

// Which point of a pane its position is: 0 to 2 from the left, and from the top
inline u8 GetPositionH(u8 basePosition) {
    return basePosition % 3;
}

inline u8 GetPositionV(u8 basePosition) {
    return basePosition / 3;
}

} // namespace detail

// A rectangle of the layout, which moves its children with it. This class draws nothing.
class Pane : detail::PaneBase {
public:
    typedef ut::LinkList<Pane, 4> PaneList;

    virtual ~Pane();

    virtual const ut::detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const { return &typeInfo; }

    virtual void CalculateMtx(const DrawInfo& info);
    virtual void Draw(const DrawInfo& info);
    virtual void DrawSelf(const DrawInfo& info);
    virtual void Animate(u32 option);
    virtual void AnimateSelf(u32 option);

    virtual ut::Color GetVtxColor(u32 index) const;
    virtual void SetVtxColor(u32 index, ut::Color color);
    virtual u8 GetColorElement(u32 index) const;
    virtual void SetColorElement(u32 index, u8 value);
    virtual u8 GetVtxColorElement(u32 index) const;
    virtual void SetVtxColorElement(u32 index, u8 value);

    virtual Pane* FindPaneByName(const char* name, bool recursive);
    virtual Material* FindMaterialByName(const char* name, bool recursive);

    virtual void BindAnimation(AnimTransform* animation, bool recursive, bool disable);
    virtual void UnbindAnimation(AnimTransform* animation, bool recursive);
    virtual void UnbindAllAnimation(bool recursive);
    virtual void UnbindAnimationSelf(AnimTransform* animation);
    virtual AnimationLink* FindAnimationLinkSelf(AnimTransform* animation);
    virtual AnimationLink* FindAnimationLinkSelf(const AnimResource& resource);
    virtual void SetAnimationEnable(AnimTransform* animation, bool enable, bool recursive);
    virtual void SetAnimationEnable(const AnimResource& resource, bool enable, bool recursive);

    virtual u8 GetMaterialNum() const;
    virtual Material* GetMaterial() const;
    virtual Material* GetMaterial(u32 index) const;

    virtual void SetExtUserDataList(const res::ExtUserDataList* list);
    virtual void LoadMtx(const DrawInfo& info);

    const res::ExtUserData* FindExtUserDataByName(const char* name);

    Pane* GetParent() const { return parent_; }
    PaneList& GetChildList() { return children_; }

    bool IsVisible() const { return (flags_ & FLAG_VISIBLE) != 0; }
    void SetVisible(bool value) {
        flags_ &= ~FLAG_VISIBLE;
        flags_ |= value ? FLAG_VISIBLE : 0;
    }

    const math::VEC3& GetTranslate() const { return translation_; }
    void SetTranslate(const math::VEC3& translation) { translation_ = translation; }
    void SetTranslate(const math::VEC2& translation) {
        SetTranslate(math::VEC3(translation.x, translation.y, 0.0f));
    }
    // The values that the animations change: the position, the rotation, the scale and the size
    void SetSRTElement(u32 index, float value) { reinterpret_cast<float*>(&translation_)[index] = value; }
    ut::Rect GetPaneRect() const; // From the center of the pane
    const math::VEC2& GetScale() const { return scale_; }
    void SetScale(const math::VEC2& scale) { scale_ = scale; }
    const Size& GetSize() const { return size_; }
    void SetSize(const Size& size) { size_ = size; }

    // The point of the pane that its position tells. From 0 (left or top) to 2.
    u8 GetBasePositionH() const { return detail::GetPositionH(basePosition_); }
    u8 GetBasePositionV() const { return detail::GetPositionV(basePosition_); }

    const math::MTX34& GetGlobalMtx() const { return globalMatrix_; }
    void SetGlobalMtx(const math::MTX34& matrix) { globalMatrix_ = matrix; }

    u8 GetAlpha() const { return alpha_; }
    void SetAlpha(u8 alpha) { alpha_ = alpha; }
    u8 GetGlobalAlpha() const { return globalAlpha_; }
    void SetGlobalAlpha(u8 alpha) { globalAlpha_ = alpha; }

    static ut::detail::RuntimeTypeInfo typeInfo;

protected:
    enum Flags {
        FLAG_VISIBLE = 1 << 0,
        FLAG_INFLUENCED_ALPHA = 1 << 1,
        FLAG_LOCATION_ADJUST = 1 << 2,
    };

    Pane* parent_;
    PaneList children_;
    u32 animations_[3]; // A ut::LinkList<AnimationLink, 0>
    Material* material_;
    math::VEC3 translation_;
    math::VEC3 rotation_;
    math::VEC2 scale_;
    Size size_;
    math::MTX34 matrix_;
    math::MTX34 globalMatrix_;
    const res::ExtUserDataList* userDataList_;
    u8 alpha_;
    u8 globalAlpha_; // With the alpha of the parents
    u8 basePosition_;
    u8 flags_;
    char name_[17];
    char userData_[9];
    bool isUserAllocated_;
};

// A pane with a text. Incomplete: without the members of the end.
class TextBox : public Pane {
public:
    virtual ~TextBox();

    virtual const ut::detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const { return &typeInfo; }

    virtual void DrawSelf(const DrawInfo& info);
    virtual ut::Color GetVtxColor(u32 index) const;
    virtual void SetVtxColor(u32 index, ut::Color color);
    virtual u8 GetVtxColorElement(u32 index) const;
    virtual void SetVtxColorElement(u32 index, u8 value);
    virtual void SetExtUserDataList(const res::ExtUserDataList* list);
    virtual void LoadMtx(const DrawInfo& info);

    ut::Rect GetTextDrawRect() const; // What the text uses, without the empty part of the pane

    virtual void AllocStringBuffer(u16 length);
    virtual void FreeStringBuffer();
    virtual u16 SetString(const wchar_t* text, u16 position);
    virtual u16 SetString(const wchar_t* text, u16 position, u16 length);

    const wchar_t* GetText() const { return text_; }

    ut::Color GetTextColor(u32 end) const { return textColors_[end]; }
    void SetTextColor(u32 end, ut::Color color) { textColors_[end] = color; }
    const ut::Font* GetFont() const;
    float GetCharSpace() const { return charSpace_; }
    void SetTagProcessor(ut::TagProcessorBase<wchar_t>* processor) {
        tagProcessor_ = processor;
        changes_ |= CHANGE_TAG_PROCESSOR;
    }
    const Size& GetFontSize() const { return fontSize_; }
    void SetFontSize(const Size& size) {
        fontSize_ = size;
        changes_ |= CHANGE_DRAW_RECT;
    }

    static ut::detail::RuntimeTypeInfo typeInfo;

private:
    enum Changes {
        CHANGE_DRAW_RECT = 1 << 0,
        CHANGE_TAG_PROCESSOR = 1 << 3,
    };

    wchar_t* text_;
    ut::Color textColors_[2]; // At the top and at the bottom
    const ut::Font* font_;
    Size fontSize_;
    float lineSpace_;
    float charSpace_;
    ut::TagProcessorBase<wchar_t>* tagProcessor_;
    u16 bufferSize_;
    u16 length_;
    u8 textPosition_;
    u8 flags_;
    mutable u32 changes_; // What to calculate again
};

// A pane with a texture. Incomplete: without the members of the end.
class Picture : public Pane {
public:
    virtual ~Picture();

    virtual const ut::detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const { return &typeInfo; }

    virtual void DrawSelf(const DrawInfo& info);
    virtual ut::Color GetVtxColor(u32 index) const;
    virtual void SetVtxColor(u32 index, ut::Color color);
    virtual u8 GetVtxColorElement(u32 index) const;
    virtual void SetVtxColorElement(u32 index, u8 value);
    virtual void Append(const TexMap& texture);

    static ut::detail::RuntimeTypeInfo typeInfo;

private:
    ut::Color vertexColors_[4];
};

// The panes of a layout file (.brlyt)
class Layout {
public:
    Layout();
    virtual ~Layout();

    virtual bool Build(const void* file, ResourceAccessor* accessor);
    virtual AnimTransform* CreateAnimTransform();
    virtual AnimTransform* CreateAnimTransform(const void* file, ResourceAccessor* accessor);
    virtual AnimTransform* CreateAnimTransform(const AnimResource& resource, ResourceAccessor* accessor);
    virtual void BindAnimation(AnimTransform* animation);
    virtual void UnbindAnimation(AnimTransform* animation);
    virtual void UnbindAllAnimation();
    virtual bool BindAnimationAuto(const AnimResource& resource, ResourceAccessor* accessor);
    virtual void SetAnimationEnable(AnimTransform* animation, bool enable);
    virtual void CalculateMtx(const DrawInfo& info);
    virtual void Draw(const DrawInfo& info);
    virtual void Animate(u32 option);

    ut::Rect GetLayoutRect() const;
    Pane* GetRootPane() const { return rootPane_; }

private:
    u32 animations_[3]; // A ut::LinkList<AnimTransform, 4>
    Pane* rootPane_;
    GroupContainer* groups_;
    Size size_;
};

} // namespace lyt
} // namespace nw4r

#endif
