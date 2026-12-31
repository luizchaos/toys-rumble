#ifndef NW4R_UT_H
#define NW4R_UT_H

#include "revolution/gx.h"
#include "revolution/os/OSFont.h"
#include <stddef.h>

namespace nw4r {
namespace ut {

// Unlike std::max, receives copies
template <typename T> inline T Max(T a, T b) {
    return a < b ? b : a;
}

template <typename T> inline T Clamp(T value, T low, T high) {
    return value > high ? high : (value < low ? low : value);
}

// `alignment` is a power of 2
template <typename T> inline T RoundUp(T value, unsigned int alignment) {
    return (alignment + value - 1) & ~(alignment - 1);
}

struct Color : GXColor {
    Color() { *this = 0xFFFFFFFF; }
    Color(u32 rgba) { *this = rgba; }
    Color(int red, int green, int blue, int alpha) {
        r = red;
        g = green;
        b = blue;
        a = alpha;
    }
    Color(const GXColor& color) { *this = color; }
    ~Color() {}

    // As a single number, which is faster to copy than the four channels
    Color& operator=(u32 rgba) {
        *reinterpret_cast<u32*>(this) = rgba;
        return *this;
    }
    Color& operator=(const GXColor& color) { return *this = *reinterpret_cast<const u32*>(&color); }
    operator u32() const { return *reinterpret_cast<const u32*>(this); }
};

struct Rect {
    float left;
    float top;
    float right;
    float bottom;

    Rect() : left(0.0f), top(0.0f), right(0.0f), bottom(0.0f) {}
    Rect(float left, float top, float right, float bottom) : left(left), top(top), right(right), bottom(bottom) {}
    ~Rect() {}

    float GetWidth() const { return right - left; }
    float GetHeight() const { return bottom - top; }
};

namespace {

class NonCopyable {
protected:
    NonCopyable() {}
    ~NonCopyable() {}

private:
    NonCopyable(const NonCopyable&);
    NonCopyable& operator=(const NonCopyable&);
};

} // namespace

// A member of an object that can be in a list
class LinkListNode {
public:
    LinkListNode() : next_(NULL), prev_(NULL) {}

    LinkListNode* GetNext() const { return next_; }
    LinkListNode* GetPrev() const { return prev_; }

private:
    LinkListNode(const LinkListNode&);
    LinkListNode& operator=(const LinkListNode&);

    LinkListNode* next_;
    LinkListNode* prev_;
};

namespace detail {

// The same functions for the lists of all types. The nodes form a ring that starts and ends in `end_`.
class LinkListImpl {
public:
    class Iterator {
    public:
        explicit Iterator(LinkListNode* node) : node_(node) {}

        LinkListNode* operator->() const { return node_; }
        Iterator& operator++() {
            node_ = node_->GetNext();
            return *this;
        }

        friend bool operator==(Iterator a, Iterator b) { return a.node_ == b.node_; }

    private:
        LinkListNode* node_;
    };

protected:
    ~LinkListImpl();

    Iterator GetBeginIter() { return Iterator(end_.GetNext()); }
    Iterator GetEndIter() { return Iterator(&end_); }

    Iterator Insert(Iterator position, LinkListNode* node);

private:
    u32 size_;
    LinkListNode end_;
};

} // namespace detail

// `OFFSET` is the position of the node inside the object
template <typename T, int OFFSET> class LinkList : public detail::LinkListImpl {
public:
    class Iterator {
    public:
        explicit Iterator(detail::LinkListImpl::Iterator position) : position_(position) {}

        T* operator->() const {
            return reinterpret_cast<T*>(reinterpret_cast<char*>(position_.operator->()) - OFFSET);
        }
        T& operator*() const { return *operator->(); }
        Iterator& operator++() {
            ++position_;
            return *this;
        }

        friend bool operator==(Iterator a, Iterator b) { return a.position_ == b.position_; }
        friend bool operator!=(Iterator a, Iterator b) { return !(a == b); }

    private:
        friend class LinkList;

        detail::LinkListImpl::Iterator position_;
    };

    Iterator GetBeginIter() { return Iterator(detail::LinkListImpl::GetBeginIter()); }
    Iterator GetEndIter() { return Iterator(detail::LinkListImpl::GetEndIter()); }

    Iterator Insert(Iterator position, T* object) {
        LinkListNode* node = reinterpret_cast<LinkListNode*>(reinterpret_cast<char*>(object) + OFFSET);
        return Iterator(detail::LinkListImpl::Insert(position.position_, node));
    }
    void PushBack(T* object) { Insert(GetEndIter(), object); }
};

namespace detail {

// What the library uses in the place of the RTTI of the compiler
struct RuntimeTypeInfo {
    explicit RuntimeTypeInfo(const RuntimeTypeInfo* parent) : base(parent) {}

    bool IsDerivedFrom(const RuntimeTypeInfo* other) const {
        for (const RuntimeTypeInfo* type = this; type != NULL; type = type->base) {
            if (type == other) {
                return true;
            }
        }
        return false;
    }

