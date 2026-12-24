#ifndef GAME_TEXT_CANYENCFONT_H
#define GAME_TEXT_CANYENCFONT_H

#include "game/text/EncodingConverter.h"
#include "nw4r/ut.h"

// Adds one to a variable while the object exists
template <typename T> class ScopedIncrement {
public:
    explicit ScopedIncrement(T& variable) : variable_(variable) { ++variable_; }
    ~ScopedIncrement() { --variable_; }

private:
    T& variable_;
};

// Makes a font accept characters of an encoding that is not its own
template <typename BaseFont> class CAnyEncFont : public BaseFont {
public:
    CAnyEncFont() : encoding_(nw4r::ut::FONT_ENCODING_UTF16), depth_(0) {}
    virtual ~CAnyEncFont() {}

    virtual bool SetAlternateChar(u16 character) {
        if (depth_ > 0) {
            return BaseFont::SetAlternateChar(character);
        }
        ScopedIncrement<int> inside(depth_);
        return BaseFont::SetAlternateChar(converter_.Convert(character));
    }

    virtual int GetCharWidth(u16 character) const {
        if (depth_ > 0) {
            return BaseFont::GetCharWidth(character);
        }
        ScopedIncrement<int> inside(depth_);
        return BaseFont::GetCharWidth(converter_.Convert(character));
    }

    virtual nw4r::ut::CharWidths GetCharWidths(u16 character) const {
        if (depth_ > 0) {
            return BaseFont::GetCharWidths(character);
        }
        ScopedIncrement<int> inside(depth_);
        return BaseFont::GetCharWidths(converter_.Convert(character));
    }

    virtual void GetGlyph(nw4r::ut::Glyph* glyph, u16 character) const {
        if (depth_ > 0) {
            BaseFont::GetGlyph(glyph, character);
            return;
        }
        ScopedIncrement<int> inside(depth_);
        BaseFont::GetGlyph(glyph, converter_.Convert(character));
    }

    virtual bool HasGlyph(u16 character) const {
        if (depth_ > 0) {
            return BaseFont::HasGlyph(character);
        }
        ScopedIncrement<int> inside(depth_);
        return BaseFont::HasGlyph(converter_.Convert(character));
    }

    virtual nw4r::ut::FontEncoding GetEncoding() const { return encoding_; }

    void SetEncoding(nw4r::ut::FontEncoding encoding) {
        encoding_ = encoding;
        this->InitReaderFunc(encoding_);
        converter_.Init(encoding_, BaseFont::GetEncoding());
    }

private:
    mutable EncodingConverter converter_;
    nw4r::ut::FontEncoding encoding_;
    // The functions of the base font call each other with characters that are already converted. Above zero, a call
    // comes from inside.
    mutable int depth_;
};

#endif
