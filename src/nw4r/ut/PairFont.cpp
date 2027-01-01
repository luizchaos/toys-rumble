#include "nw4r/ut.h"

namespace nw4r {
namespace ut {

PairFont::PairFont(Font* first, Font* second) : first_(first), second_(second), isAlternateInFirst_(true) {
    InitReaderFunc(first_->GetEncoding());
}

PairFont::~PairFont() {}

int PairFont::GetWidth() const {
    return Max(first_->GetWidth(), second_->GetWidth());
}

int PairFont::GetHeight() const {
    return Max(first_->GetHeight(), second_->GetHeight());
}

int PairFont::GetAscent() const {
    return first_->GetHeight() >= second_->GetHeight() ? first_->GetAscent() : second_->GetAscent();
}

int PairFont::GetDescent() const {
    return first_->GetHeight() >= second_->GetHeight() ? first_->GetDescent() : second_->GetDescent();
}

int PairFont::GetBaselinePos() const {
    return first_->GetHeight() >= second_->GetHeight() ? first_->GetBaselinePos() : second_->GetBaselinePos();
}

int PairFont::GetBaselinePos(u16 character) const {
    if (first_->HasGlyph(character)) {
        return first_->GetBaselinePos(character);
    } else if (second_->HasGlyph(character)) {
        return second_->GetBaselinePos(character);
    } else if (isAlternateInFirst_) {
        return first_->GetBaselinePos(character);
    } else {
        return second_->GetBaselinePos(character);
    }
}

int PairFont::GetCellHeight() const {
    return first_->GetHeight() >= second_->GetHeight() ? first_->GetCellHeight() : second_->GetCellHeight();
}

int PairFont::GetCellWidth() const {
    return first_->GetWidth() >= second_->GetWidth() ? first_->GetCellWidth() : second_->GetCellWidth();
}

int PairFont::GetMaxCharWidth() const {
    return Max(first_->GetMaxCharWidth(), second_->GetMaxCharWidth());
}

Font::Type PairFont::GetType() const {
    return TYPE_PAIR;
}

GXTexFmt PairFont::GetTextureFormat() const {
    return first_->GetTextureFormat();
}

int PairFont::GetLineFeed() const {
    return Max(first_->GetLineFeed(), second_->GetLineFeed());
}

CharWidths PairFont::GetDefaultCharWidths() const {
    if (first_->GetWidth() >= second_->GetWidth()) {
        return first_->GetDefaultCharWidths();
    } else {
        return second_->GetDefaultCharWidths();
    }
}

void PairFont::SetDefaultCharWidths(const CharWidths& widths) {
    first_->SetDefaultCharWidths(widths);
    second_->SetDefaultCharWidths(widths);
}

bool PairFont::SetAlternateChar(u16 character) {
    const bool isInFirst = first_->SetAlternateChar(character);
    const bool isInSecond = second_->SetAlternateChar(character);
    if (isInFirst) {
        isAlternateInFirst_ = true;
        return true;
    } else if (isInSecond) {
        isAlternateInFirst_ = false;
        return true;
    }
    return false;
}

void PairFont::SetLineFeed(int height) {
    if (first_->GetHeight() >= second_->GetHeight()) {
        first_->SetLineFeed(height);
    } else {
        second_->SetLineFeed(height);
    }
}

int PairFont::GetCharWidth(u16 character) const {
    if (first_->HasGlyph(character)) {
        return first_->GetCharWidth(character);
    } else if (second_->HasGlyph(character)) {
        return second_->GetCharWidth(character);
    } else if (isAlternateInFirst_) {
        return first_->GetCharWidth(character);
    } else {
        return second_->GetCharWidth(character);
    }
}

CharWidths PairFont::GetCharWidths(u16 character) const {
    if (first_->HasGlyph(character)) {
        return first_->GetCharWidths(character);
    } else if (second_->HasGlyph(character)) {
        return second_->GetCharWidths(character);
    } else if (isAlternateInFirst_) {
        return first_->GetCharWidths(character);
    } else {
        return second_->GetCharWidths(character);
    }
}

void PairFont::GetGlyph(Glyph* glyph, u16 character) const {
    if (first_->HasGlyph(character)) {
        first_->GetGlyph(glyph, character);
    } else if (second_->HasGlyph(character)) {
        second_->GetGlyph(glyph, character);
    } else if (isAlternateInFirst_) {
        first_->GetGlyph(glyph, character);
    } else {
        second_->GetGlyph(glyph, character);
    }
}

bool PairFont::HasGlyph(u16 character) const {
    return first_->HasGlyph(character) || second_->HasGlyph(character);
}

FontEncoding PairFont::GetEncoding() const {
    return first_->GetEncoding();
}

} // namespace ut
} // namespace nw4r
