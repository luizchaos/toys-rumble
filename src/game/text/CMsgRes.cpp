#include "game/text/CMsgRes.h"
#include "ctype.h"
#include "string.h"
#include "wchar.h"
#include "wctype.h"

// How to sort a character. The parts are from the most important one to the least important one.
#define KEY(category, group, letter, accent, style, width)                                                             \
    ((category) << 29 | (group) << 21 | (letter) << 13 | (accent) << 9 | (style) << 5 | (width) << 2)

#define CATEGORY_SYMBOL 1u
#define CATEGORY_PRIVATE 2u
#define CATEGORY_DIGIT 3u
#define CATEGORY_KANA 4u
#define CATEGORY_LATIN 5u
#define CATEGORY_GREEK 6u

enum Accent {
    PLAIN = 2,
    ACUTE,
    GRAVE,
    CIRCUMFLEX,
    DIAERESIS,
    TILDE,
    DIAERESIS_ACUTE,
    RING,
    CEDILLA,
    STROKE,
    VOICED,
    HALF_VOICED,
};

enum Style {
    NO_STYLE = 2,
    UPPER,
    FINAL, // The sigma at the end of a word
    LOWER,
    UPPER_PART, // Of a character that is sorted as two letters
    LOWER_PART,
    LONG_VOWEL,
    SMALL_KANA,
    KANA = 11,
};

enum Width {
    NORMAL_WIDTH = 2,
    FULL_WIDTH = 4,
};

enum KanaRow {
    ROW_A = 1,
    ROW_KA,
    ROW_SA,
    ROW_TA,
    ROW_NA,
    ROW_HA,
    ROW_MA,
    ROW_YA,
    ROW_RA,
    ROW_WA,
    ROW_N,
};

#define UNUSED(c) KEY(0u, (c) >> 8, (c) & 0xFF, PLAIN, NO_STYLE, NORMAL_WIDTH)
#define SYMBOL(c) KEY(CATEGORY_SYMBOL, (c) >> 8, (c) & 0xFF, PLAIN, NO_STYLE, NORMAL_WIDTH)
#define DIGIT(c) KEY(CATEGORY_DIGIT, 0, c, PLAIN, NO_STYLE, NORMAL_WIDTH)
#define LATIN(c, accent, style) KEY(CATEGORY_LATIN, 0, c, accent, style, NORMAL_WIDTH)
#define GREEK(c, accent, style) KEY(CATEGORY_GREEK, (c) >> 8, (c) & 0xFF, accent, style, NORMAL_WIDTH)
#define FULL_SYMBOL(c) KEY(CATEGORY_SYMBOL, 0, c, PLAIN, NO_STYLE, FULL_WIDTH)
#define FULL_DIGIT(c) KEY(CATEGORY_DIGIT, 0, c, PLAIN, NO_STYLE, FULL_WIDTH)
#define FULL_LATIN(c, style) KEY(CATEGORY_LATIN, 0, c, PLAIN, style, FULL_WIDTH)
#define KANA(row, vowel, accent, style) KEY(CATEGORY_KANA, row, vowel, accent, style, NORMAL_WIDTH)

// From 0x20
static const u32 ASCII_KEYS[] = {
    SYMBOL(' '), SYMBOL('!'), SYMBOL('"'), SYMBOL('#'), SYMBOL('$'), SYMBOL('%'), SYMBOL('&'), SYMBOL('\''),
    SYMBOL('('), SYMBOL(')'), SYMBOL('*'), SYMBOL('+'), SYMBOL(','), SYMBOL('-'), SYMBOL('.'), SYMBOL('/'),
    DIGIT('0'), DIGIT('1'), DIGIT('2'), DIGIT('3'), DIGIT('4'), DIGIT('5'), DIGIT('6'), DIGIT('7'), DIGIT('8'),
    DIGIT('9'), SYMBOL(':'), SYMBOL(';'), SYMBOL('<'), SYMBOL('='), SYMBOL('>'), SYMBOL('?'), SYMBOL('@'),
    LATIN('A', PLAIN, UPPER), LATIN('B', PLAIN, UPPER), LATIN('C', PLAIN, UPPER), LATIN('D', PLAIN, UPPER),
    LATIN('E', PLAIN, UPPER), LATIN('F', PLAIN, UPPER), LATIN('G', PLAIN, UPPER), LATIN('H', PLAIN, UPPER),
    LATIN('I', PLAIN, UPPER), LATIN('J', PLAIN, UPPER), LATIN('K', PLAIN, UPPER), LATIN('L', PLAIN, UPPER),
    LATIN('M', PLAIN, UPPER), LATIN('N', PLAIN, UPPER), LATIN('O', PLAIN, UPPER), LATIN('P', PLAIN, UPPER),
    LATIN('Q', PLAIN, UPPER), LATIN('R', PLAIN, UPPER), LATIN('S', PLAIN, UPPER), LATIN('T', PLAIN, UPPER),
    LATIN('U', PLAIN, UPPER), LATIN('V', PLAIN, UPPER), LATIN('W', PLAIN, UPPER), LATIN('X', PLAIN, UPPER),
    LATIN('Y', PLAIN, UPPER), LATIN('Z', PLAIN, UPPER), SYMBOL('['), SYMBOL('\\'), SYMBOL(']'), SYMBOL('^'),
    SYMBOL('_'), SYMBOL('`'), LATIN('A', PLAIN, LOWER), LATIN('B', PLAIN, LOWER), LATIN('C', PLAIN, LOWER),
    LATIN('D', PLAIN, LOWER), LATIN('E', PLAIN, LOWER), LATIN('F', PLAIN, LOWER), LATIN('G', PLAIN, LOWER),
    LATIN('H', PLAIN, LOWER), LATIN('I', PLAIN, LOWER), LATIN('J', PLAIN, LOWER), LATIN('K', PLAIN, LOWER),
    LATIN('L', PLAIN, LOWER), LATIN('M', PLAIN, LOWER), LATIN('N', PLAIN, LOWER), LATIN('O', PLAIN, LOWER),
    LATIN('P', PLAIN, LOWER), LATIN('Q', PLAIN, LOWER), LATIN('R', PLAIN, LOWER), LATIN('S', PLAIN, LOWER),
    LATIN('T', PLAIN, LOWER), LATIN('U', PLAIN, LOWER), LATIN('V', PLAIN, LOWER), LATIN('W', PLAIN, LOWER),
    LATIN('X', PLAIN, LOWER), LATIN('Y', PLAIN, LOWER), LATIN('Z', PLAIN, LOWER), SYMBOL('{'), SYMBOL('|'),
    SYMBOL('}'), SYMBOL('~'), UNUSED(0x007F),
};

