#ifndef NW4HBM_UT_H
#define NW4HBM_UT_H

#include <stdarg.h>
#include <stddef.h>

#include "nw4hbm/math.h"
#include "revolution/gx.h"
#include "types.h"

// The HOME menu has an older copy of the text library of the game, under another name

namespace nw4hbm {
namespace ut {

namespace {

template <typename T> inline T Max(T a, T b) {
    return a < b ? b : a;
}

template <typename T> inline T Min(T a, T b) {
    return a > b ? b : a;
}

} // namespace

struct Color : public GXColor {
    Color() { *this = 0xFFFFFFFF; }
    Color(u32 color) { *this = color; }
    Color(const GXColor& color) { *this = color; }
    ~Color() {}

    Color& operator=(u32 color) {
        GetReference() = color;
        return *this;
    }
    Color& operator=(const GXColor& color) {
        *this = *reinterpret_cast<const u32*>(&color);
        return *this;
    }

    operator u32() const { return GetReference(); }

private:
    u32& GetReference() { return *reinterpret_cast<u32*>(this); }
    const u32& GetReference() const { return *reinterpret_cast<const u32*>(this); }
} __attribute__((aligned(4)));

struct Rect {
    Rect() : left(0.0f), top(0.0f), right(0.0f), bottom(0.0f) {}
    Rect(float l, float t, float r, float b) : left(l), top(t), right(r), bottom(b) {}
    ~Rect() {}

    void MoveTo(float x, float y) {
        right = x + GetWidth();
        left = x;
        bottom = y + GetHeight();
        top = y;
    }

    float GetWidth() const { return right - left; }
    float GetHeight() const { return bottom - top; }

    // Exchanges the sides that are in the wrong order
    void Normalize() {
        const float l = left;
        const float t = top;
        const float r = right;
        const float b = bottom;
        left = math::FSelect(r - l, l, r);
        right = math::FSelect(r - l, r, l);
        top = math::FSelect(b - t, t, b);
        bottom = math::FSelect(b - t, b, t);
    }

    float left;
    float top;
    float right;
    float bottom;
};

class NonCopyable {
protected:
    NonCopyable() {}
    ~NonCopyable() {}

private:
    NonCopyable(const NonCopyable&);
    NonCopyable& operator=(const NonCopyable&);
};

namespace detail {

class LinkListImpl;

} // namespace detail

// A member of an object that can be in a list
class LinkListNode : private NonCopyable {
public:
    LinkListNode() : next_(NULL), prev_(NULL) {}

    LinkListNode* GetNext() const { return next_; }
    LinkListNode* GetPrev() const { return prev_; }

private:
    friend class detail::LinkListImpl;

    LinkListNode* next_;
    LinkListNode* prev_;
};

namespace detail {

// The same functions for the lists of all types. The nodes form a ring that starts and ends in `end_`.
class LinkListImpl : private NonCopyable {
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
        friend class LinkListImpl;

        LinkListNode* node_;
    };

    u32 GetSize() const { return size_; }
    bool IsEmpty() const { return size_ == 0; }
    void Clear();

protected:
    LinkListImpl() { Initialize(); }
    ~LinkListImpl();

    Iterator GetBeginIter() { return Iterator(end_.GetNext()); }
    Iterator GetEndIter() { return Iterator(&end_); }

    // Return the node after the change
    Iterator Insert(Iterator position, LinkListNode* node);
    Iterator Erase(Iterator position);
    Iterator Erase(LinkListNode* node);
    Iterator Erase(Iterator begin, Iterator end);

private:
    void Initialize() {
        size_ = 0;
        end_.next_ = &end_;
        end_.prev_ = &end_;
    }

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

        T* operator->() const { return GetObject(position_.operator->()); }
        T& operator*() const { return *operator->(); }
        Iterator& operator++() {
            ++position_;
            return *this;
        }
        Iterator operator++(int) {
            Iterator old = *this;
            ++*this;
            return old;
        }

        friend bool operator==(Iterator a, Iterator b) { return a.position_ == b.position_; }
        friend bool operator!=(Iterator a, Iterator b) { return !(a == b); }

    private:
        friend class LinkList;

        detail::LinkListImpl::Iterator position_;
    };

    static T* GetObject(LinkListNode* node) {
        return reinterpret_cast<T*>(reinterpret_cast<char*>(node) - OFFSET);
    }

