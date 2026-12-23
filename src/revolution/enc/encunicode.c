#include "revolution/enc/ENCInternal.h"

#define UTF32_BOM 0x0000FEFF
#define UTF32_SWAPPED_BOM 0xFFFE0000

#define MAX_CODE_POINT 0x10FFFF

#define IS_SURROGATE(c) ((u32)((c) & 0xF800) == 0xD800)

#define SWAP_BYTES(c) ((((c) >> 8) & 0x00FF) | (((c) << 8) & 0xFF00))

static u32 readUtf8(const u8* src, int length);
static void writeUtf8(u8* dest, int length, u32 c);
static u32 readUtf16(const u16* src, int length);
static void writeUtf16(u16* dest, int length, u32 c);
static u8 decodeBase64(u8 c);

static u8 sBase64Values[] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 62,   0xFF, 0xFF, 0xFF, 63,   // + /
    52,   53,   54,   55,   56,   57,   58,   59,   60,   61,   0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, // 0-9
    0xFF, 0,    1,    2,    3,    4,    5,    6,    7,    8,    9,    10,   11,   12,   13,   14,   // A-O
    15,   16,   17,   18,   19,   20,   21,   22,   23,   24,   25,   0xFF, 0xFF, 0xFF, 0xFF, 0xFF, // P-Z
    0xFF, 26,   27,   28,   29,   30,   31,   32,   33,   34,   35,   36,   37,   38,   39,   40,   // a-o
    41,   42,   43,   44,   45,   46,   47,   48,   49,   50,   51,   0xFF, 0xFF, 0xFF, 0xFF, 0xFF, // p-z
};

FROM_UNICODE(Ascii) {
    CONVERSION_LOCALS;
    ENCResult result;

    CHECK_PARAMETERS();
    SKIP_UTF16_BOM();

    while (CAN_READ()) {
        u16 c = *src;

        CHECK_SPACE();
        CHECK_LINE_BREAK();

        if (IS_ASCII(c)) {
            WRITE(c);
        } else {
            FAIL(ENC_ERR_NO_MAP_RULE);
        }
    }

    RETURN_SIZES();
    return result;
}

TO_UNICODE(Ascii) {
    CONVERSION_LOCALS;
    ENCResult result;

    CHECK_PARAMETERS();

    while (CAN_READ()) {
        CHECK_SPACE();
        CHECK_LINE_BREAK();

        if (!IS_ASCII(*src)) {
            FAIL(ENC_ERR_INVALID_FORMAT);
        } else {
            WRITE(*src);
        }
    }

    RETURN_SIZES();
    return result;
}

DECLARE_CONVERTER(Utf32, u32, Utf16, u16) {
    CONVERSION_LOCALS;
    ENCResult result;

    CHECK_PARAMETERS();

    if (srcMax > 0 || !limited) {
        if (*src == UTF32_BOM) {
            srcCount++;
            src++;
        } else if (*src == UTF32_SWAPPED_BOM) {
            if (destSize) {
                *destSize = 0;
            }
            *srcSize = 0;
            return ENC_ERR_INVALID_FORMAT;
        }
    }

    while (CAN_READ()) {
        u32 c = *src;

        CHECK_SPACE();
        CHECK_LINE_BREAK();

        if (c > 0xFFFF) {
            if (c > MAX_CODE_POINT) {
                FAIL(ENC_ERR_INVALID_FORMAT);
            }
            if (writes) {
                if (destMax - destCount < 2) {
                    FAIL(ENC_ERR_NO_BUF_LEFT);
                }
                writeUtf16(dest, 2, c);
                dest++;
            }
            destCount++;
        } else if (IS_SURROGATE(c)) {
            FAIL(ENC_ERR_INVALID_FORMAT);
        } else {
            if (writes) {
                *dest = c;
            }
        }

        ADVANCE();
    }

    RETURN_SIZES();
    return result;
}

DECLARE_CONVERTER(Utf16, u16, Utf32, u32) {
    CONVERSION_LOCALS;
    ENCResult result;

    CHECK_PARAMETERS();
    SKIP_UTF16_BOM();

    while (CAN_READ()) {
        u16 c = *src;

        CHECK_SPACE();
        CHECK_LINE_BREAK();

        if (!IS_SURROGATE(c)) {
            if (writes) {
                *dest = c;
            }
        } else {
            if (IS_CUT(2)) {
                break;
            }
            if (writes) {
                *dest = readUtf16(src, 2);
            }
            src++;
            srcCount++;
        }

        ADVANCE();
    }

    RETURN_SIZES();
    return result;
}