// From 0xA0
static const u32 LATIN_KEYS[] = {
    SYMBOL(0x00A0), SYMBOL(0x00A1), SYMBOL(0x00A2), SYMBOL(0x00A3), SYMBOL(0x00A4), SYMBOL(0x00A5), SYMBOL(0x00A6),
    SYMBOL(0x00A7), SYMBOL(0x00A8), SYMBOL(0x00A9), SYMBOL(0x00AA), SYMBOL(0x00AB), SYMBOL(0x00AC), SYMBOL(0x00AD),
    SYMBOL(0x00AE), SYMBOL(0x00AF), SYMBOL(0x00B0), SYMBOL(0x00B1), SYMBOL(0x00B2), SYMBOL(0x00B3), SYMBOL(0x00B4),
    SYMBOL(0x00B5), SYMBOL(0x00B6), SYMBOL(0x00B7), SYMBOL(0x00B8), SYMBOL(0x00B9), SYMBOL(0x00BA), SYMBOL(0x00BB),
    SYMBOL(0x00BC), SYMBOL(0x00BD), SYMBOL(0x00BE), SYMBOL(0x00BF), LATIN('A', GRAVE, UPPER),
    LATIN('A', ACUTE, UPPER), LATIN('A', CIRCUMFLEX, UPPER), LATIN('A', TILDE, UPPER), LATIN('A', DIAERESIS, UPPER),
    LATIN('A', RING, UPPER), LATIN(0xC6, PLAIN, UPPER), LATIN('C', CEDILLA, UPPER), LATIN('E', GRAVE, UPPER),
    LATIN('E', ACUTE, UPPER), LATIN('E', CIRCUMFLEX, UPPER), LATIN('E', DIAERESIS, UPPER), LATIN('I', GRAVE, UPPER),
    LATIN('I', ACUTE, UPPER), LATIN('I', CIRCUMFLEX, UPPER), LATIN('I', DIAERESIS, UPPER), LATIN('D', STROKE, UPPER),
    LATIN('N', TILDE, UPPER), LATIN('O', GRAVE, UPPER), LATIN('O', ACUTE, UPPER), LATIN('O', CIRCUMFLEX, UPPER),
    LATIN('O', TILDE, UPPER), LATIN('O', DIAERESIS, UPPER), SYMBOL(0x00D7), LATIN('O', STROKE, UPPER),
    LATIN('U', GRAVE, UPPER), LATIN('U', ACUTE, UPPER), LATIN('U', CIRCUMFLEX, UPPER), LATIN('U', DIAERESIS, UPPER),
    LATIN('Y', ACUTE, UPPER), LATIN(0xDE, PLAIN, UPPER), LATIN(0xDF, PLAIN, LOWER), LATIN('A', GRAVE, LOWER),
    LATIN('A', ACUTE, LOWER), LATIN('A', CIRCUMFLEX, LOWER), LATIN('A', TILDE, LOWER), LATIN('A', DIAERESIS, LOWER),
    LATIN('A', RING, LOWER), LATIN(0xC6, PLAIN, LOWER), LATIN('C', CEDILLA, LOWER), LATIN('E', GRAVE, LOWER),
    LATIN('E', ACUTE, LOWER), LATIN('E', CIRCUMFLEX, LOWER), LATIN('E', DIAERESIS, LOWER), LATIN('I', GRAVE, LOWER),
    LATIN('I', ACUTE, LOWER), LATIN('I', CIRCUMFLEX, LOWER), LATIN('I', DIAERESIS, LOWER), LATIN('D', STROKE, LOWER),
    LATIN('N', TILDE, LOWER), LATIN('O', GRAVE, LOWER), LATIN('O', ACUTE, LOWER), LATIN('O', CIRCUMFLEX, LOWER),
    LATIN('O', TILDE, LOWER), LATIN('O', DIAERESIS, LOWER), SYMBOL(0x00F7), LATIN('O', STROKE, LOWER),
    LATIN('U', GRAVE, LOWER), LATIN('U', ACUTE, LOWER), LATIN('U', CIRCUMFLEX, LOWER), LATIN('U', DIAERESIS, LOWER),
    LATIN('Y', ACUTE, LOWER), LATIN(0xDE, PLAIN, LOWER), LATIN('Y', DIAERESIS, LOWER),
};

