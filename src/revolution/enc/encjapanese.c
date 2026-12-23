#include "revolution/enc/ENCInternal.h"

// Codes per first byte in Shift_JIS
#define ROW_SIZE 188

#define ESCAPE '\x1b'
#define ESCAPE_LENGTH 3

#define OVERLINE 0x203E

static void unicodeToSjis(u8* dest, u16 c);
static void findSjis(u8* dest, u16 c);
static void kanjiToSjis(u8* dest, u8 first, u8 second);
static void sjisToKanji(u8* dest, u8 first, u8 second);
static int readEscape(s32* mode, const u8* src, s32 srcLeft, BOOL limited);
static int writeEscape(u8* dest, s32 destLeft, s32 mode, s32 oldMode, BOOL writes);
static int findJisState(s32* mode, const u16* src);
static void convertExtendedKanji(u8* dest, u8 first, u8 second);

const u16 enc_tbl_jp_mbtowc[] = {
#include "assets/revolution/enc/enc_tbl_jp_mbtowc.typed.inc"
};

const u8 enc_tbl_jp_wctomb[] = {
#include "assets/revolution/enc/enc_tbl_jp_wctomb.inc"
};

const u16 enc_offset_jp[] = {
#include "assets/revolution/enc/enc_offset_jp.typed.inc"
};

// The normal version of each half-width katakana. ISO-2022-JP cannot have the half-width ones.
static const u8 sKanaToKanji[] = {
#include "assets/revolution/enc/sKanaToKanji.inc"
};

BOOL enc_tbl_jp_loaded = TRUE;

// Converts a Shift_JIS character of two bytes. Rows 0xF0 to 0xF9 are private characters, and are not in the table.
#define TWO_BYTES_TO_UNICODE(c, first, second)                                                                         \
    if (first < 0xF0) {                                                                                                \
        u32 index = 0;                                                                                                 \
                                                                                                                       \
        index += (first < 0xA0 ? first - 0x81 : first - 0xC1) * ROW_SIZE;                                              \
        index += second < 0x7F ? second - 0x40 : second - 0x41;                                                        \
        c = enc_tbl_jp_mbtowc[index];                                                                                  \
    } else if (first >= 0xFA) {                                                                                        \
        u32 index = 0;                                                                                                 \
                                                                                                                       \
        index += (first - 0xCB) * ROW_SIZE;                                                                            \
        index += second < 0x7F ? second - 0x40 : second - 0x41;                                                        \
        c = enc_tbl_jp_mbtowc[index];                                                                                  \
    } else {                                                                                                           \
        u32 index = 0;                                                                                                 \
                                                                                                                       \
        index += (first - 0xF0) * ROW_SIZE;                                                                            \
        index += second < 0x7F ? second - 0x40 : second - 0x41;                                                        \
        c = 0xE000 + index;                                                                                            \
    }

ENCResult ENCConvertStringSjisToUnicode(u16* dest, s32* destSize, const u8* src, s32* srcSize) {
    return ENCiConvertStringSjisToUnicode(dest, destSize, src, srcSize, ENC_BR_KEEP);
}

ENCResult ENCConvertStringUnicodeToSjis(u8* dest, s32* destSize, const u16* src, s32* srcSize) {
    return ENCiConvertStringUnicodeToSjis(dest, destSize, src, srcSize, ENC_BR_KEEP);
}