DECLARE_CONVERTER(Utf16, u16, Utf8, u8) {
    CONVERSION_LOCALS;
    ENCResult result;

    CHECK_PARAMETERS();
    SKIP_UTF16_BOM();

    while (CAN_READ()) {
        u16 c = *src;

        CHECK_SPACE();
        CHECK_LINE_BREAK();

        if (IS_ASCII(c)) {
            WRITE(c);
        } else {
            s32 srcLength = 0;
            s32 destLength = 0;

            if (c < 0x800) {
                srcLength = 1;
                destLength = 2;
            } else if (!IS_SURROGATE(c)) {
                srcLength = 1;
                destLength = 3;
            } else {
                srcLength = 2;
                destLength = 4;
            }

            if (IS_CUT(srcLength)) {
                break;
            }

            if (writes) {
                if (destMax - destCount < destLength) {
                    FAIL(ENC_ERR_NO_BUF_LEFT);
                }
                {
                    u32 codePoint = readUtf16(src, srcLength);

                    writeUtf8(dest, destLength, codePoint);
                }
                dest += destLength;
            }

            src += srcLength;
            srcCount += srcLength;
            destCount += destLength;
        }
    }

    RETURN_SIZES();
    return result;
}

DECLARE_CONVERTER(Utf8, u8, Utf16, u16) {
    CONVERSION_LOCALS;
    ENCResult result;

    CHECK_PARAMETERS();

    // Skip the byte order mark
    if (srcMax >= 3 || !limited) {
        const u8* bom = src;

        if (*bom == 0xEF) {
            ++bom;
            if (*bom == 0xBB) {
                ++bom;
                if (*bom == 0xBF) {
                    src = bom + 1;
                    srcCount += 3;
                }
            }
        }
    }

    while (CAN_READ()) {
        u8 c = *src;

        CHECK_SPACE();
        CHECK_LINE_BREAK();

        if (IS_ASCII(c)) {
            WRITE(c);
        } else {
            s32 srcLength = 0;
            s32 destLength = 0;

            if ((u32)(c & 0xE0) == 0xC0) {
                srcLength = 2;
                destLength = 1;
            } else if ((u32)(c & 0xF0) == 0xE0) {
                srcLength = 3;
                destLength = 1;
            } else if ((u32)(c & 0xF8) == 0xF0) {
                srcLength = 4;
                destLength = 2;
            } else {
                FAIL(ENC_ERR_INVALID_FORMAT);
            }

            if (IS_CUT(srcLength)) {
                break;
            }

            {
                u32 codePoint = readUtf8(src, srcLength);

                if (!codePoint) {
                    FAIL(ENC_ERR_INVALID_FORMAT);
                }
                if (writes) {
                    if (destMax - destCount < destLength) {
                        FAIL(ENC_ERR_NO_BUF_LEFT);
                    }
                    writeUtf16(dest, destLength, codePoint);
                    dest += destLength;
                }
            }

            destCount += destLength;
            src += srcLength;
            srcCount += srcLength;
        }
    }

    RETURN_SIZES();
    return result;
}

DECLARE_STATE_CONVERTER(Utf7, u8, Utf16, u16) {
    CONVERSION_LOCALS;
    BOOL isBase64 = FALSE;
    u32 bits = 0;
    u32 bitCount = 0;
    ENCResult result;

    CHECK_PARAMETERS();

    if (state && (*state & UTF7_STATE_BASE64)) {
        isBase64 = TRUE;
        bits = *state & UTF7_STATE_BITS_MASK;
        bitCount = (*state & UTF7_STATE_COUNT_MASK) << 1;
    }

    while (CAN_READ()) {
        if (isBase64) {
            u8 c = *src;

            if (destCount >= destMax && writes && c != '-') {
                FAIL(ENC_ERR_NO_BUF_LEFT);
            }

            if (c == '-') {
                isBase64 = FALSE;
                src++;
                srcCount++;
                continue;
            }

            {
                u32 value = decodeBase64(c);

                if (value > 63) {
                    FAIL(ENC_ERR_INVALID_FORMAT);
                }
                bits |= value << (32 - 6 - bitCount);
            }

            // Each letter has 6 bits, and each character 16
            if (bitCount < 16 - 6) {
                bitCount += 6;
            } else {
                if (writes) {
                    *dest = bits >> 16;
                    dest++;
                }
                bits <<= 16;
                bitCount -= 16 - 6;
                destCount++;
            }

            src++;
            srcCount++;
        } else {
            u8 c = *src;

            if (destCount >= destMax && writes && c != '+') {
                FAIL(ENC_ERR_NO_BUF_LEFT);
            }

            if (c == '+') {
                isBase64 = TRUE;
                bits = 0;
                bitCount = 0;
                src++;
                srcCount++;
                continue;
            }

            CHECK_LINE_BREAK();
            WRITE(c);
        }
    }

    if (state) {
        if (isBase64) {
            *state = UTF7_STATE_BASE64 | (bits & UTF7_STATE_BITS_MASK) | (bitCount >> 1 & UTF7_STATE_COUNT_MASK);
        } else {
            *state = UTF7_STATE_INITIAL;
        }
    }

    RETURN_SIZES();
    return result;
}