// From 0x380
static const u32 GREEK_KEYS[] = {
    UNUSED(0x0380), UNUSED(0x0381), UNUSED(0x0382), UNUSED(0x0383), SYMBOL(0x0384), SYMBOL(0x0385),
    GREEK(0x0391, ACUTE, UPPER), SYMBOL(0x0387), GREEK(0x0395, ACUTE, UPPER), GREEK(0x0397, ACUTE, UPPER),
    GREEK(0x0399, ACUTE, UPPER), UNUSED(0x038B), GREEK(0x039F, ACUTE, UPPER), UNUSED(0x038D),
    GREEK(0x03A5, ACUTE, UPPER), GREEK(0x03A9, ACUTE, UPPER), GREEK(0x0399, DIAERESIS_ACUTE, LOWER),
    GREEK(0x0391, PLAIN, UPPER), GREEK(0x0392, PLAIN, UPPER), GREEK(0x0393, PLAIN, UPPER),
    GREEK(0x0394, PLAIN, UPPER), GREEK(0x0395, PLAIN, UPPER), GREEK(0x0396, PLAIN, UPPER),
    GREEK(0x0397, PLAIN, UPPER), GREEK(0x0398, PLAIN, UPPER), GREEK(0x0399, PLAIN, UPPER),
    GREEK(0x039A, PLAIN, UPPER), GREEK(0x039B, PLAIN, UPPER), GREEK(0x039C, PLAIN, UPPER),
    GREEK(0x039D, PLAIN, UPPER), GREEK(0x039E, PLAIN, UPPER), GREEK(0x039F, PLAIN, UPPER),
    GREEK(0x03A0, PLAIN, UPPER), GREEK(0x03A1, PLAIN, UPPER), UNUSED(0x03A2), GREEK(0x03A3, PLAIN, UPPER),
    GREEK(0x03A4, PLAIN, UPPER), GREEK(0x03A5, PLAIN, UPPER), GREEK(0x03A6, PLAIN, UPPER),
    GREEK(0x03A7, PLAIN, UPPER), GREEK(0x03A8, PLAIN, UPPER), GREEK(0x03A9, PLAIN, UPPER),
    GREEK(0x0399, DIAERESIS, UPPER), GREEK(0x03A5, DIAERESIS, UPPER), GREEK(0x0391, ACUTE, LOWER),
    GREEK(0x0395, ACUTE, LOWER), GREEK(0x0397, ACUTE, LOWER), GREEK(0x0399, ACUTE, LOWER),
    GREEK(0x03A5, DIAERESIS_ACUTE, LOWER), GREEK(0x0391, PLAIN, LOWER), GREEK(0x0392, PLAIN, LOWER),
    GREEK(0x0393, PLAIN, LOWER), GREEK(0x0394, PLAIN, LOWER), GREEK(0x0395, PLAIN, LOWER),
    GREEK(0x0396, PLAIN, LOWER), GREEK(0x0397, PLAIN, LOWER), GREEK(0x0398, PLAIN, LOWER),
    GREEK(0x0399, PLAIN, LOWER), GREEK(0x039A, PLAIN, LOWER), GREEK(0x039B, PLAIN, LOWER),
    GREEK(0x039C, PLAIN, LOWER), GREEK(0x039D, PLAIN, LOWER), GREEK(0x039E, PLAIN, LOWER),
    GREEK(0x039F, PLAIN, LOWER), GREEK(0x03A0, PLAIN, LOWER), GREEK(0x03A1, PLAIN, LOWER),
    GREEK(0x03A3, PLAIN, FINAL), GREEK(0x03A3, PLAIN, LOWER), GREEK(0x03A4, PLAIN, LOWER),
    GREEK(0x03A5, PLAIN, LOWER), GREEK(0x03A6, PLAIN, LOWER), GREEK(0x03A7, PLAIN, LOWER),
    GREEK(0x03A8, PLAIN, LOWER), GREEK(0x03A9, PLAIN, LOWER), GREEK(0x0399, DIAERESIS, LOWER),
    GREEK(0x03A5, DIAERESIS, LOWER), GREEK(0x039F, ACUTE, LOWER), GREEK(0x03A5, ACUTE, LOWER),
    GREEK(0x03A9, ACUTE, LOWER), UNUSED(0x03CF),
};

// From 0xFF01
static const u32 FULL_WIDTH_KEYS[] = {
    FULL_SYMBOL('!'), FULL_SYMBOL('"'), FULL_SYMBOL('#'), FULL_SYMBOL('$'), FULL_SYMBOL('%'), FULL_SYMBOL('&'),
    FULL_SYMBOL('\''), FULL_SYMBOL('('), FULL_SYMBOL(')'), FULL_SYMBOL('*'), FULL_SYMBOL('+'), FULL_SYMBOL(','),
    FULL_SYMBOL('-'), FULL_SYMBOL('.'), FULL_SYMBOL('/'), FULL_DIGIT('0'), FULL_DIGIT('1'), FULL_DIGIT('2'),
    FULL_DIGIT('3'), FULL_DIGIT('4'), FULL_DIGIT('5'), FULL_DIGIT('6'), FULL_DIGIT('7'), FULL_DIGIT('8'),
    FULL_DIGIT('9'), FULL_SYMBOL(':'), FULL_SYMBOL(';'), FULL_SYMBOL('<'), FULL_SYMBOL('='), FULL_SYMBOL('>'),
    FULL_SYMBOL('?'), FULL_SYMBOL('@'), FULL_LATIN('A', UPPER), FULL_LATIN('B', UPPER), FULL_LATIN('C', UPPER),
    FULL_LATIN('D', UPPER), FULL_LATIN('E', UPPER), FULL_LATIN('F', UPPER), FULL_LATIN('G', UPPER),
    FULL_LATIN('H', UPPER), FULL_LATIN('I', UPPER), FULL_LATIN('J', UPPER), FULL_LATIN('K', UPPER),
    FULL_LATIN('L', UPPER), FULL_LATIN('M', UPPER), FULL_LATIN('N', UPPER), FULL_LATIN('O', UPPER),
    FULL_LATIN('P', UPPER), FULL_LATIN('Q', UPPER), FULL_LATIN('R', UPPER), FULL_LATIN('S', UPPER),
    FULL_LATIN('T', UPPER), FULL_LATIN('U', UPPER), FULL_LATIN('V', UPPER), FULL_LATIN('W', UPPER),
    FULL_LATIN('X', UPPER), FULL_LATIN('Y', UPPER), FULL_LATIN('Z', UPPER), FULL_SYMBOL('['), FULL_SYMBOL('\\'),
    FULL_SYMBOL(']'), FULL_SYMBOL('^'), FULL_SYMBOL('_'), FULL_SYMBOL('`'), FULL_LATIN('A', LOWER),
    FULL_LATIN('B', LOWER), FULL_LATIN('C', LOWER), FULL_LATIN('D', LOWER), FULL_LATIN('E', LOWER),
    FULL_LATIN('F', LOWER), FULL_LATIN('G', LOWER), FULL_LATIN('H', LOWER), FULL_LATIN('I', LOWER),
    FULL_LATIN('J', LOWER), FULL_LATIN('K', LOWER), FULL_LATIN('L', LOWER), FULL_LATIN('M', LOWER),
    FULL_LATIN('N', LOWER), FULL_LATIN('O', LOWER), FULL_LATIN('P', LOWER), FULL_LATIN('Q', LOWER),
    FULL_LATIN('R', LOWER), FULL_LATIN('S', LOWER), FULL_LATIN('T', LOWER), FULL_LATIN('U', LOWER),
    FULL_LATIN('V', LOWER), FULL_LATIN('W', LOWER), FULL_LATIN('X', LOWER), FULL_LATIN('Y', LOWER),
    FULL_LATIN('Z', LOWER), FULL_SYMBOL('{'), FULL_SYMBOL('|'), FULL_SYMBOL('}'), FULL_SYMBOL('~'),
};

