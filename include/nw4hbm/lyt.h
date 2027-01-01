#ifndef NW4HBM_LYT_H
#define NW4HBM_LYT_H

#include "nw4hbm/lyt_files.h"
#include "nw4hbm/lyt_material.h"
#include "nw4hbm/math.h"
#include "nw4hbm/ut.h"
#include "revolution/arc.h"
#include "revolution/gx.h"
#include "revolution/mem.h"
#include "types.h"
#include <new>
#include <wchar.h>

namespace nw4hbm {
namespace lyt {

class AnimTransform;
class DrawInfo;
class GroupContainer;
class Material;
class Pane;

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

    ARCHandle* GetArcHandle() { return &handle_; }
    const char* GetResRootDir() const { return rootDirectory_; }

private:
    ut::LinkListNode node_;
    ARCHandle handle_;
    char rootDirectory_[128];
};

// The same for a font
class FontRefLink {
public:
    FontRefLink() : font_(NULL) {}
    ~FontRefLink() {}

    ut::Font* GetFont() const { return font_; }
    const char* GetFontName() const { return name_; }

private:
    ut::LinkListNode node_;
    char name_[128];
    ut::Font* font_;
};

// Looks in one archive
class ArcResourceAccessor : public ResourceAccessor {
public:
    ArcResourceAccessor();
    virtual ~ArcResourceAccessor() {}

    virtual void* GetResource(u32 type, const char* name, u32* size);
    virtual ut::Font* GetFont(const char* name);

    bool Attach(void* archive, const char* rootDirectory);

private:
    ARCHandle handle_;
    void* archive_;
    ut::LinkList<FontRefLink, 0> fonts_;
    char rootDirectory_[128];
};

// Looks in several archives. The caller remains the owner of the links.
class MultiArcResourceAccessor : public ResourceAccessor {
public:
    MultiArcResourceAccessor();
    virtual ~MultiArcResourceAccessor();

    virtual void* GetResource(u32 type, const char* name, u32* size);
    virtual ut::Font* GetFont(const char* name);

    void Attach(ArcResourceLink* archive);

private:
    ut::LinkList<ArcResourceLink, 0> archives_;
    ut::LinkList<FontRefLink, 0> fonts_;
};

// What all the panes need to be drawn
class DrawInfo {
public:
    DrawInfo();
    virtual ~DrawInfo();

    const math::MTX34& GetViewMtx() const { return viewMatrix_; }
    void SetViewMtx(const math::MTX34& matrix) { viewMatrix_ = matrix; }
    void SetViewRect(const ut::Rect& rect) { viewRect_ = rect; }

    // The scale of the panes that keep their shape on wide screens
    const math::VEC2& GetLocationAdjustScale() const { return locationAdjustScale_; }
    void SetLocationAdjustScale(const math::VEC2& scale) { locationAdjustScale_ = scale; }
    bool IsLocationAdjust() const { return flags_.locationAdjust; }
    void SetLocationAdjust(bool value) { flags_.locationAdjust = value; }

    float GetGlobalAlpha() const { return globalAlpha_; }
    void SetGlobalAlpha(float alpha) { globalAlpha_ = alpha; }
    bool IsInfluencedAlpha() const { return flags_.influencedAlpha; }
    void SetInfluencedAlpha(bool value) { flags_.influencedAlpha = value; }
    bool IsMultipleViewMtxOnDraw() const { return flags_.multipleViewMtxOnDraw; }
    bool IsInvisiblePaneCalculateMtx() const { return flags_.invisiblePaneCalculateMtx; }
    bool IsDebugDrawMode() const { return flags_.debugDrawMode; }
    bool IsYAxisUp() const { return viewRect_.bottom - viewRect_.top < 0.0f; }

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
    AnimTransform() : block_(NULL), frame_(0.0f) {}
    virtual ~AnimTransform() {}

    virtual void SetResource(const res::AnimationBlock* block, ResourceAccessor* accessor) = 0;
    virtual void Bind(Pane* pane, bool recursive) = 0;
    virtual void Bind(Material* material) = 0;
    virtual void Animate(u32 index, Pane* pane) = 0;
    virtual void Animate(u32 index, Material* material) = 0;