DECLARE_STATE_CONVERTER(Utf16, u16, Utf16, u16) {
    CONVERSION_LOCALS;
    BOOL swaps = FALSE;
    ENCResult result;

    CHECK_PARAMETERS();

    if (srcMax > 0 || !limited) {
        if (*src == UTF16_BOM) {
            if (state != NULL) {
                *state = UTF16_STATE_BIG_ENDIAN;
            }
            srcCount++;
            src++;
        } else if (*src == UTF16_SWAPPED_BOM) {
            if (state != NULL) {
                *state = UTF16_STATE_LITTLE_ENDIAN;
            }
            swaps = TRUE;
            srcCount++;
            src++;
        } else {
            if (state != NULL && *state == UTF16_STATE_LITTLE_ENDIAN) {
                swaps = TRUE;
            }
        }
    }

    while (CAN_READ()) {
        u16 c = *src;

        if (swaps) {
            c = SWAP_BYTES(c);
        }

        CHECK_SPACE();

        if (breakType > ENC_BR_KEEP) {
            int breakLength = 0;
            u16 next = 0;

            if (srcMax - srcCount > 1 || !limited) {
                next = src[1];
                if (swaps) {
                    next = SWAP_BYTES(next);
                }
            }

            breakLength = ENCiCheckBreakType(c, next);
            if (breakLength > 0) {
                CONVERT_LINE_BREAK(breakLength, (void)0);
            }
        }

        WRITE(c);
    }

    RETURN_SIZES();
    return result;
}

// Returns 0 for a malformed character
static u32 readUtf8(const u8* src, int length) {
    int i;
    u32 c;

    switch (length) {
        case 1:
            c = src[0];
            break;
        case 2:
            c = src[0] & 0x1F;
            break;
        case 3:
            c = src[0] & 0x0F;
            break;
        case 4:
            c = src[0] & 0x07;
            break;
        default:
            return 0;
    }

    for (i = 1; i < length; i++) {
        if ((u32)(src[i] & 0xC0) != 0x80) {
            return 0;
        }
        c <<= 6;
        c += src[i] & 0x3F;
    }
    return c;
}

static void writeUtf8(u8* dest, int length, u32 c) {
    int i;

    switch (length) {
        case 1:
            dest[0] = c;
            break;
        case 2:
            dest[0] = 0xC0 + (c >> 6);
            break;
        case 3:
            dest[0] = 0xE0 + (c >> 12);
            break;
        case 4:
            dest[0] = 0xF0 + (c >> 18);
            break;
        default:
            return;
    }

    for (i = 1; i < length; i++) {
        dest[i] = 0x80 + ((c >> 6 * (length - i - 1)) & 0x3F);
    }
}

static u32 readUtf16(const u16* src, int length) {
    if (length == 1) {
        return *src;
    }
    if (length == 2) {
        u32 c;

        // 0xD7C0 also adds the 0x10000 that surrogates leave out
        c = (src[0] - 0xD7C0) << 10;
        // A mistake of the original: the mask of a low surrogate is 0x3FF, so this loses bit 4 of the character
        c += src[1] & 0x3EF;
        return c;
    }
    return 0;
}

static void writeUtf16(u16* dest, int length, u32 c) {
    if (length == 1) {
        *dest = c;
    }
    if (length == 2) {
        dest[0] = 0xD7C0 + (c >> 10);
        dest[1] = 0xDC00 + (c & 0x3FF);
    }
}

static u8 decodeBase64(u8 c) {
    if (c > 0x7F) {
        return 0xFF;
    }
    return sBase64Values[c];
}
