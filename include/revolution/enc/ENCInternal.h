#ifndef REVOLUTION_ENC_ENCINTERNAL_H
#define REVOLUTION_ENC_ENCINTERNAL_H

#include "revolution/enc.h"
#include "stddef.h"

#ifdef __cplusplus
extern "C" {
#endif

#define IS_ASCII(c) ((c) < 0x80)

#define UTF16_BOM 0xFEFF
#define UTF16_SWAPPED_BOM 0xFFFE

// Every converter has the parameters `dest`, `destSize`, `src`, `srcSize` and `breakType`, the locals declared by
// CONVERSION_LOCALS, and one loop over CAN_READ(). The macros below use all of them by name, and the ones that can
// fail must be directly inside the loop, since they leave it.

#define CONVERSION_LOCALS                                                                                              \
    s32 srcCount = 0;                                                                                                  \
    s32 destCount = 0;                                                                                                 \
    s32 srcMax = -1;                                                                                                   \
    s32 destMax = -1;                                                                                                  \
    BOOL writes = TRUE;                                                                                                \
    BOOL limited = TRUE

#define CHECK_PARAMETERS()                                                                                             \
    result = ENCiCheckParameters(dest != NULL, destSize, &destMax, &writes, src != NULL, srcSize, &srcMax, &limited);  \
    if (result != ENC_OK) {                                                                                            \
        return result;                                                                                                 \
    }

#define CAN_READ() (*src && (srcCount < srcMax || !limited))

// Whether the source ends before `count` more characters
#define IS_CUT(count) (srcMax - srcCount < (count) && limited)

#define FAIL(error)                                                                                                    \
    {                                                                                                                  \
        result = (error);                                                                                              \
        break;                                                                                                         \
    }

#define CHECK_SPACE()                                                                                                  \
    if (destCount >= destMax && writes) {                                                                              \
        FAIL(ENC_ERR_NO_BUF_LEFT);                                                                                     \
    }

#define CONVERT_LINE_BREAK(srcLength, onWrite)                                                                         \
    {                                                                                                                  \
        int destLength = ENCiWriteBreakType(dest, sizeof(*dest), breakType, writes);                                   \
                                                                                                                       \
        if (destMax - destCount < destLength && writes) {                                                              \
            FAIL(ENC_ERR_NO_BUF_LEFT);                                                                                 \
        }                                                                                                              \
        onWrite;                                                                                                       \
        src += srcLength;                                                                                              \
        srcCount += srcLength;                                                                                         \
        destCount += destLength;                                                                                       \
        if (writes) {                                                                                                  \
            dest += destLength;                                                                                        \
        }                                                                                                              \
        continue;                                                                                                      \
    }

// `onWrite` runs when a line break is written
#define CHECK_LINE_BREAK_AND(onWrite)                                                                                  \
    if (breakType > ENC_BR_KEEP) {                                                                                     \
        int breakLength = ENCiCheckBreakType(src[0], srcMax - srcCount > 1 || !limited ? src[1] : 0);                  \
                                                                                                                       \
        if (breakLength > 0) {                                                                                         \
            CONVERT_LINE_BREAK(breakLength, onWrite);                                                                  \
        }                                                                                                              \
    }

#define CHECK_LINE_BREAK() CHECK_LINE_BREAK_AND((void)0)

#define ADVANCE()                                                                                                      \
    if (writes) {                                                                                                      \
        dest++;                                                                                                        \
    }                                                                                                                  \
    destCount++;                                                                                                       \
    src++;                                                                                                             \
    srcCount++

#define WRITE(c)                                                                                                       \
    if (writes) {                                                                                                      \
        *dest = (c);                                                                                                   \
        dest++;                                                                                                        \
    }                                                                                                                  \
    destCount++;                                                                                                       \
    src++;                                                                                                             \
    srcCount++

// Writes a character of one or two bytes. The second byte is 0 when there is only one, and both are when there is none.
#define WRITE_BYTES(bytes)                                                                                             \
    {                                                                                                                  \
        u8 first = (bytes)[0];                                                                                         \
        u8 second = (bytes)[1];                                                                                        \
                                                                                                                       \
        if (!first) {                                                                                                  \
            FAIL(ENC_ERR_NO_MAP_RULE);                                                                                 \
        }                                                                                                              \
        if (!second) {                                                                                                 \
            if (writes) {                                                                                              \
                *dest = first;                                                                                         \
                dest++;                                                                                                \
            }                                                                                                          \
        } else {                                                                                                       \
            if (writes) {                                                                                              \
                if (destMax - destCount < 2) {                                                                         \
                    FAIL(ENC_ERR_NO_BUF_LEFT);                                                                         \
                }                                                                                                      \
                *dest = first;                                                                                         \
                dest++;                                                                                                \
                *dest = second;                                                                                        \
                dest++;                                                                                                \
                destCount++;                                                                                           \
            } else {                                                                                                   \
                destCount++;                                                                                           \
            }                                                                                                          \
        }                                                                                                              \
        destCount++;                                                                                                   \
        src++;                                                                                                         \
        srcCount++;                                                                                                    \
    }

// Skips the byte order mark. Only big-endian text is accepted.
#define SKIP_UTF16_BOM()                                                                                               \
    if (srcMax > 0 || !limited) {                                                                                      \
        if (*src == UTF16_BOM) {                                                                                       \
            srcCount++;                                                                                                \
            src++;                                                                                                     \
        } else if (*src == UTF16_SWAPPED_BOM) {                                                                        \
            if (destSize) {                                                                                            \
                *destSize = 0;                                                                                         \
            }                                                                                                          \
            *srcSize = 0;                                                                                              \
            return ENC_ERR_INVALID_FORMAT;                                                                             \
        }                                                                                                              \
    }

#define RETURN_SIZES()                                                                                                 \
    if (srcSize) {                                                                                                     \
        *srcSize = srcCount;                                                                                           \
    }                                                                                                                  \
    if (destSize) {                                                                                                    \
        *destSize = destCount;                                                                                         \
    }

// Tables from Unicode to an encoding of two bytes. Each entry has the upper byte of the character and the two bytes of
// the other encoding. Entries with the same lower byte are together, in order of the upper one, and `ends` has where
// the ones of each lower byte end.
#define TABLE_LOCALS(ends)                                                                                             \
    const u8* entry;                                                                                                   \
    u8 high = c >> 8;                                                                                                  \
    u8 low = c & 0xFFu;                                                                                                \
    s32 first = low != 0 ? ends[low - 1] : 0;                                                                          \
    s32 last = ends[low] - 1

#define RETURN_IF_FOUND()                                                                                              \
    if (*entry == high) {                                                                                              \
        dest[0] = *++entry;                                                                                            \
        dest[1] = *++entry;                                                                                            \
        return;                                                                                                        \
    }

// Writes two zeros when the character is not there
#define SEARCH_TABLE(table)                                                                                            \
    while (last - first > 1) {                                                                                         \
        s32 middle = (first + last) / 2;                                                                               \
        s32 middleHigh = table[middle * 3];                                                                            \
                                                                                                                       \
        entry = table + middle * 3;                                                                                    \
        RETURN_IF_FOUND();                                                                                             \
        if (middleHigh > high) {                                                                                       \
            last = middle;                                                                                             \
        } else if (middleHigh < high) {                                                                                \
            first = middle;                                                                                            \
        }                                                                                                              \
    }                                                                                                                  \
    entry = table + first * 3;                                                                                         \
    RETURN_IF_FOUND();                                                                                                 \
    entry = table + last * 3;                                                                                          \
    RETURN_IF_FOUND();                                                                                                 \
    dest[0] = dest[1] = 0

void ENCiRegisterVersion(void);
ENCResult ENCiCheckParameters(BOOL hasDest, s32* destSize, s32* destMax, BOOL* writes, BOOL hasSrc, s32* srcSize,
                              s32* srcMax, BOOL* limited);

// Returns how many characters the line break at the start of the text has, or 0 if there is none
int ENCiCheckBreakType(u32 first, u32 second);
int ENCiWriteBreakType(void* dest, int width, ENCBreakType breakType, BOOL writes);

#define DECLARE_CONVERTER(from, FromChar, to, ToChar)                                                                  \
    ENCResult ENCiConvertString##from##To##to(ToChar* dest, s32* destSize, const FromChar* src, s32* srcSize,          \
                                              ENCBreakType breakType)