// From 0x3041 (hiragana) or 0x30A1 (katakana)
static const u32 KANA_KEYS[] = {
    KANA(ROW_A, 1, PLAIN, SMALL_KANA), KANA(ROW_A, 1, PLAIN, KANA), KANA(ROW_A, 2, PLAIN, SMALL_KANA),
    KANA(ROW_A, 2, PLAIN, KANA), KANA(ROW_A, 3, PLAIN, SMALL_KANA), KANA(ROW_A, 3, PLAIN, KANA),
    KANA(ROW_A, 4, PLAIN, SMALL_KANA), KANA(ROW_A, 4, PLAIN, KANA), KANA(ROW_A, 5, PLAIN, SMALL_KANA),
    KANA(ROW_A, 5, PLAIN, KANA), KANA(ROW_KA, 1, PLAIN, KANA), KANA(ROW_KA, 1, VOICED, KANA),
    KANA(ROW_KA, 2, PLAIN, KANA), KANA(ROW_KA, 2, VOICED, KANA), KANA(ROW_KA, 3, PLAIN, KANA),
    KANA(ROW_KA, 3, VOICED, KANA), KANA(ROW_KA, 4, PLAIN, KANA), KANA(ROW_KA, 4, VOICED, KANA),
    KANA(ROW_KA, 5, PLAIN, KANA), KANA(ROW_KA, 5, VOICED, KANA), KANA(ROW_SA, 1, PLAIN, KANA),
    KANA(ROW_SA, 1, VOICED, KANA), KANA(ROW_SA, 2, PLAIN, KANA), KANA(ROW_SA, 2, VOICED, KANA),
    KANA(ROW_SA, 3, PLAIN, KANA), KANA(ROW_SA, 3, VOICED, KANA), KANA(ROW_SA, 4, PLAIN, KANA),
    KANA(ROW_SA, 4, VOICED, KANA), KANA(ROW_SA, 5, PLAIN, KANA), KANA(ROW_SA, 5, VOICED, KANA),
    KANA(ROW_TA, 1, PLAIN, KANA), KANA(ROW_TA, 1, VOICED, KANA), KANA(ROW_TA, 2, PLAIN, KANA),
    KANA(ROW_TA, 2, VOICED, KANA), KANA(ROW_TA, 3, PLAIN, SMALL_KANA), KANA(ROW_TA, 3, PLAIN, KANA),
    KANA(ROW_TA, 3, VOICED, KANA), KANA(ROW_TA, 4, PLAIN, KANA), KANA(ROW_TA, 4, VOICED, KANA),
    KANA(ROW_TA, 5, PLAIN, KANA), KANA(ROW_TA, 5, VOICED, KANA), KANA(ROW_NA, 1, PLAIN, KANA),
    KANA(ROW_NA, 2, PLAIN, KANA), KANA(ROW_NA, 3, PLAIN, KANA), KANA(ROW_NA, 4, PLAIN, KANA),
    KANA(ROW_NA, 5, PLAIN, KANA), KANA(ROW_HA, 1, PLAIN, KANA), KANA(ROW_HA, 1, VOICED, KANA),
    KANA(ROW_HA, 1, HALF_VOICED, KANA), KANA(ROW_HA, 2, PLAIN, KANA), KANA(ROW_HA, 2, VOICED, KANA),
    KANA(ROW_HA, 2, HALF_VOICED, KANA), KANA(ROW_HA, 3, PLAIN, KANA), KANA(ROW_HA, 3, VOICED, KANA),
    KANA(ROW_HA, 3, HALF_VOICED, KANA), KANA(ROW_HA, 4, PLAIN, KANA), KANA(ROW_HA, 4, VOICED, KANA),
    KANA(ROW_HA, 4, HALF_VOICED, KANA), KANA(ROW_HA, 5, PLAIN, KANA), KANA(ROW_HA, 5, VOICED, KANA),
    KANA(ROW_HA, 5, HALF_VOICED, KANA), KANA(ROW_MA, 1, PLAIN, KANA), KANA(ROW_MA, 2, PLAIN, KANA),
    KANA(ROW_MA, 3, PLAIN, KANA), KANA(ROW_MA, 4, PLAIN, KANA), KANA(ROW_MA, 5, PLAIN, KANA),
    KANA(ROW_YA, 1, PLAIN, SMALL_KANA), KANA(ROW_YA, 1, PLAIN, KANA), KANA(ROW_YA, 3, PLAIN, SMALL_KANA),
    KANA(ROW_YA, 3, PLAIN, KANA), KANA(ROW_YA, 5, PLAIN, SMALL_KANA), KANA(ROW_YA, 5, PLAIN, KANA),
    KANA(ROW_RA, 1, PLAIN, KANA), KANA(ROW_RA, 2, PLAIN, KANA), KANA(ROW_RA, 3, PLAIN, KANA),
    KANA(ROW_RA, 4, PLAIN, KANA), KANA(ROW_RA, 5, PLAIN, KANA), KANA(ROW_WA, 1, PLAIN, SMALL_KANA),
    KANA(ROW_WA, 1, PLAIN, KANA), KANA(ROW_WA, 2, PLAIN, KANA), KANA(ROW_WA, 4, PLAIN, KANA),
    KANA(ROW_WA, 5, PLAIN, KANA), KANA(ROW_N, 6, PLAIN, KANA), KANA(ROW_A, 3, VOICED, KANA),
    KANA(ROW_KA, 1, PLAIN, SMALL_KANA), KANA(ROW_KA, 4, PLAIN, SMALL_KANA), KANA(ROW_WA, 1, VOICED, KANA),
    KANA(ROW_WA, 2, VOICED, KANA), KANA(ROW_WA, 4, VOICED, KANA), KANA(ROW_WA, 5, VOICED, KANA),
};

