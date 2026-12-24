#ifndef GAME_TEXT_ENCODINGCONVERTER_H
#define GAME_TEXT_ENCODINGCONVERTER_H

#include "nw4r/ut.h"
#include "revolution/enc.h"

// Converts single characters from one encoding to another
class EncodingConverter {
public:
    void Init(nw4r::ut::FontEncoding from, nw4r::ut::FontEncoding to);
    u16 Convert(u16 character) { return (this->*convert_)(character); }

private:
    typedef u16 (EncodingConverter::*Function)(u16 character);

    u16 Keep(u16 character);
    u16 ConvertTwice(u16 character);
    u16 SJISToUnicode(u16 character);
    u16 CP1252ToUnicode(u16 character);
    u16 UnicodeToSJIS(u16 character);
    u16 UnicodeToCP1252(u16 character);

    static const char* sNames[]; // By nw4r::ut::FontEncoding

    ENCContext from_;
    ENCContext to_;
    Function toUnicode_;
    Function fromUnicode_;
    Function convert_;
};

#endif
