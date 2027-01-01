#include "nw4r/ut.h"

namespace nw4r {
namespace ut {

u16 RomFont::sFontEncode = 0xFFFF;

namespace {

const u16 CHARACTER_NONE = 0xFFFF;

inline bool IsCp1252Character(u16 character) {
    return 0x20 <= character && character <= 0xFF;
}

inline bool IsSjisHalfWidthCharacter(u16 character) {
    if (character > 0xFF) {
        return false;
    }
    return (0x20 <= character && character <= 0x7E) || (0xA1 <= character && character <= 0xDF);
}

inline bool IsSjisFullWidthCharacter(u16 character) {
    const u8 high = BitExtract<u16>(character, 8, 8);
    const u8 low = BitExtract<u16>(character, 0, 8);
    return 0x81 <= high && high <= 0x98 && 0x40 <= low && low <= 0xFC;
}

} // namespace

RomFont::RomFont() : header_(NULL), alternateCharacter_('?') {
    defaultWidths_.left = 0;
    defaultWidths_.glyphWidth = 0;
    defaultWidths_.charWidth = 0;
}

RomFont::~RomFont() {}

bool RomFont::Load(void* buffer) {
    if (header_ != NULL) {
        return false;
    }
    const BOOL isReady = OSInitFont(static_cast<OSFontHeader*>(buffer));
    if (isReady) {
        sFontEncode = OSGetFontEncode();
        header_ = static_cast<OSFontHeader*>(buffer);
        defaultWidths_.left = 0;
        defaultWidths_.glyphWidth = GetCellWidth();
        defaultWidths_.charWidth = GetMaxCharWidth();
        InitReaderFunc(GetEncoding());
    }
    return isReady;
}

void* RomFont::Unload() {
    void* buffer = header_;
    header_ = NULL;
    return buffer;
}

u32 RomFont::GetRequireBufferSize() {
    switch (OSGetFontEncode()) {
    case OS_FONT_ENCODE_ANSI:
        return 0x20120;
    case OS_FONT_ENCODE_SJIS:
        return 0x120F00;
    }
    return 0;
}

int RomFont::GetWidth() const {
    return header_->width;
}

int RomFont::GetHeight() const {
    return GetAscent() + GetDescent();
}

int RomFont::GetAscent() const {
    return header_->ascent;
}

int RomFont::GetDescent() const {
    return header_->descent;
}

int RomFont::GetBaselinePos() const {
    return header_->ascent;
}

int RomFont::GetCellHeight() const {
    return header_->cellHeight;
}

int RomFont::GetCellWidth() const {
    return header_->cellWidth;
}

int RomFont::GetMaxCharWidth() const {
    return header_->width;
}

Font::Type RomFont::GetType() const {
    return TYPE_ROM;
}

GXTexFmt RomFont::GetTextureFormat() const {
    return GX_TF_I4;
}

int RomFont::GetLineFeed() const {
    return header_->leading;
}

CharWidths RomFont::GetDefaultCharWidths() const {
    return defaultWidths_;
}

void RomFont::SetDefaultCharWidths(const CharWidths& widths) {
    defaultWidths_ = widths;
}

bool RomFont::SetAlternateChar(u16 character) {
    const u16 previous = alternateCharacter_;
    alternateCharacter_ = CHARACTER_NONE;
    const u16 found = HandleUndefinedChar(character);
    if (found != CHARACTER_NONE) {
        alternateCharacter_ = character;
        return true;
    } else {
        alternateCharacter_ = previous;
        return false;
    }
}

void RomFont::SetLineFeed(int height) {
    header_->leading = height;
}

int RomFont::GetCharWidth(u16 character) const {
    s32 width;
    char text[4];
    MakeCharPtr(text, character);
    OSGetFontWidth(text, &width);
    return width;
}

CharWidths RomFont::GetCharWidths(u16 character) const {
    const int width = GetCharWidth(character);
    CharWidths widths;
    widths.left = 0;
    widths.glyphWidth = width;
    widths.charWidth = width;
    return widths;
}

void RomFont::GetGlyph(Glyph* glyph, u16 character) const {
    void* texture;
    s32 x;
    s32 y;
    s32 width;
    char text[4];
    MakeCharPtr(text, character);
    OSGetFontTexture(text, &texture, &x, &y, &width);
    glyph->texture = texture;
    glyph->widths.left = 0;
    glyph->widths.glyphWidth = width;
    glyph->widths.charWidth = width;
    glyph->height = header_->cellHeight;
    glyph->textureFormat = GX_TF_I4;
    glyph->textureWidth = header_->sheetWidth;
    glyph->textureHeight = header_->sheetHeight;
    glyph->cellX = x;
    glyph->cellY = y;
}

bool RomFont::HasGlyph(u16 character) const {
    switch (sFontEncode) {
    case OS_FONT_ENCODE_ANSI:
        return IsCp1252Character(character);
    case OS_FONT_ENCODE_SJIS:
        return IsSjisHalfWidthCharacter(character) || IsSjisFullWidthCharacter(character);
    }
    return false;
}

FontEncoding RomFont::GetEncoding() const {
    switch (sFontEncode) {
    case OS_FONT_ENCODE_ANSI:
        return FONT_ENCODING_CP1252;
    case OS_FONT_ENCODE_SJIS:
        return FONT_ENCODING_SJIS;
    }
    return FONT_ENCODING_CP1252;
}

// The character as a text
void RomFont::MakeCharPtr(char* text, u16 character) const {
    character = HandleUndefinedChar(character);
    if (BitExtract<u16>(character, 8, 8) == 0) {
        text[0] = character & 0xFF;
        text[1] = '\0';
    } else {
        text[0] = BitExtract<u16>(character, 8, 8);
        text[1] = character & 0xFF;
        text[2] = '\0';
    }
}

u16 RomFont::HandleUndefinedChar(u16 character) const {
    return HasGlyph(character) ? character : alternateCharacter_;
}

} // namespace ut
} // namespace nw4r