    u16 GetFrameSize() const;
    float GetFrameMax() const { return static_cast<float>(GetFrameSize()); }

    float GetFrame() const { return frame_; }
    void SetFrame(float frame) { frame_ = frame; }
    const res::AnimationBlock* GetAnimResource() const { return block_; }

protected:
    ut::LinkListNode node_;
    const res::AnimationBlock* block_;
    float frame_;
};

namespace detail {

class PaneBase {
public:
    PaneBase() {}
    virtual ~PaneBase() {}

private:
    ut::LinkListNode node_;
};

// Which point of a pane its position is: 0 to 2 from the left, and from the top
inline u8 GetPositionH(u8 position) {
    return position % 3;
}

inline u8 GetPositionV(u8 position) {
    return position / 3;
}

inline void SetPositionH(u8* position, u8 value) {
    *position = GetPositionV(*position) * 3 + value;
}

inline void SetPositionV(u8* position, u8 value) {
    *position = value * 3 + GetPositionH(*position);
}

// The corners of a pane in the lists of colors and of coordinates
enum Corner {
    CORNER_LEFT_TOP,
    CORNER_RIGHT_TOP,
    CORNER_LEFT_BOTTOM,
    CORNER_RIGHT_BOTTOM,
    CORNER_COUNT,
};

typedef math::VEC2 TexCoord[CORNER_COUNT];

// The coordinates of each texture of a pane
class TexCoordAry {
public:
    TexCoordAry();

    void Free();
    void Reserve(u8 count);
    void SetSize(u8 count); // The new ones show the whole texture
    void Copy(const void* source, u8 count);

    bool IsEmpty() const { return capacity_ == 0; }
    u8 GetSize() const { return size_; }
    TexCoord* GetArray() const { return array_; }

private:
    u8 capacity_;
    u8 size_;
    TexCoord* array_;
};

inline u8 GetVtxColorElement(const ut::Color* colors, u32 index) {
    return reinterpret_cast<const u8*>(&colors[index / 4])[index % 4];
}

inline void SetVtxColorElement(ut::Color* colors, u32 index, u8 value) {
    reinterpret_cast<u8*>(&colors[index / 4])[index % 4] = value;
}

inline s32 GetSignatureInt(const char* signature) {
    return *reinterpret_cast<const s32*>(signature);
}

// A table of offsets to strings
inline const char* GetStrTableStr(const void* table, int index) {
    const u32* offsets = static_cast<const u32*>(table);
    const char* strings = static_cast<const char*>(table);
    return strings + offsets[index];
}

bool TestFileHeader(const res::BinaryFileHeader& header); // And the version
bool TestFileHeader(const res::BinaryFileHeader& header, u32 signature);
bool EqualsResName(const char* a, const char* b);
bool EqualsMaterialName(const char* a, const char* b);

bool IsModulateVertexColor(ut::Color* colors, u8 alpha);
ut::Color MultipleAlpha(ut::Color color, u8 alpha);
void MultipleAlpha(ut::Color* result, const ut::Color* colors, u8 alpha);

void SetVertexFormat(bool hasColors, u8 texCoordCount);
// `colors` can be NULL
void DrawQuad(const math::VEC2& position, const Size& size, u8 texCoordCount, const TexCoord* texCoords,
              const ut::Color* colors);
void DrawQuad(const math::VEC2& position, const Size& size, u8 texCoordCount, const TexCoord* texCoords,
              const ut::Color* colors, u8 alpha);
void DrawLine(const math::VEC2& position, const Size& size, ut::Color color); // The sides of a rectangle

void InitGXTexObjFromTPL(GXTexObj* texture, TPLPalette* file, u32 index);

} // namespace detail

// A rectangle of the layout, which moves its children with it. This class draws nothing.
class Pane : public detail::PaneBase {
public:
    typedef ut::LinkList<Pane, 4> PaneList;

    explicit Pane(const res::Pane* file);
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