enum OtherKey {
    KEY_UPPER_A,
    KEY_UPPER_E,
    KEY_UPPER_O,
    KEY_LOWER_A,
    KEY_LOWER_E,
    KEY_LOWER_O,
    KEY_LOWER_S,
    KEY_UPPER_Y_DIAERESIS,
};

static const u32 OTHER_KEYS[] = {
    LATIN('A', PLAIN, UPPER_PART), LATIN('E', PLAIN, UPPER_PART), LATIN('O', PLAIN, UPPER_PART),
    LATIN('A', PLAIN, LOWER_PART), LATIN('E', PLAIN, LOWER_PART), LATIN('O', PLAIN, LOWER_PART),
    LATIN('S', PLAIN, LOWER_PART), LATIN('Y', DIAERESIS, UPPER),
};

CMsgRes::CMsgRes(void* file, bool convertEscapes) : header_(NULL), info_(NULL), text_(NULL), strings_(NULL) {
    file_ = file;
    FindBlocks();
    if (convertEscapes) {
        if (header_->encoding == ENCODING_UTF16) {
            ConvertWideEscapes();
        } else {
            ConvertEscapes();
        }
    }
}

CMsgRes::~CMsgRes() {}

static inline bool IsSjisLeadByte(u8 c) {
    return (c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC);
}

void CMsgRes::ConvertEscapes() {
    if (header_->encoding == ENCODING_UTF16) {
        return;
    }

    char c;
    int digit;
    bool isSjis = header_->encoding == ENCODING_SJIS;
    char* in = reinterpret_cast<char*>(text_ + 1);
    char* out = reinterpret_cast<char*>(text_ + 1);
    char* end = reinterpret_cast<char*>(text_) + text_->size;
    bool isSecondByte = false;

    while (in < end) {
        if (isSecondByte) {
            isSecondByte = false;
            *out++ = *in++;
            continue;
        }

        c = *in;
        if (c == '\\') {
            signed char escape = in[1];
            in += 2;
            switch (escape) {
                case 'r':
                    *out++ = '\r';
                    break;
                case 'f':
                    *out++ = '\f';
                    break;
                case 'x': {
                    int value;
                    int i = 0;
                    for (value = 0; i < 2 && isxdigit(digit = *in); ++in, ++i) {
                        value = (value << 4) | (isdigit(digit) ? digit - '0' : tolower(digit) - 'a' + 10);
                    }
                    *out++ = value;
                    break;
                }
                default:
                    *out++ = escape;
                    break;
            }
        } else if (c == '\0') {
            // The next message stays where it was
            isSecondByte = false;
            *out = '\0';
            ++in;
            out = in;
        } else {
            if (isSjis) {
                isSecondByte = IsSjisLeadByte(c);
            }
            *out++ = *in++;
        }
    }
}

void CMsgRes::ConvertWideEscapes() {
    if (header_->encoding != ENCODING_UTF16) {
        return;
    }

    wchar_t* in = reinterpret_cast<wchar_t*>(text_ + 1);
    wchar_t* out = reinterpret_cast<wchar_t*>(text_ + 1);
    wchar_t* end = reinterpret_cast<wchar_t*>(reinterpret_cast<u8*>(text_) + text_->size);

    while (in < end) {
        wchar_t c = *in;
        if (c == L'\\') {
            wchar_t escape = in[1];
            in += 2;
            switch (escape) {
                case L'r':
                    *out++ = L'\r';
                    break;
                case L'f':
                    *out++ = L'\f';
                    break;
                case L'x': {
                    int value = 0;
                    for (int i = 0; i < 2 && iswxdigit(*in); ++in, ++i) {
                        value = (value << 4) | (iswdigit(*in) ? *in - L'0' : towlower(*in) - L'a' + 10);
                    }
                    *out++ = value;
                    break;
                }
                case L'u': {
                    int value = 0;
                    for (int i = 0; i < 4 && iswxdigit(*in); ++in, ++i) {
                        value = (value << 4) | (iswdigit(*in) ? *in - L'0' : towlower(*in) - L'a' + 10);
                    }
                    *out++ = value;
                    break;
                }
                default:
                    *out++ = escape;
                    break;
            }
        } else if (c == L'\0') {
            *out = L'\0';
            ++in;
            out = in;
        } else {
            *out++ = c;
            ++in;
        }
    }
}

