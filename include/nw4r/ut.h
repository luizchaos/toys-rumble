#ifndef NW4R_UT_H
#define NW4R_UT_H

#include "nw4r/math.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSMutex.h"
#include "revolution/gx.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSFont.h"
#include "revolution/os/OSThread.h"
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <wchar.h>

namespace nw4r {
namespace ut {

// Unlike std::max, receives copies
template <typename T> inline T Max(T a, T b) {
    return a < b ? b : a;
}

inline u32 GetAddress(const void* pointer) {
    return reinterpret_cast<u32>(pointer);
}

// In bytes
template <typename T> inline const void* AddOffset(const void* base, T offset) {
    return reinterpret_cast<const void*>(GetAddress(base) + offset);
}
template <typename T> inline void* AddOffset(void* base, T offset) {
    return reinterpret_cast<void*>(GetAddress(base) + offset);
}

inline s32 GetDistance(const void* start, const void* end) {
    return static_cast<s32>(GetAddress(end) - GetAddress(start));
}

template <typename T> inline T Abs(T value) {
    return value < 0 ? static_cast<T>(-value) : static_cast<T>(value);
}

template <> inline float Abs(register float value) {
    register float result;

    asm {
        fabs result, value
    }
    return result;
}

template <typename T> inline T Min(T a, T b) {
    return a > b ? b : a;
}

template <typename T> inline T Clamp(T value, T low, T high) {
    return value > high ? high : (value < low ? low : value);
}

// `alignment` is a power of 2
template <typename T> inline T RoundUp(T value, unsigned int alignment) {
    return (alignment + value - 1) & ~(alignment - 1);
}

// Bits of `value` from `position` on, with 0 for the lowest one
template <typename T> inline void* RoundUp(T* pointer, unsigned int alignment) {
    u32 address = reinterpret_cast<u32>(pointer);
    u32 rounded = (alignment + address - 1) & ~(alignment - 1);
    return reinterpret_cast<void*>(rounded);
}

template <typename T> inline T RoundDown(T value, unsigned int alignment) {
    return value & ~(alignment - 1);
}

template <typename T> inline void* RoundDown(T* pointer, unsigned int alignment) {
    u32 address = reinterpret_cast<u32>(pointer);
    u32 rounded = address & ~(alignment - 1);
    return reinterpret_cast<void*>(rounded);
}

template <typename T> inline T BitExtract(T value, int position, int length) {
    const T mask = (1 << length) - 1;
    return (value >> position) & mask;
}

// The part of the cache of the processor that a program can use as memory
namespace LC {

void Enable();
void Disable();
bool Lock(); // False when it is not enabled
void Unlock();
void LoadBlocks(void* target, void* source, u32 blockCount);
void StoreBlocks(void* target, void* source, u32 blockCount);
void StoreData(void* target, void* source, u32 size);

inline void* GetBase() {
    return reinterpret_cast<void*>(0xE0000000);
}

inline void QueueWait(u32 length) {
    LCQueueWait(length);
}

// Lets the other threads work until only `length` copies are left
inline void QueueWaitEx(u32 length) {
    while (LCQueueLength() != length) {
        OSYieldThread();
    }
}

} // namespace LC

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
    Color operator|(u32 rgba) const { return Color(ToU32() | rgba); }
    Color operator&(u32 rgba) const { return Color(ToU32() & rgba); }
    operator u32() const { return ToU32(); }

private:
    const u32& ToU32() const { return *reinterpret_cast<const u32*>(this); }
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

// Without interrupts until the end of the block
class AutoInterruptLock : private NonCopyable {
public:
    AutoInterruptLock() : wasEnabled_(OSDisableInterrupts()) {}
    ~AutoInterruptLock() { OSRestoreInterrupts(wasEnabled_); }

private:
    BOOL wasEnabled_;
};

class AutoMutexLock : private NonCopyable {
public:
    explicit AutoMutexLock(OSMutex& mutex) : mutex_(mutex) { OSLockMutex(&mutex_); }
    ~AutoMutexLock() { OSUnlockMutex(&mutex_); }

private:
    OSMutex& mutex_;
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
        Iterator& operator--() {
            node_ = node_->GetPrev();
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

// Goes from the end to the start
template <typename TIterator> class ReverseIterator {
public:
    explicit ReverseIterator(TIterator base) : base_(base) {}

    TIterator GetBase() const { return base_; }
    ReverseIterator& operator++() {
        --base_;
        return *this;
    }
    const typename TIterator::TObject* operator->() const { return &operator*(); }
    typename TIterator::TObject& operator*() const {
        TIterator position = base_;
        return *--position;
    }

    friend bool operator==(const ReverseIterator& a, const ReverseIterator& b) { return a.base_ == b.base_; }
    friend bool operator!=(const ReverseIterator& a, const ReverseIterator& b) { return !(a.base_ == b.base_); }

private:
    TIterator base_;
};

} // namespace detail

// `OFFSET` is the position of the node inside the object
template <typename T, int OFFSET> class LinkList : public detail::LinkListImpl {
public:
    class Iterator {
    public:
        typedef T TObject;

        explicit Iterator(detail::LinkListImpl::Iterator position) : position_(position) {}

        T* operator->() const {
            return reinterpret_cast<T*>(reinterpret_cast<char*>(position_.operator->()) - OFFSET);
        }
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
        Iterator& operator--() {
            --position_;
            return *this;
        }

        friend bool operator==(Iterator a, Iterator b) { return a.position_ == b.position_; }
        friend bool operator!=(Iterator a, Iterator b) { return !(a == b); }

    private:
        friend class LinkList;

        detail::LinkListImpl::Iterator position_;
    };

    class ConstIterator {
    public:
        explicit ConstIterator(Iterator position) : position_(position) {}

        const T* operator->() const { return position_.operator->(); }
        const T& operator*() const { return *operator->(); }
        ConstIterator& operator++() {
            ++position_;
            return *this;
        }

        friend bool operator==(ConstIterator a, ConstIterator b) { return a.position_ == b.position_; }
        friend bool operator!=(ConstIterator a, ConstIterator b) { return !(a == b); }

    private:
        Iterator position_;
    };

    typedef detail::ReverseIterator<Iterator> RevIterator;

    Iterator GetBeginIter() { return Iterator(detail::LinkListImpl::GetBeginIter()); }
    Iterator GetEndIter() { return Iterator(detail::LinkListImpl::GetEndIter()); }
    ConstIterator GetBeginIter() const { return ConstIterator(const_cast<LinkList*>(this)->GetBeginIter()); }
    ConstIterator GetEndIter() const { return ConstIterator(const_cast<LinkList*>(this)->GetEndIter()); }
    RevIterator GetBeginReverseIter() { return RevIterator(GetBeginIter()); }
    RevIterator GetEndReverseIter() { return RevIterator(GetEndIter()); }

    static Iterator GetIteratorFromPointer(T* object) {
        return Iterator(
            detail::LinkListImpl::Iterator(reinterpret_cast<LinkListNode*>(reinterpret_cast<char*>(object) + OFFSET)));
    }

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

    T& GetFront() { return *GetBeginIter(); }
    T& GetBack() { return *--GetEndIter(); }
    void PopFront() { Erase(GetBeginIter()); }
    void PopBack() { Erase(--GetEndIter()); }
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

    explicit CharStrmReader(ReadFunc read) : position_(NULL), read_(read) {}
    ~CharStrmReader() { return; } // Without the statement, the compiler drops the calls

    u16 Next() { return (this->*read_)(); }
    const void* GetCurrentPos() const { return position_; }
    void Set(const char* text) { position_ = text; }
    void Set(const wchar_t* text) { position_ = text; }

    u16 ReadNextCharUTF8();
    u16 ReadNextCharUTF16();
    u16 ReadNextCharCP1252();
    u16 ReadNextCharSJIS();

private:
    template <typename T> T GetChar(int offset) const { return static_cast<const T*>(position_)[offset]; }
    template <typename T> void Skip(int count) { static_cast<const T*>(position_) += count; }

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

    CharStrmReader GetCharStrmReader() const __attribute__((never_inline)) {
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
    virtual bool HasGlyph(u16 character) const;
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

protected:
    // These are in nw4r/ut_archive_font.h
    struct ConstructContext;
    class CachedStreamReader;

    enum ConstructResult {
        CONSTRUCT_MORE_DATA,
        CONSTRUCT_FINISH,
        CONSTRUCT_ERROR,
        CONSTRUCT_CONTINUE,
    };

    // The steps of the construction
    enum ConstructOp {
        CONSTRUCT_OP_DISPATCH,
        CONSTRUCT_OP_ANALYZE_FILE_HEADER,
        CONSTRUCT_OP_ANALYZE_GLYPH_GROUPS,
        CONSTRUCT_OP_ANALYZE_INFORMATION,
        CONSTRUCT_OP_ANALYZE_MAP,
        CONSTRUCT_OP_ANALYZE_WIDTH,
        CONSTRUCT_OP_ANALYZE_GLYPH,
        CONSTRUCT_OP_PREPARE_COPY_SHEET,
        CONSTRUCT_OP_PREPARE_EXPAND_SHEET,
        CONSTRUCT_OP_COPY,
        CONSTRUCT_OP_SKIP,
        CONSTRUCT_OP_EXPAND,
        CONSTRUCT_OP_FATAL_ERROR,
        CONSTRUCT_OP_COUNT,
    };

    enum {
        SHEET_NOT_LOADED = 0xFFFF,
        SHEET_FORMAT_COMPRESSED = 0x8000,
        SHEET_FORMAT_MASK = 0x7FFF,
    };

    void SetResourceBuffer(void* buffer, FontInformation* information, u16* glyphIndexAdjust);
    void* RemoveResourceBuffer();
    u16 AdjustIndex(u16 index) const; // The index among the loaded glyphs

    static bool IncludeName(const char* list, const char* name); // The names have commas between them
    static bool IsValidResource(const void* file, u32 size);

    static ConstructResult ConstructOpDispatch(ConstructContext* context, CachedStreamReader* stream);
    static ConstructResult ConstructOpAnalyzeFileHeader(ConstructContext* context, CachedStreamReader* stream);
    static ConstructResult ConstructOpAnalyzeGlyphGroups(ConstructContext* context, CachedStreamReader* stream);
    static ConstructResult ConstructOpAnalyzeInformation(ConstructContext* context, CachedStreamReader* stream);
    static ConstructResult ConstructOpAnalyzeMap(ConstructContext* context, CachedStreamReader* stream);
    static ConstructResult ConstructOpAnalyzeWidth(ConstructContext* context, CachedStreamReader* stream);
    static ConstructResult ConstructOpAnalyzeGlyph(ConstructContext* context, CachedStreamReader* stream);
    static ConstructResult ConstructOpPrepareCopySheet(ConstructContext* context, CachedStreamReader* stream);
    static ConstructResult ConstructOpPrepareExpandSheet(ConstructContext* context, CachedStreamReader* stream);
    static ConstructResult ConstructOpCopy(ConstructContext* context, CachedStreamReader* stream);
    static ConstructResult ConstructOpSkip(ConstructContext* context, CachedStreamReader* stream);
    static ConstructResult ConstructOpExpand(ConstructContext* context, CachedStreamReader* stream);
    static ConstructResult ConstructOpFatalError(ConstructContext* context, CachedStreamReader* stream);
    static ConstructResult RequestData(ConstructContext* context, CachedStreamReader* stream, u32 size);

private:
    u16* glyphIndexAdjust_; // For each sheet, how many glyphs before it were not loaded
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

// A compressed font file (.brfna), split in groups of glyphs. The font uses its own buffer, not the file.
class ArchiveFont : public detail::ArchiveFontBase {
public:
    ArchiveFont();
    virtual ~ArchiveFont();

    virtual void GetGlyph(Glyph* glyph, u16 character) const;

    static u32 GetRequireBufferSize(const void* file, const char* groups = LOAD_GLYPH_ALL);
    bool Construct(void* buffer, u32 size, const void* file, const char* groups = LOAD_GLYPH_ALL);
    void* Destroy();

private:
    enum { HEADER_SIZE = 16 * 1024 };

    void InitStreamingConstruct(ConstructContext* context, void* buffer, u32 size, const char* groups);
    ConstructResult StreamingConstruct(ConstructContext* context, const void* data, u32 size);
    void GetGlyphFromIndex(Glyph* glyph, u16 index) const;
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
    void MakeCharPtr(char* text, u16 character) const;
    u16 HandleUndefinedChar(u16 character) const;

    OSFontHeader* header_;
    CharWidths defaultWidths_;
    u16 alternateCharacter_;

    static u16 sFontEncode;
};

// Two fonts as one. The first one has the preference.
class PairFont : public Font {
public:
    PairFont(Font* first, Font* second);
    virtual ~PairFont();

    virtual int GetWidth() const;
    virtual int GetHeight() const;
    virtual int GetAscent() const;
    virtual int GetDescent() const;
    virtual int GetBaselinePos() const;
    virtual int GetBaselinePos(u16 character) const;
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
    Font* first_;
    Font* second_;
    bool isAlternateInFirst_;
};

// Draws one character at a time, now or in a display list
class CharWriter {
public:
    enum GradationMode {
        GRADATION_NONE,
        GRADATION_HORIZONTAL,
        GRADATION_VERTICAL,
    };

    CharWriter();
    ~CharWriter();

    void SetupGX();
    void SetupGXForDisplayList();

    // The darkest and the lightest point of the image of a character get these colors
    void SetColorMapping(Color min, Color max) {
        colorMapping_.min = min;
        colorMapping_.max = max;
    }
    void ResetColorMapping() { SetColorMapping(COLOR_MAPPING_MIN, COLOR_MAPPING_MAX); }

    GradationMode GetGradationMode() const { return textColor_.gradationMode; }
    void SetGradationMode(GradationMode mode) {
        textColor_.gradationMode = mode;
        UpdateVertexColor();
    }
    Color GetTextColorStart() const { return textColor_.start; }
    Color GetTextColorEnd() const { return textColor_.end; }
    void SetTextColor(Color color) {
        textColor_.start = color;
        UpdateVertexColor();
    }
    void SetTextColor(Color start, Color end) {
        textColor_.start = start;
        textColor_.end = end;
        UpdateVertexColor();
    }
    void EnableLinearFilter(bool atSmall, bool atLarge);

    float GetScaleX() const { return scale_.x; }
    float GetScaleY() const { return scale_.y; }
    void SetScale(float x, float y) {
        scale_.x = x;
        scale_.y = y;
    }

    float GetCursorX() const { return cursor_.x; }
    float GetCursorY() const { return cursor_.y; }
    void SetCursorX(float x) { cursor_.x = x; }
    void SetCursorY(float y) { cursor_.y = y; }
    void SetCursor(float x, float y) {
        cursor_.x = x;
        cursor_.y = y;
    }
    void SetCursor(float x, float y, float z) {
        cursor_.x = x;
        cursor_.y = y;
        cursor_.z = z;
    }
    void MoveCursorX(float distance) { cursor_.x += distance; }
    void MoveCursorY(float distance) { cursor_.y += distance; }

    // The same width for all the characters
    bool IsWidthFixed() const { return isWidthFixed_; }
    float GetFixedWidth() const { return fixedWidth_; }

    const Font* GetFont() const { return font_; }
    void SetFont(const Font& font) { font_ = &font; }
    void SetFontSize(float width, float height);
    void SetFontSize(float height);
    float GetFontWidth() const;
    float GetFontHeight() const;
    float GetFontAscent() const;

protected:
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
        GXTexFilter atSmall;
        GXTexFilter atLarge;
    };

    // The last texture that a writer used, to load each one only once
    struct LoadingTexture {
        GXTexMapID map;
        void* texture;
        TextureFilter filter;

        void Reset() {
            map = GX_TEXMAP_NULL;
            texture = NULL;
        }
    };

    static LoadingTexture sLoadingTexture;

    static void ResetTextureCache() { sLoadingTexture.Reset(); }

    static void SetupVertexFormat();
    static void SetupGXDefault();
    static void SetupGXWithColorMapping(Color min, Color max);
    static void SetupGXForI();
    static void SetupGXForRGBA();
    static void SetupGXForDisplayListDefault();
    static void SetupGXForDisplayListWithColorMapping();
    static void SetupGXForDisplayListForI();
    static void SetupGXForDisplayListForRGBA();

    void UpdateVertexColor();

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

template <typename C> class TagProcessorBase;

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
    float GetCharSpace() const { return charSpace_; }
    void SetCharSpace(float space) { charSpace_ = space; }
    void SetLineSpace(float space) { lineSpace_ = space; }
    int GetTabWidth() const { return tabWidth_; }
    TagProcessorBase<C>* GetTagProcessor() const { return tagProcessor_; }
    void SetTagProcessor(TagProcessorBase<C>* processor) { tagProcessor_ = processor; }

    float CalcFormatStringWidth(const C* format, ...) const;
    float CalcFormatStringHeight(const C* format, ...) const;
    void CalcFormatStringRect(Rect* rect, const C* format, ...) const;
    void CalcVStringRect(Rect* rect, const C* format, va_list args) const;
    float CalcStringWidth(const C* text, int length) const;
    float CalcStringHeight(const C* text, int length) const;
    void CalcStringRect(Rect* rect, const C* text, int length) const;

    // All of them return the width of the text. Without `Mutable`, the cursor stays in the line of the origin.
    float Printf(const C* format, ...);
    float VPrintf(const C* format, va_list args);
    float Print(const C* text, int length);
    float PrintfMutable(const C* format, ...);
    float VPrintfMutable(const C* format, va_list args);
    float PrintMutable(const C* text, int length);
    float PrintMutableToDisplayList(const C* text, int length);

    static int VSNPrintf(char* buffer, u32 size, const char* format, va_list args) {
        return vsnprintf(buffer, size, format, args);
    }
    static int VSNPrintf(wchar_t* buffer, u32 size, const wchar_t* format, va_list args) {
        return vswprintf(buffer, size, format, args);
    }

private:
    float CalcLineWidth(const C* text, int length);
    bool CalcLineRectImpl(Rect* rect, const C** text, int length); // True for a line that had to break
    void CalcStringRectImpl(Rect* rect, const C* text, int length);
    float PrintImpl(const C* text, int length, bool isMutable);
    float PrintToDisplayListImpl(const C* text, int length, bool isMutable);
    float AdjustCursor(float* x, float* y, const C* text, int length);
    bool IsDrawFlagSet(u32 mask, u32 flag) const;

    float widthLimit_;
    float charSpace_;
    float lineSpace_;
    int tabWidth_; // In characters
    u32 drawFlags_;
    TagProcessorBase<C>* tagProcessor_;

    static C* sFormatBuffer;
    static int sFormatBufferSize;
    static TagProcessorBase<C> sDefaultTagProcessor;
};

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

private:
    void ProcessLinefeed(Context* context);
    void ProcessTab(Context* context);
};

} // namespace ut
} // namespace nw4r

#endif
