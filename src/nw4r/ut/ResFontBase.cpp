#include "nw4r/ut.h"

namespace nw4r {
namespace ut {

namespace detail {

namespace {

enum FontMapMethod {
    FONT_MAP_DIRECT, // The index of the first character, and the others follow it
    FONT_MAP_TABLE,
    FONT_MAP_SCAN, // Pairs in the order of the characters
};

struct FontMapScan {
    struct Entry {
        u16 character;
        u16 index;
    };

    u16 count;
    Entry entries[];
};

} // namespace

ResFontBase::ResFontBase()
    : resource_(NULL), information_(NULL), lastCharacter_(0), lastGlyphIndex_(GLYPH_INDEX_NONE) {}

ResFontBase::~ResFontBase() {}

void ResFontBase::SetResourceBuffer(void* buffer, FontInformation* information) {
    resource_ = buffer;
    information_ = information;
}

void* ResFontBase::RemoveResourceBuffer() {
    void* buffer = resource_;
    resource_ = NULL;
    information_ = NULL;
    return buffer;
}

int ResFontBase::GetWidth() const {
    return information_->width;
}

int ResFontBase::GetHeight() const {
    return information_->height;
}

int ResFontBase::GetAscent() const {
    return information_->ascent;
}

int ResFontBase::GetDescent() const {
    return information_->height - information_->ascent;
}

int ResFontBase::GetBaselinePos() const {
    return information_->glyph->baselinePosition;
}

int ResFontBase::GetCellHeight() const {
    return information_->glyph->cellHeight;
}

int ResFontBase::GetCellWidth() const {
    return information_->glyph->cellWidth;
}

int ResFontBase::GetMaxCharWidth() const {
    return information_->glyph->maxCharWidth;
}

Font::Type ResFontBase::GetType() const {
    return TYPE_RESOURCE;
}

GXTexFmt ResFontBase::GetTextureFormat() const {
    return static_cast<GXTexFmt>(information_->glyph->sheetFormat);
}

int ResFontBase::GetLineFeed() const {
    return information_->lineFeed;
}

CharWidths ResFontBase::GetDefaultCharWidths() const {
    return information_->defaultWidths;
}

void ResFontBase::SetDefaultCharWidths(const CharWidths& widths) {
    information_->defaultWidths = widths;
}

bool ResFontBase::SetAlternateChar(u16 character) {
    const u16 index = FindGlyphIndex(character);
    if (index != GLYPH_INDEX_NONE) {
        information_->alternateIndex = index;
        return true;
    }
    return false;
}

void ResFontBase::SetLineFeed(int height) {
    information_->lineFeed = height;
}

int ResFontBase::GetCharWidth(u16 character) const {
    return GetCharWidths(character).charWidth;
}

CharWidths ResFontBase::GetCharWidths(u16 character) const {
    return GetCharWidthsFromIndex(GetGlyphIndex(character));
}

void ResFontBase::GetGlyph(Glyph* glyph, u16 character) const {
    GetGlyphFromIndex(glyph, GetGlyphIndex(character));
}

bool ResFontBase::HasGlyph(u16 character) const {
    return GLYPH_INDEX_NONE != FindGlyphIndex(character);
}

FontEncoding ResFontBase::GetEncoding() const {
    return static_cast<FontEncoding>(information_->encoding);
}

u16 ResFontBase::GetGlyphIndex(u16 character) const {
    const u16 index = FindGlyphIndex(character);
    return index != GLYPH_INDEX_NONE ? index : information_->alternateIndex;
}

u16 ResFontBase::FindGlyphIndex(u16 character) const {
    if (character == lastCharacter_) {
        return lastGlyphIndex_;
    }
    lastCharacter_ = character;
    for (const FontCodeMap* map = information_->map; map != NULL; map = map->next) {
        if (map->firstCharacter <= character && character <= map->lastCharacter) {
            lastGlyphIndex_ = FindGlyphIndex(map, character);
            return lastGlyphIndex_;
        }
    }
    lastGlyphIndex_ = GLYPH_INDEX_NONE;
    return lastGlyphIndex_;
}

u16 ResFontBase::FindGlyphIndex(const FontCodeMap* map, u16 character) const {
    u16 index = GLYPH_INDEX_NONE;
    switch (map->method) {
    case FONT_MAP_DIRECT:
        index = map->data[0] + (character - map->firstCharacter);
        break;
    case FONT_MAP_TABLE:
        index = map->data[character - map->firstCharacter];
        break;
    case FONT_MAP_SCAN: {
        const FontMapScan* scan = reinterpret_cast<const FontMapScan*>(map->data);
        const FontMapScan::Entry* first = scan->entries;
        const FontMapScan::Entry* last = &scan->entries[scan->count - 1];
        while (first <= last) {
            const FontMapScan::Entry* middle = first + (last - first) / 2;
            if (middle->character < character) {
                first = middle + 1;
            } else if (character < middle->character) {
                last = middle - 1;
            } else {
                return middle->index;
            }
        }
        break;
    }
    }
    return index;
}

const CharWidths& ResFontBase::GetCharWidthsFromIndex(u16 index) const {
    for (const FontWidth* width = information_->widths; width != NULL; width = width->next) {
        if (width->firstIndex <= index && index <= width->lastIndex) {
            return GetCharWidthsFromIndex(width, index);
        }
    }
    return information_->defaultWidths;
}

const CharWidths& ResFontBase::GetCharWidthsFromIndex(const FontWidth* width, u16 index) const {
    return width->widths[index - width->firstIndex];
}

void ResFontBase::GetGlyphFromIndex(Glyph* glyph, u16 index) const {
    const FontTextureGlyph* texture = information_->glyph;
    const u32 cellsPerSheet = texture->cellsPerRow * texture->cellsPerColumn;
    const u32 cell = index % cellsPerSheet;
    const u32 sheet = index / cellsPerSheet;
    const u32 column = cell % texture->cellsPerRow;
    const u32 row = cell / texture->cellsPerRow;
    const u32 x = column * (texture->cellWidth + 1);
    const u32 y = row * (texture->cellHeight + 1);

    glyph->texture = texture->sheets + sheet * texture->sheetSize;
    glyph->widths = GetCharWidthsFromIndex(index);
    glyph->height = texture->cellHeight;
    glyph->textureFormat = static_cast<GXTexFmt>(texture->sheetFormat);
    glyph->textureWidth = texture->sheetWidth;
    glyph->textureHeight = texture->sheetHeight;
    glyph->cellX = x + 1;
    glyph->cellY = y + 1;
}

} // namespace detail

} // namespace ut
} // namespace nw4r