void CMsgRes::FindBlocks() {
    if (info_ != NULL) {
        return;
    }

    u8* position = static_cast<u8*>(file_);
    if (position == NULL) {
        return;
    }
    header_ = reinterpret_cast<Header*>(position);
    int size = header_->fileSize;
    position += sizeof(Header);
    size -= sizeof(Header);

    while (size > 0) {
        Block* block = reinterpret_cast<Block*>(position);
        if (memcmp(block->type, "INF1", sizeof(block->type)) == 0) {
            info_ = static_cast<InfoBlock*>(block);
        } else if (memcmp(block->type, "DAT1", sizeof(block->type)) == 0) {
            text_ = block;
        } else if (memcmp(block->type, "STR1", sizeof(block->type)) == 0) {
            strings_ = block;
        }
        size -= block->size;
        position += block->size;
    }
}

int CMsgRes::GetGroupId() const {
    if (info_ != NULL) {
        return info_->groupId;
    }
    return -1;
}

const wchar_t* CMsgRes::GetMessage(int index) const {
    return reinterpret_cast<const wchar_t*>(reinterpret_cast<u8*>(text_ + 1) + info_->messages[index].offset);
}

namespace {

union SortKey {
    struct {
        u32 category : 3;
        u32 group : 8;
        u32 letter : 8;
        u32 accent : 4;
        u32 style : 4;
        u32 width : 3;
    };
    u32 value;

    void Clear() { memset(this, 0, sizeof(*this)); }

    void Set(u32 newCategory, u32 newGroup, u32 newLetter, u32 newStyle = NO_STYLE) {
        Clear();
        category = newCategory;
        group = newGroup;
        letter = newLetter;
        accent = PLAIN;
        style = newStyle;
        width = NORMAL_WIDTH;
    }

    int Compare(const SortKey& other) const {
        if (category != other.category) {
            return category - other.category;
        }
        if (group != other.group) {
            return group - other.group;
        }
        if (letter != other.letter) {
            return letter - other.letter;
        }
        if (accent != other.accent) {
            return accent - other.accent;
        }
        if (style != other.style) {
            return style - other.style;
        }
        if (width != other.width) {
            return width - other.width;
        }
        return 0;
    }
};

// Repeats the vowel of the character before it
inline void SetLongVowelKey(SortKey& key, wchar_t c) {
    if (key.category == CATEGORY_KANA) {
        u32 category = key.category;
        u32 vowel = key.letter;
        u32 row = key.group == ROW_N ? ROW_N : ROW_A;
        key.Set(category, row, vowel, LONG_VOWEL);
    } else {
        key.Set(CATEGORY_SYMBOL, c >> 8, c);
    }
}

inline void SetCharacterKey(SortKey& key, wchar_t c) {
    if (0x20 <= c && c < 0x7F) {
        key.value = ASCII_KEYS[c - 0x20];
        return;
    }
    if (0xA0 <= c && c < 0x100) {
        key.value = LATIN_KEYS[c - 0xA0];
        return;
    }
    if (0x3041 <= c && c < 0x3094) {
        key.value = KANA_KEYS[c - 0x3041];
        return;
    }
    if (0x30A1 <= c && c < 0x30F7) {
        key.value = KANA_KEYS[c - 0x30A1];
        return;
    }
    if (0x380 <= c && c < 0x3D0) {
        key.value = GREEK_KEYS[c - 0x380];
        return;
    }
    if (0xE000 <= c && c < 0xE070) {
        key.Set(CATEGORY_PRIVATE, c >> 8, c);
        return;
    }
    if (0xFF01 <= c && c < 0xFF5F) {
        key.value = FULL_WIDTH_KEYS[c - 0xFF01];
        return;
    }
    key.Set(CATEGORY_SYMBOL, c >> 8, c);
}

} // namespace

// Writes at most `maxCount` keys, and returns how many the whole text has. A zero key marks the end.
int MakeSortKeys(SortKey* keys, const wchar_t* text, int maxCount) {
    int count = 0;
    SortKey key;
    key.Set(0, 0, 0);
    wchar_t c;
    bool isSecondLetter = false; // Of a character like AE

    while (isSecondLetter || (c = *text++) != L'\0') {
        switch (c) {
            case 0x30FC:
                SetLongVowelKey(key, c);
                break;
            case 0xC6: // AE
                key.value = isSecondLetter ? OTHER_KEYS[KEY_UPPER_E] : OTHER_KEYS[KEY_UPPER_A];
                isSecondLetter = !isSecondLetter;
                break;
            case 0xE6: // ae
                key.value = isSecondLetter ? OTHER_KEYS[KEY_LOWER_E] : OTHER_KEYS[KEY_LOWER_A];
                isSecondLetter = !isSecondLetter;
                break;
            case 0x152: // OE
                key.value = isSecondLetter ? OTHER_KEYS[KEY_UPPER_E] : OTHER_KEYS[KEY_UPPER_O];
                isSecondLetter = !isSecondLetter;
                break;
            case 0x153: // oe
                key.value = isSecondLetter ? OTHER_KEYS[KEY_LOWER_E] : OTHER_KEYS[KEY_LOWER_O];
                isSecondLetter = !isSecondLetter;
                break;
            case 0xDF: // ss
                key.value = OTHER_KEYS[KEY_LOWER_S];
                isSecondLetter = !isSecondLetter;
                break;
            case 0x178:
                key.value = OTHER_KEYS[KEY_UPPER_Y_DIAERESIS];
                break;
            default:
                SetCharacterKey(key, c);
                break;
        }

        if (maxCount != 0) {
            *keys++ = key;
            --maxCount;
        }
        ++count;
    }

    if (maxCount != 0) {
        key.Clear();
        *keys = key;
    }
    return count;
}

