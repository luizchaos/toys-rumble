#include "game/text/EncodingConverter.h"

// Sizes of the characters, in bytes
#define UNICODE_SIZE 2
#define SJIS_MAX_SIZE 2

void EncodingConverter::Init(nw4r::ut::FontEncoding from, nw4r::ut::FontEncoding to) {
    // By nw4r::ut::FontEncoding. The characters of the first two already are Unicode.
    static Function sToUnicode[] = {
        NULL,
        NULL,
        &EncodingConverter::SJISToUnicode,
        &EncodingConverter::CP1252ToUnicode,
    };
    toUnicode_ = sToUnicode[from];

    static Function sFromUnicode[] = {
        NULL,
        NULL,
        &EncodingConverter::UnicodeToSJIS,
        &EncodingConverter::UnicodeToCP1252,
    };
    fromUnicode_ = sFromUnicode[to];

    // Bug: with both conversions, only the first one is used, so the last case never happens
    if (!toUnicode_ && !fromUnicode_) {
        convert_ = &EncodingConverter::Keep;
    } else if (toUnicode_) {
        convert_ = toUnicode_;
    } else if (fromUnicode_) {
        convert_ = fromUnicode_;
    } else {
        convert_ = &EncodingConverter::ConvertTwice;
    }

    ENCInitContext(&from_);
    ENCSetExternalEncoding(&from_, sNames[from]);
    ENCSetAlternativeCharacter(&from_, ' ', ' ');
    ENCInitContext(&to_);
    ENCSetExternalEncoding(&to_, sNames[to]);
    ENCSetAlternativeCharacter(&to_, ' ', ' ');
}

const char* EncodingConverter::sNames[] = {"UTF-8", "UTF-16BE", "Shift_JIS", "windows-1252"};

u16 EncodingConverter::Keep(u16 character) {
    return character;
}

u16 EncodingConverter::ConvertTwice(u16 character) {
    return (this->*fromUnicode_)((this->*toUnicode_)(character));
}

u16 EncodingConverter::SJISToUnicode(u16 character) {
    u8 source[SJIS_MAX_SIZE];
    u16 result;
    s32 sourceSize;
    if ((0x8100 <= character && character <= 0x9F00) || (0xE000 <= character && character <= 0xFC00)) {
        source[0] = character >> 8;
        source[1] = character;
        sourceSize = 2;
    } else {
        source[0] = character;
        sourceSize = 1;
    }
    s32 resultSize = UNICODE_SIZE;
    ENCConvertToInternalEncoding(&from_, &result, &resultSize, source, &sourceSize);
    return result;
}

u16 EncodingConverter::CP1252ToUnicode(u16 character) {
    u16 result;
    u8 source = character;
    s32 resultSize = UNICODE_SIZE;
    s32 sourceSize = 1;
    ENCConvertToInternalEncoding(&from_, &result, &resultSize, &source, &sourceSize);
    return result;
}

u16 EncodingConverter::UnicodeToSJIS(u16 character) {
    u8 result[SJIS_MAX_SIZE];
    s32 resultSize = SJIS_MAX_SIZE;
    s32 sourceSize = UNICODE_SIZE;
    ENCConvertFromInternalEncoding(&to_, result, &resultSize, &character, &sourceSize);
    if (resultSize == 1) {
        return result[0];
    }
    return (result[0] << 8) | result[1];
}

u16 EncodingConverter::UnicodeToCP1252(u16 character) {
    u8 result;
    s32 resultSize = 1;
    s32 sourceSize = UNICODE_SIZE;
    ENCConvertFromInternalEncoding(&to_, &result, &resultSize, &character, &sourceSize);
    return result;
}