    Iterator GetBeginIter() { return Iterator(detail::LinkListImpl::GetBeginIter()); }
    Iterator GetEndIter() { return Iterator(detail::LinkListImpl::GetEndIter()); }

    Iterator Insert(Iterator position, T* object) {
        LinkListNode* node = reinterpret_cast<LinkListNode*>(reinterpret_cast<char*>(object) + OFFSET);
        return Iterator(detail::LinkListImpl::Insert(position.position_, node));
    }
    void PushBack(T* object) { Insert(GetEndIter(), object); }

    Iterator Erase(Iterator position) { return Iterator(detail::LinkListImpl::Erase(position.position_)); }
    Iterator Erase(T* object) {
        return Iterator(detail::LinkListImpl::Erase(
            reinterpret_cast<LinkListNode*>(reinterpret_cast<char*>(object) + OFFSET)));
    }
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
    if (object->GetRuntimeTypeInfo()->IsDerivedFrom(type)) {
        return static_cast<To>(object);
    }
    return NULL;
}

// Reads the characters of a text, in the encoding of the font
class CharStrmReader {
public:
    typedef u16 (CharStrmReader::*ReadFunc)();

    explicit CharStrmReader(ReadFunc read) : position_(NULL), read_(read) {}
    ~CharStrmReader() {}

    u16 ReadNextCharUTF8();
    u16 ReadNextCharUTF16();
    u16 ReadNextCharCP1252();
    u16 ReadNextCharSJIS();

    u16 Next() { return (this->*read_)(); }
    const void* GetCurrentPos() const { return position_; }
    void Set(const char* text) { position_ = text; }
    void Set(const wchar_t* text) { position_ = text; }

private:
    template <typename T> T GetChar(int offset) const { return static_cast<const T*>(position_)[offset]; }
    template <typename T> void Skip(int count) { static_cast<const T*>(position_) += count; }

    const void* position_;
    ReadFunc read_;
};

enum FontEncoding {
    FONT_ENCODING_UTF8,
    FONT_ENCODING_UTF16,
    FONT_ENCODING_SJIS,
    FONT_ENCODING_CP1252,
};

struct CharWidths {
    s8 left;
    u8 glyphWidth;
    s8 charWidth;
};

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

class Font {
public:
    enum Type {
        TYPE_NULL,
        TYPE_ROM,
        TYPE_RESOURCE,
    };

    Font() : read_(&CharStrmReader::ReadNextCharCP1252) {}
    virtual ~Font() {}
    virtual int GetWidth() const = 0;
    virtual int GetHeight() const = 0;
    virtual int GetAscent() const = 0;
    virtual int GetDescent() const = 0;
    virtual int GetBaselinePos() const = 0;
    virtual int GetCellHeight() const = 0;
    virtual int GetCellWidth() const = 0;
    virtual int GetMaxCharWidth() const = 0;
    virtual Type GetType() const = 0;
    virtual GXTexFmt GetTextureFormat() const = 0;
    virtual int GetLineFeed() const = 0;
    virtual CharWidths GetDefaultCharWidths() const = 0;
    virtual void SetDefaultCharWidths(const CharWidths& widths) = 0;
    virtual bool SetAlternateChar(u16 character) = 0;
    virtual void SetLineFeed(int lineFeed) = 0;
    virtual int GetCharWidth(u16 character) const = 0;
    virtual CharWidths GetCharWidths(u16 character) const = 0;
    virtual void GetGlyph(Glyph* glyph, u16 character) const = 0;
    virtual FontEncoding GetEncoding() const = 0;

    void InitReaderFunc(FontEncoding encoding);

    CharStrmReader GetCharStrmReader() const {
        CharStrmReader reader(read_);
        return reader;
    }

private:
    CharStrmReader::ReadFunc read_;
};

// The parts of a font file (.brfnt), which is a resource in the memory. The pointers start as offsets.
struct FontTextureGlyph {
    u8 cellWidth;
    u8 cellHeight;
    s8 baselinePosition;
    u8 maxCharWidth;
    u32 sheetSize;
    u16 sheetCount;
    u16 sheetFormat;
    u16 cellsPerRow;
    u16 cellsPerColumn;
    u16 sheetWidth;
    u16 sheetHeight;
    u8* sheets;
};

struct FontWidth {
    u16 firstIndex;
    u16 lastIndex;
    FontWidth* next;
    CharWidths widths[];
};

struct FontCodeMap {
    u16 firstCharacter;
    u16 lastCharacter;
    u16 method; // FontMapMethod
    u16 reserved;
    FontCodeMap* next;
    u16 data[];
};

struct FontInformation {
    u8 type;
    s8 lineFeed;
    u16 alternateIndex;
    CharWidths defaultWidths;
    u8 encoding;
    FontTextureGlyph* glyph;
    FontWidth* widths;
    FontCodeMap* map;
    u8 height;
    u8 width;
    u8 ascent;
};

struct BinaryFileHeader;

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
    virtual FontEncoding GetEncoding() const;