#define SORT_LEVEL_LETTER 1
#define SORT_LEVEL_ACCENT 2
#define SORT_LEVEL_STYLE 3
#define SORT_LEVEL_WIDTH 4

int CompareSortKeys(const SortKey* a, const SortKey* b, int level) {
    SortKey end;
    end.Clear();

    switch (level) {
        case SORT_LEVEL_LETTER: {
            SortKey keyA = *a++;
            SortKey keyB = *b++;
            while (keyA.category == keyB.category && keyA.group == keyB.group && keyA.letter == keyB.letter) {
                if (keyA.Compare(end) == 0) {
                    return 0;
                }
                keyA = *a++;
                keyB = *b++;
            }
            return keyA.Compare(keyB);
        }
        case SORT_LEVEL_ACCENT: {
            SortKey keyA = *a++;
            SortKey keyB = *b++;
            while (keyA.accent == keyB.accent) {
                if (keyA.Compare(end) == 0) {
                    return 0;
                }
                keyA = *a++;
                keyB = *b++;
            }
            return keyA.accent - keyB.accent;
        }
        case SORT_LEVEL_STYLE: {
            SortKey keyA = *a++;
            SortKey keyB = *b++;
            while (keyA.style == keyB.style) {
                if (keyA.Compare(end) == 0) {
                    return 0;
                }
                keyA = *a++;
                keyB = *b++;
            }
            return keyA.style - keyB.style;
        }
        case SORT_LEVEL_WIDTH: {
            SortKey keyA = *a++;
            SortKey keyB = *b++;
            while (keyA.width == keyB.width) {
                if (keyA.Compare(end) == 0) {
                    return 0;
                }
                keyA = *a++;
                keyB = *b++;
            }
            return keyA.width - keyB.width;
        }
    }
    return 0;
}

int CompareText(const wchar_t* a, const wchar_t* b) {
    int countA = MakeSortKeys(NULL, a, 0) + 1;
    int countB = MakeSortKeys(NULL, b, 0) + 1;
    SortKey* keysA = new SortKey[countA];
    SortKey* keysB = new SortKey[countB];
    MakeSortKeys(keysA, a, countA);
    MakeSortKeys(keysB, b, countB);

    int result = CompareSortKeys(keysA, keysB, SORT_LEVEL_LETTER);
    if (result == 0) {
        result = CompareSortKeys(keysA, keysB, SORT_LEVEL_ACCENT);
        if (result == 0) {
            result = CompareSortKeys(keysA, keysB, SORT_LEVEL_STYLE);
            if (result == 0) {
                result = wcscmp(a, b);
            }
        }
    }

    delete[] keysA;
    delete[] keysB;
    return result;
}

static int sTextLocale = TEXT_LOCALE_JAPAN;

// From 0xC0
static const wchar_t* sUpperLatin =
    L"\x00C0\x00C1\x00C2\x00C3\x00C4\x00C5\x00C6\x00C7\x00C8\x00C9\x00CA\x00CB\x00CC\x00CD\x00CE\x00CF"
    L"\x00D0\x00D1\x00D2\x00D3\x00D4\x00D5\x00D6\x00D7\x00D8\x00D9\x00DA\x00DB\x00DC\x00DD\x00DE\x00DF"
    L"\x00C0\x00C1\x00C2\x00C3\x00C4\x00C5\x00C6\x00C7\x00C8\x00C9\x00CA\x00CB\x00CC\x00CD\x00CE\x00CF"
    L"\x00D0\x00D1\x00D2\x00D3\x00D4\x00D5\x00D6\x00F7\x00D8\x00D9\x00DA\x00DB\x00DC\x00DD\x00DE\x0178";
static const wchar_t* sLowerLatin =
    L"\x00E0\x00E1\x00E2\x00E3\x00E4\x00E5\x00E6\x00E7\x00E8\x00E9\x00EA\x00EB\x00EC\x00ED\x00EE\x00EF"
    L"\x00F0\x00F1\x00F2\x00F3\x00F4\x00F5\x00F6\x00D7\x00F8\x00F9\x00FA\x00FB\x00FC\x00FD\x00FE\x00DF"
    L"\x00E0\x00E1\x00E2\x00E3\x00E4\x00E5\x00E6\x00E7\x00E8\x00E9\x00EA\x00EB\x00EC\x00ED\x00EE\x00EF"
    L"\x00F0\x00F1\x00F2\x00F3\x00F4\x00F5\x00F6\x00F7\x00F8\x00F9\x00FA\x00FB\x00FC\x00FD\x00FE\x00FF";

// From 0x100
static const wchar_t* sUpperLatinExtended =
    L"\x0100\x0100\x0102\x0102\x0104\x0104\x0106\x0106\x0108\x0108\x010A\x010A\x010C\x010C\x010E\x010E"
    L"\x0110\x0110\x0112\x0112\x0114\x0114\x0116\x0116\x0118\x0118\x011A\x011A\x011C\x011C\x011E\x011E"
    L"\x0120\x0120\x0122\x0122\x0124\x0124\x0126\x0126\x0128\x0128\x012A\x012A\x012C\x012C\x012E\x012E"
    L"\x0130\x0130\x0132\x0132\x0134\x0134\x0136\x0136\x0138\x0139\x0139\x013B\x013B\x013D\x013D\x013F"
    L"\x013F\x0141\x0141\x0143\x0143\x0145\x0145\x0147\x0147\x0149\x014A\x014A\x014C\x014C\x014E\x014E"
    L"\x0150\x0150\x0152\x0152\x0154\x0154\x0156\x0156\x0158\x0158\x015A\x015A\x015C\x015C\x015E\x015E"
    L"\x0160\x0160\x0162\x0162\x0164\x0164\x0166\x0166\x0168\x0168\x016A\x016A\x016C\x016C\x016E\x016E"
    L"\x0170\x0170\x0172\x0172\x0174\x0174\x0176\x0176\x0178\x0179\x0179\x017B\x017B\x017D\x017D\x017F";