TO_UNICODE(Sjis) {
    CONVERSION_LOCALS;
    ENCResult result;

    CHECK_PARAMETERS();
    if (!enc_tbl_jp_loaded) {
        return ENC_ERR_NO_MAP_RULE;
    }

    while (CAN_READ()) {
        u8 first = *src;

        CHECK_SPACE();
        CHECK_LINE_BREAK();

        {
            u16 c;

            if ((first >= 0x81 && first <= 0x9F) || (first >= 0xE0 && first <= 0xFC)) {
                if (IS_CUT(2)) {
                    break;
                }

                src++;
                {
                    u8 second = *src;

                    if ((second >= 0x40 && second <= 0x7E) || (second >= 0x80 && second <= 0xFC)) {
                        TWO_BYTES_TO_UNICODE(c, first, second);
                    } else {
                        FAIL(ENC_ERR_INVALID_FORMAT);
                    }
                }
                srcCount++;
            } else {
                if (first <= 0x80) {
                    c = first;
                } else if (first == 0xA0) {
                    c = 0xF8F0;
                } else if (first < 0xE0) {
                    c = 0xFEC0 + first; // Half-width katakana
                } else if (first >= 0xFD) {
                    c = 0xF7F4 + first;
                } else {
                    FAIL(ENC_ERR_INVALID_FORMAT);
                }
            }

            if (!c) {
                FAIL(ENC_ERR_NO_MAP_RULE);
            }
            WRITE(c);
        }
    }

    RETURN_SIZES();
    return result;
}

FROM_UNICODE(Sjis) {
    CONVERSION_LOCALS;
    ENCResult result;

    CHECK_PARAMETERS();
    if (!enc_tbl_jp_loaded) {
        return ENC_ERR_NO_MAP_RULE;
    }
    SKIP_UTF16_BOM();

    while (CAN_READ()) {
        u16 c = *src;

        CHECK_SPACE();
        CHECK_LINE_BREAK();

        {
            u8 bytes[2];

            unicodeToSjis(bytes, c);
            WRITE_BYTES(bytes);
        }
    }

    RETURN_SIZES();
    return result;
}

DECLARE_STATE_CONVERTER(Jis, u8, Unicode, u16) {
    s32 mode = JIS_STATE_ASCII;
    CONVERSION_LOCALS;
    BOOL isCut = FALSE;
    ENCResult result;

    CHECK_PARAMETERS();
    if (!enc_tbl_jp_loaded) {
        return ENC_ERR_NO_MAP_RULE;
    }
    if (state) {
        mode = *state;
    }

    while (CAN_READ()) {
        int escapeLength = 0;

        CHECK_LINE_BREAK_AND(mode = JIS_STATE_ASCII);

        escapeLength = readEscape(&mode, src, srcMax - srcCount, limited);
        if (escapeLength < 0) {
            break;
        }
        if (escapeLength > 0) {
            src += escapeLength;
            srcCount += escapeLength;
            continue;
        }

        CHECK_SPACE();

        {
            u8 first = *src;

            if (first < 0x20) {
                if (first == '\n' || first == '\r') {
                    mode = JIS_STATE_ASCII;
                }
                if (writes) {
                    *dest++ = first;
                }
            } else {
                switch (mode) {
                    case JIS_STATE_ASCII:
                    case JIS_STATE_ROMAN:
                        if (first >= 0x80) {
                            result = ENC_ERR_INVALID_FORMAT;
                            break;
                        }
                        if (writes) {
                            *dest++ = first;
                        }
                        break;
                    case JIS_STATE_KATAKANA:
                        if (first == 0x20 || first >= 0x60) {
                            result = ENC_ERR_INVALID_FORMAT;
                            break;
                        }
                        if (writes) {
                            *dest++ = 0xFF40 + first;
                        }
                        break;
                    case JIS_STATE_KANJI_1983: {
                        u8 second;
                        u16 c;
                        u8 bytes[2];

                        if (IS_CUT(2)) {
                            isCut = TRUE;
                            break;
                        }

                        second = *++src;
                        if (first == 0x20 || first > 0x98 || second < 0x21 || second > 0x7E) {
                            result = ENC_ERR_INVALID_FORMAT;
                            break;
                        }

                        kanjiToSjis(bytes, first, second);
                        first = bytes[0];
                        second = bytes[1];
                        TWO_BYTES_TO_UNICODE(c, first, second);

                        if (!c) {
                            result = ENC_ERR_NO_MAP_RULE;
                            break;
                        }
                        if (writes) {
                            *dest++ = c;
                        }
                        srcCount++;
                        break;
                    }
                    default:
                    case JIS_STATE_INVALID:
                        result = ENC_ERR_INVALID_FORMAT;
                }
            }
        }

        if (result != ENC_OK) {
            break;
        }
        if (isCut) {
            break;
        }

        destCount++;
        src++;
        srcCount++;
    }

    if (state) {
        *state = mode;
    }
    RETURN_SIZES();
    return result;
}