#define DECLARE_STATE_CONVERTER(from, FromChar, to, ToChar)                                                            \
    ENCResult ENCiConvertString##from##To##to(ToChar* dest, s32* destSize, const FromChar* src, s32* srcSize,          \
                                              ENCBreakType breakType, s32* state)

#define TO_UNICODE(from) DECLARE_CONVERTER(from, u8, Unicode, u16)
#define FROM_UNICODE(to) DECLARE_CONVERTER(Unicode, u16, to, u8)

enum {
    UTF16_STATE_BIG_ENDIAN,
    UTF16_STATE_LITTLE_ENDIAN
};

// In base64 mode, the state of UTF-7 has up to 14 bits already read at the top and half of their count at the bottom
#define UTF7_STATE_INITIAL 0
#define UTF7_STATE_BASE64 0x8
#define UTF7_STATE_BITS_MASK 0xFFFC0000
#define UTF7_STATE_COUNT_MASK 0x7

FROM_UNICODE(Ascii);
TO_UNICODE(Ascii);
DECLARE_CONVERTER(Utf32, u32, Utf16, u16);
DECLARE_CONVERTER(Utf16, u16, Utf32, u32);
DECLARE_CONVERTER(Utf16, u16, Utf8, u8);
DECLARE_CONVERTER(Utf8, u8, Utf16, u16);
DECLARE_STATE_CONVERTER(Utf7, u8, Utf16, u16);
DECLARE_STATE_CONVERTER(Utf16, u16, Utf16, u16);

