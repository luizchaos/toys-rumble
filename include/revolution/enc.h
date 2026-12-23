#ifndef REVOLUTION_ENC_H
#define REVOLUTION_ENC_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// Conversion between text encodings. "Unicode" here is big-endian UTF-16, the internal encoding of the library.

typedef enum ENCResult {
    ENC_OK = 0,
    ENC_ERR_NO_BUF_LEFT = -1,
    ENC_ERR_NO_MAP_RULE = -2, // The character does not exist in the other encoding
    ENC_ERR_INVALID_PARAM = -3,
    ENC_ERR_INVALID_FORMAT = -4,
    ENC_ERR_UNKNOWN_ENCODING = -5,
    ENC_ERR_UNSUPPORTED = -6
} ENCResult;

typedef enum ENCEncoding {
    ENC_NONE,
    ENC_US_ASCII,
    ENC_UTF_8,
    ENC_UTF_16BE,
    ENC_UTF_32BE,
    ENC_ISO_8859_1,
    ENC_ISO_8859_2,
    ENC_ISO_8859_3,
    ENC_ISO_8859_7,
    ENC_ISO_8859_10,
    ENC_ISO_8859_15,
    ENC_ISO_2022_JP,
    ENC_SHIFT_JIS,
    ENC_WINDOWS_1252,
    ENC_EUC_KR,
    ENC_GB2312,
    // Text can be read from the encodings below, but not written to them
    ENC_UTF_7,
    ENC_UTF_16,
    ENC_UTF_16LE,
    ENC_WINDOWS_1250,
    ENC_WINDOWS_1253,
    ENC_MACINTOSH,
    ENC_X_MAC_GREEK,
    ENC_X_MAC_CE,
    ENC_IBM850,
    ENC_IBM852
} ENCEncoding;

// What line breaks become
typedef enum ENCBreakType {
    ENC_BR_KEEP,
    ENC_BR_CRLF,
    ENC_BR_CR,
    ENC_BR_LF
} ENCBreakType;

// Values of `noMap` and `invalid` other than a character
#define ENC_ALT_STOP 0x0000
#define ENC_ALT_SKIP 0xFFFF

typedef struct ENCContext {
    ENCEncoding encoding;
    ENCBreakType breakType;
    s32 state;   // Mode of encodings that switch between character sets
    u16 noMap;   // Written in place of characters that the other encoding lacks
    u16 invalid; // Written in place of malformed characters
} ENCContext;

ENCResult ENCInitContext(ENCContext* context);
ENCResult ENCSetExternalEncoding(ENCContext* context, const char* name);
ENCResult ENCSetAlternativeCharacter(ENCContext* context, u16 noMap, u16 invalid);

// The sizes are in bytes. They go in as the space available and come out as the bytes used. A negative size of `src`
// means that a null character ends it, and a NULL `dest` only measures.
ENCResult ENCConvertToInternalEncoding(ENCContext* context, u16* dest, s32* destSize, const void* src, s32* srcSize);
ENCResult ENCConvertFromInternalEncoding(ENCContext* context, void* dest, s32* destSize, const u16* src, s32* srcSize);
ENCResult ENCGetNextCharacterWidth(ENCContext* context, const void* src, u32* width);

// The sizes are in characters
ENCResult ENCConvertStringSjisToUnicode(u16* dest, s32* destSize, const u8* src, s32* srcSize);
ENCResult ENCConvertStringUnicodeToSjis(u8* dest, s32* destSize, const u16* src, s32* srcSize);

#ifdef __cplusplus
}
#endif

#endif