    virtual void BindAnimation(AnimTransform* animation, bool recursive);
    virtual void UnbindAnimation(AnimTransform* animation, bool recursive);
    virtual void UnbindAllAnimation(bool recursive);
    virtual void UnbindAnimationSelf(AnimTransform* animation);
    virtual AnimationLink* FindAnimationLink(AnimTransform* animation);
    virtual void SetAnimationEnable(AnimTransform* animation, bool enable, bool recursive);

    virtual Material* GetMaterial() const;
    virtual void LoadMtx(const DrawInfo& info);

    const char* GetName() const { return name_; }
    void SetName(const char* name);
    void SetUserData(const char* data);
    bool IsUserAllocated() const { return isUserAllocated_; }

    Pane* GetParent() const { return parent_; }
    PaneList& GetChildList() { return children_; }
    void AppendChild(Pane* child);

    void AddAnimationLink(AnimationLink* link);

    bool IsVisible() const { return (flags_ & FLAG_VISIBLE) != 0; }
    void SetVisible(bool value) {
        flags_ &= ~FLAG_VISIBLE;
        flags_ |= value ? FLAG_VISIBLE : 0;
    }
    bool IsInfluencedAlpha() const { return (flags_ & FLAG_INFLUENCED_ALPHA) != 0; }
    bool IsLocationAdjust() const { return (flags_ & FLAG_LOCATION_ADJUST) != 0; }

    const math::VEC3& GetTranslate() const { return translation_; }
    void SetTranslate(const math::VEC3& translation) { translation_ = translation; }
    void SetTranslate(const math::VEC2& translation) {
        SetTranslate(math::VEC3(translation.x, translation.y, 0.0f));
    }
    void SetRotate(const math::VEC3& rotation) { rotation_ = rotation; }
    // The values that the animations change: the position, the rotation, the scale and the size
    void SetSRTElement(u32 index, float value) { reinterpret_cast<float*>(&translation_)[index] = value; }
    ut::Rect GetPaneRect(const DrawInfo& info) const;
    math::VEC2 GetVtxPos() const; // The left top corner, from the position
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
    enum {
        ANIMATE_ONLY_VISIBLE = 1 << 0, // An option of Animate
        ELEMENT_ALPHA = 16,            // For the animations, after the colors of the 4 corners
    };

    enum Flags {
        FLAG_VISIBLE = 1 << 0,
        FLAG_INFLUENCED_ALPHA = 1 << 1,
        FLAG_LOCATION_ADJUST = 1 << 2,
    };

    void Init();
    void InsertChild(PaneList::Iterator next, Pane* child);
    void CalculateMtxChild(const DrawInfo& info);

    Pane* parent_;
    PaneList children_;
    AnimationLinkList animations_;
    Material* material_;
    math::VEC3 translation_;
    math::VEC3 rotation_;
    math::VEC2 scale_;
    Size size_;
    math::MTX34 matrix_;
    math::MTX34 globalMatrix_;
    char name_[16]; // Without a '\0' when all the letters are in use
    char userData_[8];
    u8 basePosition_;
    u8 alpha_;
    u8 globalAlpha_; // With the alpha of the parents
    u8 flags_;
    bool isUserAllocated_;
};

// A pane with a text
class TextBox : public Pane {
public:
    TextBox(const res::TextBox* file, const ResBlockSet& blocks);
    virtual ~TextBox();

    virtual const ut::detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const { return &typeInfo; }

    virtual void DrawSelf(const DrawInfo& info);
    virtual ut::Color GetVtxColor(u32 index) const;
    virtual void SetVtxColor(u32 index, ut::Color color);
    virtual u8 GetVtxColorElement(u32 index) const;
    virtual void SetVtxColorElement(u32 index, u8 value);

    virtual void AllocStringBuffer(u16 length);
    virtual void FreeStringBuffer();
    virtual u16 SetString(const wchar_t* text, u16 position);
    virtual u16 SetString(const wchar_t* text, u16 position, u16 length);

    void Init(u16 length);

    u16 GetStringBufferLength() const;