static const wchar_t* sLowerLatinExtended =
    L"\x0101\x0101\x0103\x0103\x0105\x0105\x0107\x0107\x0109\x0109\x010B\x010B\x010D\x010D\x010F\x010F"
    L"\x0111\x0111\x0113\x0113\x0115\x0115\x0117\x0117\x0119\x0119\x011B\x011B\x011D\x011D\x011F\x011F"
    L"\x0121\x0121\x0123\x0123\x0125\x0125\x0127\x0127\x0129\x0129\x012B\x012B\x012D\x012D\x012F\x012F"
    L"\x0131\x0131\x0133\x0133\x0135\x0135\x0137\x0137\x0138\x013A\x013A\x013C\x013C\x013E\x013E\x0140"
    L"\x0140\x0142\x0142\x0144\x0144\x0146\x0146\x0148\x0148\x0149\x014B\x014B\x014D\x014D\x014F\x014F"
    L"\x0151\x0151\x0153\x0153\x0155\x0155\x0157\x0157\x0159\x0159\x015B\x015B\x015D\x015D\x015F\x015F"
    L"\x0161\x0161\x0163\x0163\x0165\x0165\x0167\x0167\x0169\x0169\x016B\x016B\x016D\x016D\x016F\x016F"
    L"\x0171\x0171\x0173\x0173\x0175\x0175\x0177\x0177\x00FF\x017A\x017A\x017C\x017C\x017E\x017E\x017F";

// From 0x380
static const wchar_t* sUpperGreek =
    L"\x0380\x0381\x0382\x0383\x0384\x0385\x0386\x0387\x0388\x0389\x038A\x038B\x038C\x038D\x038E\x038F"
    L"\x03AA\x0391\x0392\x0393\x0394\x0395\x0396\x0397\x0398\x0399\x039A\x039B\x039C\x039D\x039E\x039F"
    L"\x03A0\x03A1\x03A2\x03A3\x03A4\x03A5\x03A6\x03A7\x03A8\x03A9\x03AA\x03AB\x0386\x0388\x0389\x038A"
    L"\x03AB\x0391\x0392\x0393\x0394\x0395\x0396\x0397\x0398\x0399\x039A\x039B\x039C\x039D\x039E\x039F"
    L"\x03A0\x03A1\x03A3\x03A3\x03A4\x03A5\x03A6\x03A7\x03A8\x03A9\x03AA\x03AB\x038C\x038E\x038F\x03CF";
static const wchar_t* sLowerGreek =
    L"\x0380\x0381\x0382\x0383\x0384\x0385\x03AC\x0387\x03AD\x03AE\x03AF\x038B\x03CC\x038D\x03CD\x03CE"
    L"\x0390\x03B1\x03B2\x03B3\x03B4\x03B5\x03B6\x03B7\x03B8\x03B9\x03BA\x03BB\x03BC\x03BD\x03BE\x03BF"
    L"\x03C0\x03C1\x03A2\x03C3\x03C4\x03C5\x03C6\x03C7\x03C8\x03C9\x03CA\x03CB\x03AC\x03AD\x03AE\x03AF"
    L"\x03B0\x03B1\x03B2\x03B3\x03B4\x03B5\x03B6\x03B7\x03B8\x03B9\x03BA\x03BB\x03BC\x03BD\x03BE\x03BF"
    L"\x03C0\x03C1\x03C2\x03C3\x03C4\x03C5\x03C6\x03C7\x03C8\x03C9\x03CA\x03CB\x03CC\x03CD\x03CE\x03CF";

void SetTextLocale(int locale) {
    sTextLocale = locale;
}

wchar_t ConvertCase(wchar_t c, int letterCase) {
    switch (letterCase) {
        case LETTER_CASE_UPPER:
            if (c < 0x80) {
                return _current_locale.ctype->wideUpperMap[c];
            }
            if (0xC0 <= c && c < 0x100) {
                return sUpperLatin[c - 0xC0];
            }
            if (0x100 <= c && c < 0x180) {
                return sUpperLatinExtended[c - 0x100];
            }
            if (0x380 <= c && c < 0x3D0) {
                return sUpperGreek[c - 0x380];
            }
            if (0xFF41 <= c && c < 0xFF5B) { // Full width
                return c - 0x20;
            }
            if (0x430 <= c && c < 0x450) { // Cyrillic
                return c - 0x20;
            }
            if (0x450 <= c && c < 0x460) {
                return c - 0x50;
            }
            return c;
        case LETTER_CASE_LOWER:
            if (c < 0x80) {
                return _current_locale.ctype->wideLowerMap[c];
            }
            if (0xC0 <= c && c < 0x100) {
                return sLowerLatin[c - 0xC0];
            }
            if (0x100 <= c && c < 0x180) {
                return sLowerLatinExtended[c - 0x100];
            }
            if (0x380 <= c && c < 0x3D0) {
                return sLowerGreek[c - 0x380];
            }
            if (0xFF21 <= c && c < 0xFF3B) {
                return c + 0x20;
            }
            if (0x410 <= c && c < 0x430) {
                return c + 0x20;
            }
            if (0x400 <= c && c < 0x410) {
                return c + 0x50;
            }
            return c;
    }
    return 0;
}

// These two replace the ones of the C library

wchar_t towupper(wchar_t c) {
    return ConvertCase(c, LETTER_CASE_UPPER);
}

int toupper(int c) {
    if (sTextLocale == TEXT_LOCALE_EUROPE) {
        return ConvertCase(c, LETTER_CASE_UPPER);
    }
    return (c < 0 || c > 0xFF) ? c : (int)_current_locale.ctype->upperMap[c];
}