    const RuntimeTypeInfo* base;
};

template <typename T> inline const RuntimeTypeInfo* GetTypeInfo(T*) {
    return &T::typeInfo;
}

} // namespace detail

// NULL when the object is not of this type
template <typename To, typename From> inline To DynamicCast(From* object) {
    const detail::RuntimeTypeInfo* type = detail::GetTypeInfo(static_cast<To>(NULL));
    // With a single condition, the compiler uses other registers
    if (object != NULL) {
        if (object->GetRuntimeTypeInfo()->IsDerivedFrom(type)) {
            return static_cast<To>(object);
        }
    }
    return NULL;
}

enum FontEncoding {
    FONT_ENCODING_UTF8,
    FONT_ENCODING_UTF16,
    FONT_ENCODING_SJIS,
    FONT_ENCODING_CP1252,
};

// In pixels
struct CharWidths {
    s8 left; // Space before the glyph
    u8 glyphWidth;
    s8 charWidth; // From this character to the next one
};

// The image of a character, which is one cell of a texture
struct Glyph {
    void* texture;
    CharWidths widths;
    u8 height;
    GXTexFmt textureFormat;
    u16 textureWidth;
    u16 textureHeight;
    u16 cellX;
    u16 cellY;
};

// Reads the characters of a string, one at a time
class CharStrmReader {
public:
    typedef u16 (CharStrmReader::*ReadFunc)();

    u16 ReadNextCharUTF8();
    u16 ReadNextCharUTF16();
    u16 ReadNextCharCP1252();
    u16 ReadNextCharSJIS();

private:
    const void* position_;
    ReadFunc read_;
};

class Font {
public:
    enum Type {
        TYPE_NULL,
        TYPE_ROM,
        TYPE_RESOURCE,
        TYPE_PAIR,
    };

    Font() : read_(&CharStrmReader::ReadNextCharCP1252) {}
    virtual ~Font() {}

    virtual int GetWidth() const = 0;
    virtual int GetHeight() const = 0;
    virtual int GetAscent() const = 0;
    virtual int GetDescent() const = 0;
    virtual int GetBaselinePos() const = 0;
    virtual int GetBaselinePos(u16) const { return GetBaselinePos(); }
    virtual int GetCellHeight() const = 0;
    virtual int GetCellWidth() const = 0;
    virtual int GetMaxCharWidth() const = 0;
    virtual Type GetType() const = 0;
    virtual GXTexFmt GetTextureFormat() const = 0;
    virtual int GetLineFeed() const = 0;
    virtual CharWidths GetDefaultCharWidths() const = 0;
    virtual void SetDefaultCharWidths(const CharWidths& widths) = 0;
    virtual bool SetAlternateChar(u16 character) = 0; // Takes the place of the characters that the font lacks
    virtual void SetLineFeed(int height) = 0;
    virtual int GetCharWidth(u16 character) const = 0;
    virtual CharWidths GetCharWidths(u16 character) const = 0;
    virtual void GetGlyph(Glyph* glyph, u16 character) const = 0;
    virtual bool HasGlyph(u16 character) const = 0;
    virtual FontEncoding GetEncoding() const = 0;

    void InitReaderFunc(FontEncoding encoding);

private:
    CharStrmReader::ReadFunc read_;
};

struct FontInformation;

namespace detail {

class ResFontBase : public Font {
public:
    ResFontBase();
    virtual ~ResFontBase();

    virtual int GetWidth() const;
    virtual int GetHeight() const;
    virtual int GetAscent() const;
    virtual int GetDescent() const;
    virtual int GetBaselinePos() const;
    virtual int GetCellHeight() const;
    virtual int GetCellWidth() const;
    virtual int GetMaxCharWidth() const;
    virtual Type GetType() const;
    virtual GXTexFmt GetTextureFormat() const;
    virtual int GetLineFeed() const;
    virtual CharWidths GetDefaultCharWidths() const;
    virtual void SetDefaultCharWidths(const CharWidths& widths);
    virtual bool SetAlternateChar(u16 character);
    virtual void SetLineFeed(int height);
    virtual int GetCharWidth(u16 character) const;
    virtual CharWidths GetCharWidths(u16 character) const;
    virtual void GetGlyph(Glyph* glyph, u16 character) const;
    virtual bool HasGlyph(u16 character) const;
    virtual FontEncoding GetEncoding() const;

private:
    void* resource_;
    FontInformation* information_;
    mutable u16 lastCharacter_;
    mutable u16 lastGlyphIndex_;
};

class ArchiveFontBase : public ResFontBase {
public:
    static const char LOAD_GLYPH_ALL[1];

    ArchiveFontBase();
    virtual ~ArchiveFontBase();

