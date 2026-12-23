#include "revolution/enc/ENCInternal.h"

// Codes per first byte
#define ROW_SIZE 0x5E

#define EXTENDED_LAST 0xF8

static void unicodeToGb2312(u8* dest, u16 c);
static void findGb2312(u8* dest, u16 c);
static void findExtendedUnicode(u16 code, u16* dest);
static void findExtendedGbk(u16* dest, u16 c);

const u16 enc_tbl_cn_mbtowc[] = {
#include "assets/revolution/enc/enc_tbl_cn_mbtowc.typed.inc"
};

const u8 enc_tbl_cn_wctomb[] = {
#include "assets/revolution/enc/enc_tbl_cn_wctomb.inc"
};

const u16 enc_offset_cn[] = {
#include "assets/revolution/enc/enc_offset_cn.typed.inc"
};

// Pairs of a GBK code that GB2312 does not have and its Unicode character. Both columns are in order.
const u16 enc_tbl_cnex_mbtowc[] = {
#include "assets/revolution/enc/enc_tbl_cnex_mbtowc.typed.inc"
};

TO_UNICODE(Gb2312) {
    CONVERSION_LOCALS;
    ENCResult result;

    CHECK_PARAMETERS();
    if (!enc_tbl_cn_loaded) {
        return ENC_ERR_NO_MAP_RULE;
    }

    while (CAN_READ()) {
        u8 first = *src;

        CHECK_SPACE();
        CHECK_LINE_BREAK();

        {
            u16 c;

            if (first >= 0x81 && first <= 0xFE) {
                if (IS_CUT(2)) {
                    break;
                }

                {
                    u8 second = *++src;

                    if (first >= 0xA1 && second >= 0xA1 && second <= 0xFE) {
                        u32 index = 0;

                        index += ROW_SIZE * (first - 0xA1);
                        index += second - 0xA1;
                        c = enc_tbl_cn_mbtowc[index];
                    } else {
                        findExtendedUnicode(second + (first << 8), &c);
                        if (!c) {
                            FAIL(ENC_ERR_INVALID_FORMAT);
                        }
                    }
                    srcCount++;
                }
            } else {
                if (IS_ASCII(first)) {
                    c = first;
                } else if (first == 0x80) {
                    c = 0x20AC; // Euro sign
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

FROM_UNICODE(Gb2312) {
    CONVERSION_LOCALS;
    ENCResult result;

    CHECK_PARAMETERS();
    if (!enc_tbl_cn_loaded) {
        return ENC_ERR_NO_MAP_RULE;
    }
    SKIP_UTF16_BOM();

    while (CAN_READ()) {
        u16 c = *src;

        CHECK_SPACE();
        CHECK_LINE_BREAK();

        {
            u8 bytes[2];

            unicodeToGb2312(bytes, c);
            WRITE_BYTES(bytes);
        }
    }

    RETURN_SIZES();
    return result;
}

static void unicodeToGb2312(u8* dest, u16 c) {
    if (IS_ASCII(c)) {
        dest[0] = c;
        dest[1] = 0;
        return;
    }

    // Not a surrogate or a private character
    if (c < 0xD800 || c >= 0xF900) {
        findGb2312(dest, c);
        if (!dest[0] && !dest[1]) {
            findExtendedGbk((u16*)dest, c);
        }
        return;
    }

    dest[0] = dest[1] = 0;
}

static void findGb2312(u8* dest, u16 c) {
    TABLE_LOCALS(enc_offset_cn);

    SEARCH_TABLE(enc_tbl_cn_wctomb);
}

// Searches column `from` of the pairs, and writes the value in column `to`
#define SEARCH_PAIRS(value, from, to)                                                                                  \
    s32 first = 0;                                                                                                     \
    s32 last = EXTENDED_LAST;                                                                                          \
                                                                                                                       \
    while (last - first > 1) {                                                                                         \
        s32 middle = (first + last) / 2;                                                                               \
        u16 found = enc_tbl_cnex_mbtowc[middle * 2 + from];                                                            \
                                                                                                                       \
        if (value == found) {                                                                                          \
            *dest = enc_tbl_cnex_mbtowc[middle * 2 + to];                                                              \
            return;                                                                                                    \
        }                                                                                                              \
        if (found > value) {                                                                                           \
            last = middle;                                                                                             \
        } else if (found < value) {                                                                                    \
            first = middle;                                                                                            \
        }                                                                                                              \
    }                                                                                                                  \
    if (value == enc_tbl_cnex_mbtowc[first * 2 + from]) {                                                              \
        *dest = enc_tbl_cnex_mbtowc[first * 2 + to];                                                                   \
        return;                                                                                                        \
    }                                                                                                                  \
    if (value == enc_tbl_cnex_mbtowc[last * 2 + from]) {                                                               \
        *dest = enc_tbl_cnex_mbtowc[last * 2 + to];                                                                    \
        return;                                                                                                        \
    }                                                                                                                  \
    *dest = 0

static void findExtendedUnicode(u16 code, u16* dest) {
    SEARCH_PAIRS(code, 0, 1);
}

static void findExtendedGbk(u16* dest, u16 c) {
    SEARCH_PAIRS(c, 1, 0);
}
