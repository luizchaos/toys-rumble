#ifndef NW4R_LYT_H
#define NW4R_LYT_H

#include "nw4r/lyt_files.h"
#include "nw4r/lyt_material.h"
#include "nw4r/math.h"
#include "nw4r/ut.h"
#include "revolution/arc.h"
#include "revolution/gd.h"
#include "revolution/gx.h"
#include "revolution/mem.h"
#include "types.h"
#include <new>
#include <wchar.h>

namespace nw4r {
namespace lyt {

class AnimResource;
class AnimTransform;
class DrawInfo;
class GroupContainer;
class Layout;
class Material;
class Pane;

void LytInit();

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
    FontRefLink();
    ~FontRefLink() {}

    void Set(const char* name, ut::Font* font);

    ut::Font* GetFont() const { return font_; }
    const char* GetFontName() const { return name_; }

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
    const res::AnimationBlock* GetAnimResource() const { return block_; }

protected:
    ut::LinkListNode node_;
    const res::AnimationBlock* block_;
    float frame_;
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

inline bool IsSupportedMinorVersion(u32 version) {
    return version >= 8 && version <= 10;
}

inline bool TestFileVersion(const res::BinaryFileHeader& header) {
    u32 major = (header.version >> 8) & 0xFF;
    u32 minor = header.version & 0xFF;
    return major == 0 && IsSupportedMinorVersion(minor);
}

bool TestFileHeader(const res::BinaryFileHeader& header);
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

} // namespace detail

// A rectangle of the layout, which moves its children with it. This class draws nothing.
class Pane : detail::PaneBase {
public:
    typedef ut::LinkList<Pane, 4> PaneList;

    Pane();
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

    const res::ExtUserData* GetExtUserData() const;
    const res::ExtUserData* FindExtUserDataByName(const char* name);

    const char* GetName() const { return name_; }
    void SetName(const char* name);
    void SetUserData(const char* data);
    bool IsUserAllocated() const { return isUserAllocated_; }

    Pane* GetParent() const { return parent_; }
    PaneList& GetChildList() { return children_; }
    void AppendChild(Pane* child);
    void PrependChild(Pane* child);
    void RemoveChild(Pane* child);

    void AddAnimationLink(AnimationLink* link);

    bool IsVisible() const { return (flags_ & FLAG_VISIBLE) != 0; }
    void SetVisible(bool value) {
        flags_ &= ~FLAG_VISIBLE;
        flags_ |= value ? FLAG_VISIBLE : 0;
    }
    bool IsInfluencedAlpha() const { return (flags_ & FLAG_INFLUENCED_ALPHA) != 0; }
    bool IsLocationAdjust() const { return (flags_ & FLAG_LOCATION_ADJUST) != 0; }
    bool IsVisibleForDraw() const {
        bool isVisible = IsVisible();
        if (scale_.x == 0.0f || scale_.y == 0.0f) {
            isVisible = false;
        }
        if (alpha_ == 0 && IsInfluencedAlpha()) {
            isVisible = false;
        }
        return isVisible;
    }

    const math::VEC3& GetTranslate() const { return translation_; }
    void SetTranslate(const math::VEC3& translation) { translation_ = translation; }
    void SetTranslate(const math::VEC2& translation) {
        SetTranslate(math::VEC3(translation.x, translation.y, 0.0f));
    }
    // The values that the animations change: the position, the rotation, the scale and the size
    void SetSRTElement(u32 index, float value) { reinterpret_cast<float*>(&translation_)[index] = value; }
    ut::Rect GetPaneRect() const;    // From the center of the pane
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
    const res::ExtUserDataList* userDataList_;
    u8 alpha_;
    u8 globalAlpha_; // With the alpha of the parents
    u8 basePosition_;
    u8 flags_;
    char name_[17];
    char userData_[9];
    bool isUserAllocated_;
    u8 padding_;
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
    virtual void SetExtUserDataList(const res::ExtUserDataList* list);
    virtual void LoadMtx(const DrawInfo& info);

    ut::Rect GetTextDrawRect() const; // What the text uses, without the empty part of the pane

    virtual void AllocStringBuffer(u16 length);
    virtual void FreeStringBuffer();
    virtual u16 SetString(const wchar_t* text, u16 position);
    virtual u16 SetString(const wchar_t* text, u16 position, u16 length);

    void Init(u16 length);