    bool IsManaging(const void* buffer) const { return resource_ == buffer; }

protected:
    static const u16 GLYPH_INDEX_NONE = 0xFFFF;

    void SetResourceBuffer(void* buffer, FontInformation* information);
    void* RemoveResourceBuffer();

    u16 GetGlyphIndex(u16 character) const; // The alternate one for the characters that the font lacks
    u16 FindGlyphIndex(u16 character) const;
    u16 FindGlyphIndex(const FontCodeMap* map, u16 character) const;
    const CharWidths& GetCharWidthsFromIndex(u16 index) const;
    const CharWidths& GetCharWidthsFromIndex(const FontWidth* width, u16 index) const;
    void GetGlyphFromIndex(Glyph* glyph, u16 index) const;

    void* resource_;
    FontInformation* information_;
};

} // namespace detail

// A font file (.brfnt). The file must stay in memory.
class ResFont : public detail::ResFontBase {
public:
    ResFont();
    virtual ~ResFont();

    bool SetResource(void* file);
    void RemoveResource();

private:
    static FontInformation* Rebuild(BinaryFileHeader* file); // Changes the offsets to pointers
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

    void SetFont(const Font& font);
    const Font* GetFont() const;
    void SetupGX();

    // The darkest and the lightest point of the image of a character get these colors
    void SetColorMapping(Color min, Color max);
    void ResetColorMapping();
    void ResetTextureCache();
    void SetGradationMode(GradationMode mode);
    void SetTextColor(Color color);
    void SetTextColor(Color start, Color end);
    void SetScale(float x, float y);
    float GetScaleX() const;
    float GetScaleY() const;
    void SetFontSize(float width, float height);
    float GetFontWidth() const;
    float GetFontHeight() const;
    float GetFontAscent() const;
    void EnableLinearFilter(bool atSmall, bool atLarge);

    // The same width for all the characters
    bool IsWidthFixed() const;
    float GetFixedWidth() const;

    float Print(u16 character); // Returns the width
    void SetCursor(float x, float y);
    void SetCursor(float x, float y, float z);
    void SetCursorX(float x);
    void SetCursorY(float y);
    void MoveCursorX(float distance);
    void MoveCursorY(float distance);
    float GetCursorX() const;
    float GetCursorY() const;
    void PrintGlyph(float x, float y, float z, const Glyph& glyph);

private:
    static const u32 COLOR_MAPPING_MIN = 0x00000000;
    static const u32 COLOR_MAPPING_MAX = 0xFFFFFFFF;

    struct ColorMapping {
        Color min;
        Color max;
    };

    struct VertexColor {
        Color leftTop;
        Color rightTop;
        Color leftBottom;
        Color rightBottom;
    };

    struct TextColor {
        Color start;
        Color end;
        GradationMode gradationMode;
    };

    struct TextureFilter {
        bool operator!=(const TextureFilter& other) const {
            return atSmall != other.atSmall || atLarge != other.atLarge;
        }

        GXTexFilter atSmall;
        GXTexFilter atLarge;
    };

    // The last texture that a writer used, to load each one only once
    struct LoadingTexture {
        bool operator!=(const LoadingTexture& other) const {
            return map != other.map || texture != other.texture || filter != other.filter;
        }

        void Reset() {
            map = GX_TEXMAP_NULL;
            texture = NULL;
        }

        GXTexMapID map;
        void* texture;
        TextureFilter filter;
    };

    static LoadingTexture sLoadingTexture;

    void LoadTexture(const Glyph& glyph, GXTexMapID map);
    void UpdateVertexColor();

    static void SetupVertexFormat();
    static void SetupGXDefault();
    static void SetupGXWithColorMapping(Color min, Color max);
    static void SetupGXForI();
    static void SetupGXForRGBA();