TO_UNICODE(Latin1);
FROM_UNICODE(Latin1);
TO_UNICODE(Latin2);
FROM_UNICODE(Latin2);
TO_UNICODE(Latin3);
FROM_UNICODE(Latin3);
TO_UNICODE(Greek);
FROM_UNICODE(Greek);
TO_UNICODE(Latin6);
FROM_UNICODE(Latin6);
TO_UNICODE(Latin9);
FROM_UNICODE(Latin9);
FROM_UNICODE(Win1252);
TO_UNICODE(Win1250);
TO_UNICODE(Win1253);
TO_UNICODE(Macroman);
TO_UNICODE(Macgreek);
TO_UNICODE(Macce);
TO_UNICODE(Ibm850);
TO_UNICODE(Ibm852);

// Character sets that ISO-2022-JP switches between with escape sequences
enum {
    JIS_STATE_INVALID,
    JIS_STATE_ASCII,
    JIS_STATE_ROMAN,
    JIS_STATE_KATAKANA,
    JIS_STATE_KANJI_1978,
    JIS_STATE_KANJI_1983,
    JIS_STATE_KANJI_1990,
    JIS_STATE_7
};

TO_UNICODE(Sjis);
FROM_UNICODE(Sjis);
DECLARE_STATE_CONVERTER(Jis, u8, Unicode, u16);
DECLARE_STATE_CONVERTER(Unicode, u16, Jis, u8);
TO_UNICODE(Gb2312);
FROM_UNICODE(Gb2312);
TO_UNICODE(Uhc);
FROM_UNICODE(Uhc);

// Whether the tables of each language are in the program
extern BOOL enc_tbl_jp_loaded;
extern BOOL enc_tbl_kr_loaded;
extern BOOL enc_tbl_uhc_loaded;
extern BOOL enc_tbl_cn_loaded;

#ifdef __cplusplus
}
#endif

#endif