DECLARE_STATE_CONVERTER(Unicode, u16, Jis, u8) {
    s32 mode = JIS_STATE_ASCII;
    s32 oldMode = JIS_STATE_ASCII;
    CONVERSION_LOCALS;
    ENCResult result;

    CHECK_PARAMETERS();
    if (!enc_tbl_jp_loaded) {
        return ENC_ERR_NO_MAP_RULE;
    }
    if (state) {
        mode = *state;
    }
    SKIP_UTF16_BOM();

    while (CAN_READ()) {
        oldMode = mode;
        if (findJisState(&mode, src) < 0) {
            FAIL(ENC_ERR_NO_MAP_RULE);
        }

        {
            int escapeLength = writeEscape(dest, destMax - destCount, mode, oldMode, writes);

            if (escapeLength < 0) {
                FAIL(ENC_ERR_NO_BUF_LEFT);
            }
            if (writes) {
                dest += escapeLength;
            }
            destCount += escapeLength;
        }

        CHECK_LINE_BREAK();

        {
            u16 c = *src;
            u8 bytes[2];

            bytes[0] = bytes[1] = 0;

            switch (mode) {
                case JIS_STATE_ASCII:
                    if (writes) {
                        if (IS_ASCII(c)) {
                            bytes[0] = c;
                        } else if (c == OVERLINE) {
                            bytes[0] = '~';
                        } else if (c < 0x100) {
                            findSjis(bytes, c);
                        }
                    }
                    break;
                case JIS_STATE_KANJI_1983: {
                    u8 sjis[2];

                    unicodeToSjis(sjis, c);
                    {
                        u8 first = sjis[0];
                        u8 second = sjis[1];

                        if (!first) {
                            result = ENC_ERR_NO_MAP_RULE;
                            break;
                        }

                        if (first >= 0xA0 && first < 0xE0) {
                            u32 index = first - 0xA1;

                            bytes[0] = sKanaToKanji[index * 2 + 0];
                            bytes[1] = sKanaToKanji[index * 2 + 1];
                            break;
                        }

                        if (first >= 0xFA) {
                            u8 converted[2];

                            convertExtendedKanji(converted, first, second);
                            if (!converted[0] || !converted[1]) {
                                result = ENC_ERR_NO_MAP_RULE;
                                break;
                            }
                            first = converted[0];
                            second = converted[1];
                        }

                        sjisToKanji(bytes, first, second);
                    }
                    break;
                }
                default:
                case JIS_STATE_INVALID:
                    result = ENC_ERR_NO_MAP_RULE;
            }

            if (result != ENC_OK) {
                break;
            }

            src++;
            srcCount++;
            destCount++;
            if (writes) {
                *dest = bytes[0];
                dest++;
            }
            if (bytes[1] != 0) {
                destCount++;
                if (writes) {
                    *dest = bytes[1];
                    dest++;
                }
            }
        }
    }

    if (result != ENC_OK) {
        mode = oldMode;
    }

    // The text must end in ASCII
    if (mode != JIS_STATE_ASCII && srcCount > 0) {
        mode = JIS_STATE_ASCII;
        if (writes && destMax - destCount >= ESCAPE_LENGTH) {
            *dest++ = ESCAPE;
            *dest++ = '(';
            *dest++ = 'B';
        }
        if (!writes || destMax - destCount >= ESCAPE_LENGTH) {
            destCount += ESCAPE_LENGTH;
        }
    }

    if (state) {
        *state = mode;
    }
    RETURN_SIZES();
    return result;
}