    ColorMapping colorMapping_;
    VertexColor vertexColor_;
    TextColor textColor_;
    math::VEC2 scale_;
    math::VEC3 cursor_;
    TextureFilter filter_;
    u8 unused_[2];
    u8 alpha_;
    bool isWidthFixed_;
    float fixedWidth_;
    const Font* font_;
};

template <typename C> class TextWriterBase;

// The point that the writer reached in a text
template <typename C> struct PrintContext {
    enum {
        FLAG_NO_CHAR_SPACE = 1, // The control character is the first one, or follows another one
    };

    TextWriterBase<C>* writer;
    const C* text;
    float originX;
    float originY;
    u32 flags;
};

// Handles the control characters of a text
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

private:
    void ProcessLinefeed(Context* context);
    void ProcessTab(Context* context);
};

// Draws whole texts. The functions with a format use a buffer in the stack, unless the program gives another one.
template <typename C> class TextWriterBase : public CharWriter {
public:
    // One flag for the lines, one for the horizontal and one for the vertical position of the text
    enum DrawFlag {
        ALIGN_LINES_LEFT = 0x000,
        ALIGN_LINES_CENTER = 0x001,
        ALIGN_LINES_RIGHT = 0x002,
        ALIGN_LINES_MASK = 0x003,

        ORIGIN_LEFT = 0x000,
        ORIGIN_CENTER = 0x010,
        ORIGIN_RIGHT = 0x020,
        ORIGIN_HORIZONTAL_MASK = 0x030,

        ORIGIN_TOP = 0x000,
        ORIGIN_MIDDLE = 0x100,
        ORIGIN_BOTTOM = 0x200,
        ORIGIN_BASELINE = 0x300,
        ORIGIN_VERTICAL_MASK = 0x300,

        ALL_MASK = ALIGN_LINES_MASK | ORIGIN_HORIZONTAL_MASK | ORIGIN_VERTICAL_MASK,
    };

    TextWriterBase();
    ~TextWriterBase();

    void SetLineHeight(float height);
    float GetLineHeight() const;
    void SetLineSpace(float space);
    void SetCharSpace(float space);
    float GetLineSpace() const;
    float GetCharSpace() const;
    void SetTabWidth(int width);
    int GetTabWidth() const;
    void SetDrawFlag(u32 flags);
    u32 GetDrawFlag() const;
    void SetTagProcessor(TagProcessorBase<C>* processor);
    void ResetTagProcessor();
    TagProcessorBase<C>& GetTagProcessor() const;

    float CalcFormatStringWidth(const C* format, ...) const;
    float CalcFormatStringHeight(const C* format, ...) const;
    void CalcFormatStringRect(Rect* rect, const C* format, ...) const;
    void CalcVStringRect(Rect* rect, const C* format, va_list args) const;
    float CalcStringWidth(const C* text, int length) const;
    float CalcStringWidth(const C* text) const;
    float CalcStringHeight(const C* text, int length) const;
    float CalcStringHeight(const C* text) const;
    void CalcStringRect(Rect* rect, const C* text, int length) const;
    void CalcStringRect(Rect* rect, const C* text) const;

    // All of them return the width of the text
    float Printf(const C* format, ...);
    float VPrintf(const C* format, va_list args);
    float Print(const C* text, int length);
    float Print(const C* text);

    // Return the buffer before the change
    static C* SetBuffer(C* buffer, u32 size);
    static C* SetBuffer(u32 size);

    static u32 GetBufferSize();
    static C* GetBuffer();
    static int VSNPrintf(C* buffer, u32 size, const C* format, va_list args);
    static int StrLen(const C* text);

private:
    float CalcLineWidth(const C* text, int length);
    int CalcLineRectImpl(Rect* rect, const C* text, int length); // Returns the count of characters of the line
    void CalcStringRectImpl(Rect* rect, const C* text, int length);
    float PrintImpl(const C* text, int length);
    float AdjustCursor(float* x, float* y, const C* text, int length);
    bool IsDrawFlagSet(u32 mask, u32 flag) const { return (drawFlags_ & mask) == flag; }

    float charSpace_;
    float lineSpace_;
    int tabWidth_; // In characters
    u32 drawFlags_;
    TagProcessorBase<C>* tagProcessor_;

    static C* sFormatBuffer;
    static u32 sFormatBufferSize;
    static TagProcessorBase<C> sDefaultTagProcessor;
};

} // namespace ut
} // namespace nw4hbm

#endif