    ut::Color GetTextColor(u32 end) const { return textColors_[end]; }
    void SetTextColor(u32 end, ut::Color color);
    void SetFont(const ut::Font* font);
    void SetTagProcessor(ut::TagProcessorBase<wchar_t>* processor) { tagProcessor_ = processor; }
    const Size& GetFontSize() const { return fontSize_; }
    void SetFontSize(const Size& size) { fontSize_ = size; }
    u8 GetTextPositionH() const { return detail::GetPositionH(textPosition_); }
    u8 GetTextPositionV() const { return detail::GetPositionV(textPosition_); }
    void SetTextPositionH(u8 value) { detail::SetPositionH(&textPosition_, value); }
    void SetTextPositionV(u8 value) { detail::SetPositionV(&textPosition_, value); }
    float GetTextMagH() const;
    float GetTextMagV() const;

    static ut::detail::RuntimeTypeInfo typeInfo;

private:
    ut::Rect GetTextDrawRect(ut::TextWriterBase<wchar_t>* writer) const;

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
    struct {
        u8 isFontOwned : 1;
    } bits_;
};

// A pane with a texture
class Picture : public Pane {
public:
    Picture(const res::Picture* file, const ResBlockSet& blocks);
    virtual ~Picture();

    virtual const ut::detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const { return &typeInfo; }

    virtual void DrawSelf(const DrawInfo& info);
    virtual ut::Color GetVtxColor(u32 index) const;
    virtual void SetVtxColor(u32 index, ut::Color color);
    virtual u8 GetVtxColorElement(u32 index) const;
    virtual void SetVtxColorElement(u32 index, u8 value);
    virtual void Append(TPLPalette* file);
    virtual void Append(const GXTexObj& texture);

    static ut::detail::RuntimeTypeInfo typeInfo;

private:
    void Init(u8 textureCount);
    void ReserveTexCoord(u8 count);
    void SetTexCoordNum(u8 count);

    ut::Color vertexColors_[detail::CORNER_COUNT];
    detail::TexCoordAry texCoords_;
};

// An empty pane, which marks an area
class Bounding : public Pane {
public:
    Bounding(const res::Bounding* file, const ResBlockSet& blocks);
    virtual ~Bounding();

    virtual const ut::detail::RuntimeTypeInfo* GetRuntimeTypeInfo() const { return &typeInfo; }

    virtual void DrawSelf(const DrawInfo& info);

    static ut::detail::RuntimeTypeInfo typeInfo;
};

// The panes of a layout file (.brlyt)
class Layout {
public:
    Layout();
    virtual ~Layout();

    virtual bool Build(const void* file, ResourceAccessor* accessor);
    virtual AnimTransform* CreateAnimTransform(const void* file, ResourceAccessor* accessor);
    virtual void BindAnimation(AnimTransform* animation);
    virtual void UnbindAnimation(AnimTransform* animation);
    virtual void UnbindAllAnimation();
    virtual void SetAnimationEnable(AnimTransform* animation, bool enable);
    virtual void CalculateMtx(const DrawInfo& info);
    virtual void Draw(const DrawInfo& info);
    virtual void Animate(u32 option);
    virtual void SetTagProcessor(ut::TagProcessorBase<wchar_t>* processor);

    ut::Rect GetLayoutRect() const;
    Pane* GetRootPane() const { return rootPane_; }
    GroupContainer* GetGroupContainer() const { return groups_; }

    // All the objects of the library use this memory
    static MEMAllocator* GetAllocator() { return sAllocator; }
    static void SetAllocator(MEMAllocator* allocator) { sAllocator = allocator; }
    static void* AllocMemory(u32 size) { return MEMAllocFromAllocator(sAllocator, size); }
    static void FreeMemory(void* memory) { MEMFreeToAllocator(sAllocator, memory); }

private:
    enum Origin {
        ORIGIN_LEFT_TOP,
        ORIGIN_CENTER,
    };

    static Pane* BuildPaneObj(s32 kind, const void* block, const ResBlockSet& blocks);

    ut::LinkList<AnimTransform, 4> animations_;
    Pane* rootPane_;
    GroupContainer* groups_;
    Size size_;
    u8 originType_;

    static MEMAllocator* sAllocator;
};

} // namespace lyt
} // namespace nw4hbm

#endif