static void unicodeToSjis(u8* dest, u16 c) {
    if (IS_ASCII(c)) {
        dest[0] = c;
        dest[1] = 0;
        return;
    }

    // Half-width katakana
    if (c >= 0xFF61 && c <= 0xFF9F) {
        dest[0] = c - 0xFEC0;
        dest[1] = 0;
        return;
    }

    if (c < 0xD800 || c >= 0xF900) {
        findSjis(dest, c);
        return;
    }

    // Private characters
    if (c >= 0xE000 && c <= 0xE757) {
        int column = (c - 0xE000u) % ROW_SIZE;
        int row = (c - 0xE000u - column) / ROW_SIZE;

        dest[0] = 0xF0 + row;
        dest[1] = column < 0x3Fu ? column + 0x40 : column + 0x41;
        return;
    }

    if (c >= 0xF8F0 && c <= 0xF8F3) {
        if (c == 0xF8F0) {
            dest[0] = 0xA0;
        } else {
            dest[0] = c - 0xF7F4;
        }
        dest[1] = 0;
        return;
    }

    dest[0] = dest[1] = 0;
}

static void findSjis(u8* dest, u16 c) {
    TABLE_LOCALS(enc_offset_jp);

    SEARCH_TABLE(enc_tbl_jp_wctomb);
}

// Shift_JIS puts two rows of kanji in each first byte

static void kanjiToSjis(u8* dest, u8 first, u8 second) {
    int firstOffset = first < 0x5F ? 0x70 : 0xB0;
    u32 secondOffset = first % 2 ? second > 0x5F ? 0x20 : 0x1F : 0x7E;

    dest[0] = ((first + 1) >> 1) + firstOffset;
    dest[1] = second + secondOffset;
}

static void sjisToKanji(u8* dest, u8 first, u8 second) {
    BOOL isOdd = second < 0x9F;
    int firstOffset = first < 0xA0 ? 0x70 : 0xB0;
    u32 secondOffset = isOdd ? second > 0x7F ? 0x20 : 0x1F : 0x7E;

    dest[0] = ((first - firstOffset) << 1) - isOdd;
    dest[1] = second - secondOffset;
}

// Returns how many bytes to skip: 0 if there is no escape sequence, or -1 if the text ends inside one
static int readEscape(s32* mode, const u8* src, s32 srcLeft, BOOL limited) {
    if (*src == ESCAPE) {
        if (srcLeft < 1 && limited) {
            return -1;
        }
        if (!*++src) {
            return -1;
        }

        if (*src == '$') {
            if (srcLeft < 2 && limited) {
                return -1;
            }
            if (!*++src) {
                return -1;
            }
            if (*src == '@') {
                *mode = JIS_STATE_KANJI_1978;
                return ESCAPE_LENGTH;
            } else if (*src == 'B') {
                *mode = JIS_STATE_KANJI_1983;
                return ESCAPE_LENGTH;
            } else if (*src == 'D') {
                *mode = JIS_STATE_KANJI_1990;
                return ESCAPE_LENGTH;
            } else {
                *mode = JIS_STATE_INVALID;
                return 1;
            }
        } else if (*src == '(') {
            if (srcLeft < 2 && limited) {
                return -1;
            }
            if (!*++src) {
                return -1;
            }
            if (*src == 'B') {
                *mode = JIS_STATE_ASCII;
                return ESCAPE_LENGTH;
            } else if (*src == 'J') {
                *mode = JIS_STATE_ROMAN;
                return ESCAPE_LENGTH;
            } else if (*src == 'I') {
                *mode = JIS_STATE_KATAKANA;
                return ESCAPE_LENGTH;
            } else {
                *mode = JIS_STATE_INVALID;
                return 1;
            }
        } else {
            *mode = JIS_STATE_INVALID;
            return 1;
        }
    } else {
        return 0;
    }
}

