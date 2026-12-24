#ifndef NW4R_UT_H
#define NW4R_UT_H

#include "revolution/gx.h"
#include "revolution/os/OSFont.h"

namespace nw4r {
namespace ut {

// Unlike std::max, receives copies
template <typename T> inline T Max(T a, T b) {
    return a < b ? b : a;
}

// `alignment` is a power of 2
template <typename T> inline T RoundUp(T value, unsigned int alignment) {
    return (alignment + value - 1) & ~(alignment - 1);
}

struct Color : GXColor {
    Color() { *this = 0xFFFFFFFF; }
    Color(u32 rgba) { *this = rgba; }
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

} // namespace ut
} // namespace nw4r

#endif