    const wchar_t* GetText() const { return text_; }
    u16 GetStringBufferLength() const {
        if (bufferSize_ == 0) {
            return 0;
        }
        return bufferSize_ / sizeof(wchar_t) - 1;
    }

    ut::Color GetTextColor(u32 end) const { return textColors_[end]; }
    void SetTextColor(u32 end, ut::Color color) { textColors_[end] = color; }
    const ut::Font* GetFont() const;
    void SetFont(const ut::Font* font);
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
    u8 GetTextPositionH() const { return detail::GetPositionH(textPosition_); }
    u8 GetTextPositionV() const { return detail::GetPositionV(textPosition_); }
    void SetTextPositionH(u8 value) { detail::SetPositionH(&textPosition_, value); }
    void SetTextPositionV(u8 value) { detail::SetPositionV(&textPosition_, value); }
    float GetTextMagH() const;
    float GetTextMagV() const;
    float GetTextAlignMag() const;

    static ut::detail::RuntimeTypeInfo typeInfo;

private:
    enum Changes {
        CHANGE_DRAW_RECT = 1 << 0,
        CHANGE_TAG_PROCESSOR = 1 << 3,
        CHANGE_ALL = 1 << 4,
        CHANGE_TEXT = 1 << 5,
        CHANGE_FONT = 1 << 6,
        CHANGE_PANE_SIZE = 1 << 7,
    };

    enum {
        DISPLAY_LIST_SIZE = 0x2000,
        MAX_DISPLAY_LIST_LENGTH = 61, // The longer texts do not fit, so they are drawn again each time
    };

    ut::Rect GetTextDrawRect(ut::TextWriterBase<wchar_t>* writer) const;
    u16 SetStringImpl(const wchar_t* text, u16 position, u32 length);
    void UpdateBorderFromExtUserData();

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
        u8 alignment : 2;
        u8 hasBorder : 1;
    } bits_;
    mutable u32 changes_; // What to calculate again
    mutable ut::Rect drawRect_;
    mutable Size drawRectPaneSize_; // The size of the pane when it calculated `drawRect_`
    ut::Color borderColors_[2];
    float borderWidth_;
    GDLObj displayList_;
    void* displayListBuffer_;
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
    virtual void Append(const TexMap& texture);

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
    virtual void SetTagProcessor(ut::TagProcessorBase<wchar_t>* processor);

    ut::Rect GetLayoutRect() const;
    Pane* GetRootPane() const { return rootPane_; }

    // All the objects of the library use this memory
    static void SetAllocator(MEMAllocator* allocator) { sAllocator = allocator; }
    static void* AllocMemory(u32 size) { return MEMAllocFromAllocator(sAllocator, size); }
    static void FreeMemory(void* memory) { MEMFreeToAllocator(sAllocator, memory); }

    template <typename T> static T* NewObject() {
        void* memory = AllocMemory(sizeof(T));
        return memory != NULL ? new (memory) T() : NULL;
    }
    template <typename T, typename A> static T* NewObject(A a) {
        void* memory = AllocMemory(sizeof(T));
        return memory != NULL ? new (memory) T(a) : NULL;
    }
    template <typename T, typename A, typename B> static T* NewObject(A a, B b) {
        void* memory = AllocMemory(sizeof(T));
        return memory != NULL ? new (memory) T(a, b) : NULL;
    }
    template <typename T> static T* NewArray(size_t count) {
        void* memory = AllocMemory(count * sizeof(T));
        if (memory == NULL) {
            return NULL;
        }
        T* const array = static_cast<T*>(memory);
        for (size_t i = 0; i < count; i++) {
            new (&array[i]) T();
        }
        return array;
    }

    template <typename T> static void DeleteObject(T* object) {
        if (object != NULL) {
            object->~T();
            FreeMemory(object);
        }
    }
    template <typename T> static void DeleteArray(T* array, size_t count) {
        if (array != NULL) {
            for (size_t i = 0; i < count; i++) {
                array[i].~T();
            }
            FreeMemory(array);
        }
    }
    // For the types without a destructor
    template <typename T> static void DeletePrimitives(T* array) {
        if (array != NULL) {
            FreeMemory(array);
        }
    }

private:
    static Pane* BuildPaneObj(s32 kind, const void* block, const ResBlockSet& blocks);

    ut::LinkList<AnimTransform, 4> animations_;
    Pane* rootPane_;
    GroupContainer* groups_;
    Size size_;

    static MEMAllocator* sAllocator;
};

} // namespace lyt
} // namespace nw4r

#endif