    virtual CharWidths GetCharWidths(u16 character) const;
    virtual bool HasGlyph(u16 character) const;

private:
    u16* glyphIndexAdjust_;
};

} // namespace detail

// A font file (.brfnt). The file must stay in memory.
class ResFont : public detail::ResFontBase {
public:
    ResFont();
    virtual ~ResFont();

    bool SetResource(void* file);
    void* RemoveResource();
};

// A compressed font file (.brfna), split in groups of glyphs. The font uses its own buffer, not the file.
class ArchiveFont : public detail::ArchiveFontBase {
public:
    ArchiveFont();
    virtual ~ArchiveFont();

    virtual void GetGlyph(Glyph* glyph, u16 character) const;

    static u32 GetRequireBufferSize(const void* file, const char* groups = LOAD_GLYPH_ALL);
    bool Construct(void* buffer, u32 size, const void* file, const char* groups = LOAD_GLYPH_ALL);
    void* Destroy();
};

// The font inside the console
class RomFont : public Font {
public:
    RomFont();
    virtual ~RomFont();

    virtual int GetWidth() const;
    virtual int GetHeight() const;
    virtual int GetAscent() const;
    virtual int GetDescent() const;
    virtual int GetBaselinePos() const;
    virtual int GetCellHeight() const;
    virtual int GetCellWidth() const;
    virtual int GetMaxCharWidth() const;
    virtual Type GetType() const;
    virtual GXTexFmt GetTextureFormat() const;
    virtual int GetLineFeed() const;
    virtual CharWidths GetDefaultCharWidths() const;
    virtual void SetDefaultCharWidths(const CharWidths& widths);
    virtual bool SetAlternateChar(u16 character);
    virtual void SetLineFeed(int height);
    virtual int GetCharWidth(u16 character) const;
    virtual CharWidths GetCharWidths(u16 character) const;
    virtual void GetGlyph(Glyph* glyph, u16 character) const;
    virtual bool HasGlyph(u16 character) const;
    virtual FontEncoding GetEncoding() const;

    static u32 GetRequireBufferSize();
    bool Load(void* buffer);
    void* Unload();

private:
    OSFontHeader* header_;
    CharWidths defaultWidths_;
    u16 alternateCharacter_;
};

// Draws one character at a time
class CharWriter {
public:
    enum GradationMode {
        GRADATION_NONE,
        GRADATION_HORIZONTAL,
        GRADATION_VERTICAL,
    };

    CharWriter();
    ~CharWriter();

    float GetScaleX() const { return scaleX_; }
    bool IsWidthFixed() const { return isWidthFixed_; }
    float GetFixedWidth() const { return fixedWidth_; }
    const Font* GetFont() const { return font_; }
    void SetFont(const Font& font) { font_ = &font; }
    void SetFontSize(float width, float height);

    GradationMode GetGradationMode() const { return gradationMode_; }
    void SetGradationMode(GradationMode mode) {
        gradationMode_ = mode;
        UpdateVertexColor();
    }
    Color GetTextColorStart() const { return textColors_[0]; }
    Color GetTextColorEnd() const { return textColors_[1]; }
    void SetTextColor(Color start, Color end) {
        textColors_[0] = start;
        textColors_[1] = end;
        UpdateVertexColor();
    }

private:
    void UpdateVertexColor();

    Color colorMapping_[2]; // For the darkest and the lightest point
    Color vertexColors_[4];
    Color textColors_[2];
    GradationMode gradationMode_;
    float scaleX_;
    float scaleY_;
    float cursor_[3];
    GXTexFilter smallFilter_;
    GXTexFilter largeFilter_;
    u8 unused_[2];
    u8 alpha_;
    bool isWidthFixed_;
    float fixedWidth_;
    const Font* font_;
};

template <typename C> class TagProcessorBase;

// Draws whole texts
template <typename C> class TextWriterBase : public CharWriter {
public:
    TextWriterBase();
    ~TextWriterBase();

    void SetCharSpace(float space) { charSpace_ = space; }

private:
    float widthLimit_;
    float charSpace_;
    float lineSpace_;
    int tabWidth_;
    u32 drawFlags_;
    TagProcessorBase<C>* tagProcessor_;
};

// The point that the writer reached in a text
template <typename C> struct PrintContext {
    TextWriterBase<C>* writer;
    const C* text;
    float originX;
    float originY;
    u32 flags;
};

// Obeys the control characters of a text, like the end of a line
template <typename C> class TagProcessorBase {
public:
    typedef PrintContext<C> Context;

    // What the writer does after the control character
    enum Operation {
        OPERATION_DEFAULT,
        OPERATION_NO_CHAR_SPACE,
        OPERATION_CHAR_SPACE,
        OPERATION_NEXT_LINE,
        OPERATION_END,
    };

    TagProcessorBase();
    virtual ~TagProcessorBase();

    virtual Operation Process(u16 character, Context* context);
    virtual Operation CalcRect(Rect* rect, u16 character, Context* context);
};

} // namespace ut
} // namespace nw4r

#endif