// Writes an escape sequence if the mode changed. Returns its length, or -1 if there is no space for it, the next
// character and the sequence that goes back to ASCII.
static int writeEscape(u8* dest, s32 destLeft, s32 mode, s32 oldMode, BOOL writes) {
    switch (mode) {
        case JIS_STATE_ASCII:
            if (oldMode != mode) {
                if (destLeft < ESCAPE_LENGTH + 1 && writes) {
                    return -1;
                }
                if (writes) {
                    *dest++ = ESCAPE;
                    *dest++ = '(';
                    *dest++ = 'B';
                }
                return ESCAPE_LENGTH;
            }
            if (destLeft < 1 && writes) {
                return -1;
            }
            break;
        case JIS_STATE_ROMAN:
        case JIS_STATE_KATAKANA:
            return 0;
        case JIS_STATE_KANJI_1983:
            if (oldMode != mode) {
                if (destLeft < ESCAPE_LENGTH + 2 + ESCAPE_LENGTH && writes) {
                    return -1;
                }
                if (writes) {
                    *dest++ = ESCAPE;
                    *dest++ = '$';
                    *dest++ = 'B';
                }
                return ESCAPE_LENGTH;
            }
            if (destLeft < 2 + ESCAPE_LENGTH && writes) {
                return -1;
            }
            break;
        default:
        case JIS_STATE_INVALID:
            return 0;
    }
    return 0;
}

// Finds the mode that the next character needs. Returns -1 if none has it.
static int findJisState(s32* mode, const u16* src) {
    u16 c = *src;

    if (IS_ASCII(c) || c == OVERLINE) {
        *mode = JIS_STATE_ASCII;
        return 0;
    }

    if (c == 0x80 || (c >= 0xE000 && c < 0xF900)) {
        *mode = JIS_STATE_INVALID;
        return -1;
    }

    if (c < 0x100) {
        u8 bytes[2];

        findSjis(bytes, c);
        if (!bytes[0]) {
            *mode = JIS_STATE_INVALID;
            return -1;
        }
        if (!bytes[1]) {
            *mode = JIS_STATE_ASCII;
            return 0;
        }
        *mode = JIS_STATE_KANJI_1983;
        return 0;
    }

    *mode = JIS_STATE_KANJI_1983;
    return 0;
}

// Shift_JIS has some characters twice. This changes the ones in rows 0xFA to 0xFC, which are outside the kanji table,
// to the copies that are in it.
static void convertExtendedKanji(u8* dest, u8 first, u8 second) {
    if (first == 0xFC && second > 0x4B) {
        dest[0] = 0;
        dest[1] = 0;
        return;
    }

    if (first == 0xFA) {
        if (second <= 0x49) {
            dest[0] = 0xEE;
            dest[1] = 0xAFu + second;
            return;
        }
        if (second <= 0x53) {
            dest[0] = 0x87;
            dest[1] = 0x0Au + second;
            return;
        }
        if (second <= 0x5B) {
            switch (second - 0x54u) {
                case 0:
                    dest[0] = 0x81;
                    dest[1] = 0xCA;
                    return;
                case 1:
                case 2:
                case 3:
                    dest[0] = 0xEE;
                    dest[1] = 0xA5 + second;
                    return;
                case 4:
                    dest[0] = 0x87;
                    dest[1] = 0x8A;
                    return;
                case 5:
                    dest[0] = 0x87;
                    dest[1] = 0x82;
                    return;
                case 6:
                    dest[0] = 0x87;
                    dest[1] = 0x84;
                    return;
                case 7:
                    dest[0] = 0x81;
                    dest[1] = 0xE6;
                    return;
            }
        }
    }

    dest[0] = second < 0x5C ? first - 0x0E : first - 0x0D;
    if (second < 0x7F) {
        dest[1] = second < 0x5C ? second + 0xA1 : second - 0x1C;
    } else {
        dest[1] = second < 0x9C ? second - 0x1D : second - 0x1C;
    }
}
