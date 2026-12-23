#include "revolution/enc/ENCInternal.h"
#include "string.h"

#define MAX_NAME 24

// A mistake of the original: this leaves out the last two encodings, IBM850 and IBM852
#define ENCODING_COUNT 24

typedef struct EncodingInfo {
    u32 width; // Bytes of its smallest unit
    BOOL is7Bit;
    const char name[16];
} EncodingInfo;

// Entry of a hash table of names. The hash is the sum of the letters, and `next` is where to look next, or the entry
// itself at the end of a chain.
typedef struct EncodingName {
    const char name[MAX_NAME];
    ENCEncoding encoding;
    int next;
} EncodingName;

static ENCEncoding findEncoding(const EncodingName* table, int tableSize, const u8* name);
static ENCResult convertToUnicode(ENCContext* context, u16* dest, s32* destSize, const void* src, s32* srcSize);
static ENCResult convertFromUnicode(ENCContext* context, void* dest, s32* destSize, const u16* src, s32* srcSize);

const EncodingInfo encoding_array[] = {
    { 0, FALSE, "" },
    { 1, TRUE, "US-ASCII" },
    { 1, FALSE, "UTF-8" },
    { 2, FALSE, "UTF-16BE" },
    { 4, FALSE, "UTF-32BE" },
    { 1, FALSE, "ISO-8859-1" },
    { 1, FALSE, "ISO-8859-2" },
    { 1, FALSE, "ISO-8859-3" },
    { 1, FALSE, "ISO-8859-7" },
    { 1, FALSE, "ISO-8859-10" },
    { 1, FALSE, "ISO-8859-15" },
    { 1, TRUE, "ISO-2022-JP" },
    { 1, FALSE, "Shift_JIS" },
    { 1, FALSE, "windows-1252" },
    { 1, FALSE, "EUC-KR" },
    { 1, FALSE, "GB2312" },
    { 1, TRUE, "UTF-7" },
    { 2, FALSE, "UTF-16" },
    { 2, FALSE, "UTF-16LE" },
    { 1, FALSE, "windows-1250" },
    { 1, FALSE, "windows-1253" },
    { 1, FALSE, "macintosh" },
    { 1, FALSE, "x-mac-greek" },
    { 1, FALSE, "x-mac-ce" },
    { 1, FALSE, "IBM850" },
    { 1, FALSE, "IBM852" },
};

// In lowercase, with only letters and numbers
const EncodingName encoding_table[] = {
    { "iso885910", ENC_ISO_8859_10, 0 },
    { "iso88591windows30latin1", ENC_WINDOWS_1252, 1 },
    { "utf16le", ENC_UTF_16LE, 65 },
    { "utf7", ENC_UTF_7, 3 },
    { "utf8", ENC_UTF_8, 4 },
    { "ascii", ENC_US_ASCII, 0 },
    { "iso885915", ENC_ISO_8859_15, 116 },
    { "iso10646ucs2be", ENC_UTF_16BE, 60 },
    { "iso646irv1991", ENC_US_ASCII, 8 },
    { "iso10646ucs4be", ENC_UTF_32BE, 101 },
    { "greek", ENC_ISO_8859_7, 6 },
    { "ansix341968", ENC_US_ASCII, 12 },
    { "ansix341986", ENC_US_ASCII, 12 },
    { "isolatin1", ENC_ISO_8859_1, 13 },
    { "iso10646ucsbasic", ENC_UTF_16BE, 40 },
    { "isolatin3", ENC_ISO_8859_3, 15 },
    { "iso646us", ENC_US_ASCII, 16 },
    { "iso10646ucs2le", ENC_UTF_16LE, 17 },
    { "isolatin6", ENC_ISO_8859_10, 18 },
    { "cp1200", ENC_UTF_16, 19 },
    { "isoir6", ENC_US_ASCII, 20 },
    { "unicode11utf8", ENC_UTF_8, 25 },
    { "iso2022jp1", ENC_ISO_2022_JP, 96 },
    { "iso2022jp2", ENC_ISO_2022_JP, 23 },
    { "cp1250", ENC_WINDOWS_1250, 24 },
    { "unicode20utf8", ENC_UTF_8, 25 },
    { "cp1252", ENC_WINDOWS_1252, 26 },
    { "cp1253", ENC_WINDOWS_1253, 27 },
    { "l1", ENC_ISO_8859_1, 126 },
    { "l2", ENC_ISO_8859_2, 29 },
    { "l3", ENC_ISO_8859_3, 128 },
    { "unicode20", ENC_UTF_16BE, 31 },
    { "unicode20utf16", ENC_UTF_16BE, 107 },
    { "l6", ENC_ISO_8859_10, 117 },
    { "unicodeascii", ENC_UTF_16BE, 52 },
    { "iso10646", ENC_UTF_16BE, 35 },
    { "iso10646unicodelatin1", ENC_UTF_16BE, 36 },
    { "ucs4be", ENC_UTF_32BE, 43 },
    { "unicodelatin1", ENC_UTF_16BE, 38 },
    { "ibm819", ENC_ISO_8859_1, 39 },
    { "isolatin2", ENC_ISO_8859_2, 106 },
    { "isoir101", ENC_ISO_8859_2, 53 },
    { "windows949", ENC_EUC_KR, 111 },
    { "greek8", ENC_ISO_8859_7, 43 },
    { "ecma118", ENC_ISO_8859_7, 73 },
    { "iso885911987", ENC_ISO_8859_1, 80 },
    { "iso885921987", ENC_ISO_8859_2, 122 },
    { "mac", ENC_MACINTOSH, 47 },
    { "iso885931988", ENC_ISO_8859_3, 48 },
    { "utf32", ENC_UTF_32BE, 49 },
    { "isoir100", ENC_ISO_8859_1, 50 },
    { "utf16", ENC_UTF_16, 41 },
    { "isolatingreek", ENC_ISO_8859_7, 52 },
    { "iso885971987", ENC_ISO_8859_7, 53 },
    { "sjis", ENC_SHIFT_JIS, 55 },
    { "suneugreek", ENC_ISO_8859_7, 55 },
    { "mscp932", ENC_SHIFT_JIS, 56 },
    { "macgreek", ENC_X_MAC_GREEK, 57 },
    { "isoir126", ENC_ISO_8859_7, 58 },
    { "isoir109", ENC_ISO_8859_3, 59 },
    { "mskanji ", ENC_SHIFT_JIS, 60 },
    { "windows31j", ENC_SHIFT_JIS, 61 },
    { "isoir157", ENC_ISO_8859_15, 104 },
    { "macintosh", ENC_MACINTOSH, 100 },
    { "ucs2be", ENC_UTF_16BE, 64 },
    { "iso88591windows31latin1", ENC_WINDOWS_1252, 65 },
    { "iso10646ucs2", ENC_UTF_16BE, 37 },
    { "unicode11", ENC_UTF_16BE, 31 },
    { "iso10646ucs4", ENC_UTF_32BE, 68 },
    { "latin1", ENC_ISO_8859_1, 69 },
    { "latin2", ENC_ISO_8859_2, 81 },
    { "latin3", ENC_ISO_8859_3, 21 },
    { "macroman", ENC_MACINTOSH, 35 },
    { "windows30latin1", ENC_WINDOWS_1252, 73 },
    { "latin6", ENC_ISO_8859_10, 93 },
    { "cp65000", ENC_UTF_7, 75 },
    { "windows1250", ENC_WINDOWS_1250, 76 },
    { "latin9", ENC_ISO_8859_15, 56 },
    { "windows1252", ENC_WINDOWS_1252, 16 },
    { "windows1253", ENC_WINDOWS_1253, 79 },
    { "windows31latin1", ENC_WINDOWS_1252, 80 },
    { "unicode11utf7", ENC_UTF_7, 91 },
    { "ibm850", ENC_IBM850, 61 },
    { "elot928", ENC_ISO_8859_7, 83 },
    { "ibm852", ENC_IBM852, 84 },
    { "ibm367", ENC_US_ASCII, 85 },
    { "iso88591", ENC_ISO_8859_1, 86 },
    { "iso88592", ENC_ISO_8859_2, 39 },
    { "iso88593", ENC_ISO_8859_3, 20 },
    { "iso8859101992", ENC_ISO_8859_15, 89 },
    { "chinese", ENC_GB2312, 90 },
    { "unicode20utf7", ENC_UTF_7, 91 },
    { "iso88597", ENC_ISO_8859_7, 11 },
    { "ucs2le", ENC_UTF_16LE, 93 },
    { "shiftjis", ENC_SHIFT_JIS, 94 },
    { "pcp852", ENC_IBM852, 95 },
    { "euckr", ENC_EUC_KR, 96 },
    { "ksc56011987", ENC_EUC_KR, 97 },
    { "iso10646j1", ENC_UTF_16BE, 98 },
    { "ksc56011989", ENC_EUC_KR, 99 },
    { "isoir149", ENC_EUC_KR, 100 },
    { "ksc5601", ENC_EUC_KR, 101 },
    { "iso2022jp", ENC_ISO_2022_JP, 102 },
    { "us", ENC_US_ASCII, 34 },
    { "uhc", ENC_EUC_KR, 104 },
    { "cp949", ENC_EUC_KR, 105 },
    { "gb2312", ENC_GB2312, 109 },
    { "gb231280", ENC_GB2312, 107 },
    { "usascii", ENC_US_ASCII, 108 },
    { "isoir58", ENC_GB2312, 109 },
    { "cp850", ENC_IBM850, 36 },
    { "iso58gb231280", ENC_GB2312, 111 },
    { "cp852", ENC_IBM852, 112 },
    { "cp367", ENC_US_ASCII, 113 },
    { "utf8n", ENC_UTF_8, 114 },
    { "cp819", ENC_ISO_8859_1, 115 },
    { "euccn", ENC_GB2312, 116 },
    { "iso88592windowslatin2", ENC_WINDOWS_1250, 117 },
    { "macce", ENC_X_MAC_CE, 32 },
    { "utf32be", ENC_UTF_32BE, 105 },
    { "ibm1200", ENC_UTF_16, 120 },
    { "utf16be", ENC_UTF_16BE, 121 },
    { "windows31latin2", ENC_WINDOWS_1250, 122 },
    { "ucs2", ENC_UTF_16BE, 127 },
    { "korean", ENC_EUC_KR, 124 },
    { "ucs4", ENC_UTF_32BE, 125 },
    { "850", ENC_IBM850, 126 },
    { "pc850multilingual", ENC_IBM850, 127 },
    { "852", ENC_IBM852, 128 },
};

BOOL enc_tbl_kr_loaded = TRUE;
BOOL enc_tbl_uhc_loaded = TRUE;
BOOL enc_tbl_cn_loaded = TRUE;

ENCResult ENCInitContext(ENCContext* context) {
    ENCiRegisterVersion();

    if (context == NULL) {
        return ENC_ERR_INVALID_PARAM;
    }

    context->encoding = ENC_NONE;
    context->breakType = ENC_BR_KEEP;
    context->state = 0;
    context->noMap = ENC_ALT_STOP;
    context->invalid = ENC_ALT_STOP;
    return ENC_OK;
}

ENCResult ENCSetExternalEncoding(ENCContext* context, const char* name) {
    if (context == NULL || name == NULL) {
        return ENC_ERR_INVALID_PARAM;
    }

    context->encoding =
        findEncoding(encoding_table, sizeof(encoding_table) / sizeof(encoding_table[0]), (const u8*)name);
    if (context->encoding == ENC_NONE) {
        return ENC_ERR_UNKNOWN_ENCODING;
    }

    if (!enc_tbl_jp_loaded && (context->encoding == ENC_SHIFT_JIS || context->encoding == ENC_ISO_2022_JP)) {
        return ENC_ERR_UNSUPPORTED;
    }
    if (!enc_tbl_kr_loaded && !enc_tbl_uhc_loaded && context->encoding == ENC_EUC_KR) {
        return ENC_ERR_UNSUPPORTED;
    }
    if (!enc_tbl_cn_loaded && context->encoding == ENC_GB2312) {
        return ENC_ERR_UNSUPPORTED;
    }

    if (context->encoding == ENC_UTF_16BE || context->encoding == ENC_UTF_16) {
        context->state = UTF16_STATE_BIG_ENDIAN;
    } else if (context->encoding == ENC_UTF_16LE) {
        context->state = UTF16_STATE_LITTLE_ENDIAN;
    } else if (context->encoding == ENC_ISO_2022_JP) {
        context->state = JIS_STATE_ASCII;
    } else if (context->encoding == ENC_UTF_7) {
        context->state = UTF7_STATE_INITIAL;
    } else {
        context->state = 0;
    }
    return ENC_OK;
}

ENCResult ENCSetAlternativeCharacter(ENCContext* context, u16 noMap, u16 invalid) {
    if (context == NULL) {
        return ENC_ERR_INVALID_PARAM;
    }

    context->noMap = noMap;
    context->invalid = invalid;
    return ENC_OK;
}

ENCResult ENCConvertToInternalEncoding(ENCContext* context, u16* dest, s32* destSize, const void* src, s32* srcSize) {
    ENCResult result;
    u32 width;
    s32 destPart;
    s32 srcPart;
    s32 destCount;
    s32 srcCount;

    if (context == NULL || context->breakType < ENC_BR_KEEP || context->breakType > ENC_BR_LF) {
        return ENC_ERR_INVALID_PARAM;
    }
    if (context->encoding <= ENC_NONE || context->encoding >= ENCODING_COUNT) {
        return ENC_ERR_UNKNOWN_ENCODING;
    }
    if (destSize == NULL || srcSize == NULL) {
        return ENC_ERR_INVALID_PARAM;
    }

    width = encoding_array[context->encoding].width;

    if (dest != NULL && *destSize > 0) {
        *destSize /= sizeof(*dest);
    }
    if (*srcSize > 0) {
        *srcSize /= width;
    }

    destPart = *destSize;
    srcPart = *srcSize;
    destCount = 0;
    srcCount = 0;

    result = convertToUnicode(context, dest, &destPart, src, &srcPart);

    // Go on after each character that stopped the conversion, if the caller chose what to do with them
    while (result != ENC_OK) {
        u16 replacement = 0;

        if ((result != ENC_ERR_NO_MAP_RULE || !context->noMap) &&
            (result != ENC_ERR_INVALID_FORMAT || !context->invalid)) {
            break;
        }

        destCount += destPart;
        srcCount += srcPart;
        destPart = *destSize - destCount;
        srcPart = *srcSize > 0 ? *srcSize - srcCount : *srcSize;

        {
            u32 skipped;

            ENCGetNextCharacterWidth(context, (const u8*)src + srcCount, &skipped);
            srcCount += skipped / width;
            srcPart = srcPart > 0 ? srcPart - skipped / width : srcPart;
        }

        if (result == ENC_ERR_INVALID_FORMAT && context->invalid != ENC_ALT_SKIP) {
            replacement = context->invalid;
        } else if (result == ENC_ERR_NO_MAP_RULE && context->noMap != ENC_ALT_SKIP) {
            replacement = context->noMap;
        }

        if (replacement) {
            if (dest) {
                dest[destCount] = replacement;
                destPart--;
            }
            destCount++;
        }

        if (dest) {
            result = convertToUnicode(context, dest + destCount, &destPart, (const u8*)src + srcCount, &srcPart);
        } else {
            result = convertToUnicode(context, NULL, &destPart, (const u8*)src + srcCount, &srcPart);
        }
    }

    *destSize = destCount + destPart;
    *srcSize = srcCount + srcPart;

    if (*destSize > 0) {
        *destSize *= sizeof(*dest);
    }
    if (srcSize != NULL && *srcSize > 0) {
        *srcSize *= width;
    }
    return result;
}

ENCResult ENCConvertFromInternalEncoding(ENCContext* context, void* dest, s32* destSize, const u16* src, s32* srcSize) {
    ENCResult result;
    u32 width;
    s32 destPart;
    s32 srcPart;
    s32 destCount;
    s32 srcCount;

    if (context == NULL || context->breakType < ENC_BR_KEEP || context->breakType > ENC_BR_LF) {
        return ENC_ERR_INVALID_PARAM;
    }
    if (context->encoding <= ENC_NONE || context->encoding >= ENCODING_COUNT) {
        return ENC_ERR_UNKNOWN_ENCODING;
    }
    if (context->encoding >= ENC_UTF_7) {
        return ENC_ERR_UNSUPPORTED;
    }
    if (srcSize == NULL) {
        return ENC_ERR_INVALID_PARAM;
    }

    width = encoding_array[context->encoding].width;

    if (dest != NULL && *destSize > 0) {
        *destSize /= width;
    }
    if (*srcSize > 0) {
        *srcSize /= sizeof(*src);
    }

    destPart = *destSize;
    srcPart = *srcSize;
    destCount = 0;
    srcCount = 0;

    result = convertFromUnicode(context, dest, &destPart, src, &srcPart);

    while ((result == ENC_ERR_NO_MAP_RULE && context->noMap != ENC_ALT_STOP) ||
           (result == ENC_ERR_INVALID_FORMAT && context->invalid != ENC_ALT_STOP)) {
        u16 replacement = 0;

        destCount += destPart;
        srcCount += srcPart;
        destPart = *destSize - destCount;
        srcCount++;
        srcPart = *srcSize > 0 ? *srcSize - srcCount : *srcSize;

        if (result == ENC_ERR_INVALID_FORMAT && context->invalid != ENC_ALT_SKIP) {
            replacement = context->invalid;
        } else if (result == ENC_ERR_NO_MAP_RULE && context->noMap != ENC_ALT_SKIP) {
            replacement = context->noMap;
        }

        if (replacement) {
            s32 replacementSize = 1;

            if (dest) {
                result = convertFromUnicode(context, (u8*)dest + destCount, &destPart, &replacement, &replacementSize);
            } else {
                result = convertFromUnicode(context, NULL, &destPart, &replacement, &replacementSize);
            }
            if (result != ENC_OK) {
                break;
            }

            destCount += destPart;
            destPart = *destSize - destCount;
        }

        if (dest) {
            result = convertFromUnicode(context, (u8*)dest + destCount, &destPart, src + srcCount, &srcPart);
        } else {
            result = convertFromUnicode(context, NULL, &destPart, src + srcCount, &srcPart);
        }
    }

    *destSize = destCount + destPart;
    *srcSize = srcCount + srcPart;

    if (*destSize > 0) {
        *destSize *= width;
    }
    if (srcSize != NULL && *srcSize > 0) {
        *srcSize *= sizeof(*src);
    }
    return result;
}

static ENCEncoding findEncoding(const EncodingName* table, int tableSize, const u8* name) {
    int i;
    u8 key[MAX_NAME];
    int hash = 0;
    s32 length = 0;

    // Skip the prefixes "x-" and "cs"
    if (((name[0] == 'x' || name[0] == 'X') && name[1] == '-') ||
        ((name[0] == 'c' || name[0] == 'C') && (name[1] == 's' || name[1] == 'S'))) {
        i = 2;
    } else {
        i = 0;
    }

    while (length < MAX_NAME) {
        u8 c = name[i];

        if (c == '\0') {
            key[length++] = '\0';
            break;
        }
        if ((c >= '0' && c < '9' + 1) || (c > 'a' - 1 && c <= 'z')) {
            key[length++] = c;
        } else if (c > 'A' - 1 && c <= 'Z') {
            key[length++] = c + 0x20u;
        }
        i++;
    }

    for (i = 0; i < length; i++) {
        hash += key[i];
    }

    {
        s32 index;

        for (index = hash % tableSize; strncmp((char*)key, table[index].name, MAX_NAME) != 0;
             index = table[index].next) {
            if (index == table[index].next) {
                return ENC_NONE;
            }
        }
        return table[index].encoding;
    }
}

ENCResult ENCGetNextCharacterWidth(ENCContext* context, const void* src, u32* width) {
    if (context == NULL || src == NULL || width == NULL) {
        return ENC_ERR_INVALID_PARAM;
    }
    if (context->encoding <= ENC_NONE || context->encoding >= ENCODING_COUNT) {
        return ENC_ERR_UNKNOWN_ENCODING;
    }

    switch (context->encoding) {
        case ENC_NONE:
            return ENC_ERR_UNKNOWN_ENCODING;
        case ENC_US_ASCII:
            *width = 1;
            break;
        case ENC_UTF_8:
            *width = 1;
            break;
        case ENC_UTF_16BE: {
            u16 c;

            // Never used, here and in the other UTF-16 encodings
            memcpy(&c, src, sizeof(c));
            *width = 2;
            break;
        }
        case ENC_UTF_32BE:
            *width = 4;
            break;
        case ENC_ISO_8859_1:
        case ENC_ISO_8859_2:
        case ENC_ISO_8859_3:
        case ENC_ISO_8859_7:
        case ENC_ISO_8859_10:
        case ENC_ISO_8859_15:
            *width = 1;
            break;
        case ENC_ISO_2022_JP:
            if (*(const u8*)src == '\x1b') {
                *width = 0;
                break;
            }
            switch (context->state) {
                case JIS_STATE_INVALID:
                case JIS_STATE_ASCII:
                case JIS_STATE_ROMAN:
                case JIS_STATE_KATAKANA:
                    *width = 1;
                    break;
                case JIS_STATE_KANJI_1978:
                case JIS_STATE_KANJI_1983:
                case JIS_STATE_KANJI_1990:
                case JIS_STATE_7:
                    *width = 2;
                    break;
                default:
                    *width = 1;
                    break;
            }
            break;
        case ENC_SHIFT_JIS:
            if (*(const u8*)src >= 0x81 && *(const u8*)src <= 0xFC) {
                *width = 2;
            } else {
                *width = 1;
            }
            break;
        case ENC_WINDOWS_1252:
            *width = 1;
            break;
        case ENC_UTF_7:
            *width = 1;
            break;
        case ENC_UTF_16:
        case ENC_UTF_16LE: {
            u16 c;

            if (context->state == UTF16_STATE_BIG_ENDIAN) {
                memcpy(&c, src, sizeof(c));
            } else {
                c = ((const u8*)src)[1] << 8 | ((const u8*)src)[0];
            }
            *width = 2;
            break;
        }
        case ENC_WINDOWS_1250:
        case ENC_WINDOWS_1253:
        case ENC_MACINTOSH:
        case ENC_X_MAC_GREEK:
        case ENC_X_MAC_CE:
        case ENC_IBM850:
        case ENC_IBM852:
            *width = 1;
            break;
        case ENC_EUC_KR:
        case ENC_GB2312:
            if (*(const u8*)src >= 0x81 && *(const u8*)src <= 0xFE) {
                *width = 2;
            } else {
                *width = 1;
            }
            break;
        default:
            return ENC_ERR_UNSUPPORTED;
    }
    return ENC_OK;
}

static ENCResult convertToUnicode(ENCContext* context, u16* dest, s32* destSize, const void* src, s32* srcSize) {
    switch (context->encoding) {
        case ENC_NONE:
            return ENC_ERR_UNKNOWN_ENCODING;
        case ENC_US_ASCII:
            return ENCiConvertStringAsciiToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_UTF_8:
            return ENCiConvertStringUtf8ToUtf16(dest, destSize, src, srcSize, context->breakType);
        case ENC_UTF_16BE:
            return ENCiConvertStringUtf16ToUtf16(dest, destSize, src, srcSize, context->breakType, &context->state);
        case ENC_UTF_32BE:
            return ENCiConvertStringUtf32ToUtf16(dest, destSize, src, srcSize, context->breakType);
        case ENC_ISO_8859_1:
            return ENCiConvertStringLatin1ToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_ISO_8859_2:
            return ENCiConvertStringLatin2ToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_ISO_8859_3:
            return ENCiConvertStringLatin3ToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_ISO_8859_7:
            return ENCiConvertStringGreekToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_ISO_8859_10:
            return ENCiConvertStringLatin6ToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_ISO_8859_15:
            return ENCiConvertStringLatin9ToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_ISO_2022_JP:
            return ENCiConvertStringJisToUnicode(dest, destSize, src, srcSize, context->breakType, &context->state);
        case ENC_SHIFT_JIS:
            return ENCiConvertStringSjisToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_WINDOWS_1252:
            return ENCiConvertStringLatin1ToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_EUC_KR:
            return ENCiConvertStringUhcToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_GB2312:
            return ENCiConvertStringGb2312ToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_UTF_7:
            return ENCiConvertStringUtf7ToUtf16(dest, destSize, src, srcSize, context->breakType, &context->state);
        case ENC_UTF_16:
            return ENCiConvertStringUtf16ToUtf16(dest, destSize, src, srcSize, context->breakType, &context->state);
        case ENC_UTF_16LE:
            return ENCiConvertStringUtf16ToUtf16(dest, destSize, src, srcSize, context->breakType, &context->state);
        case ENC_WINDOWS_1250:
            return ENCiConvertStringWin1250ToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_WINDOWS_1253:
            return ENCiConvertStringWin1253ToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_MACINTOSH:
            return ENCiConvertStringMacromanToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_X_MAC_GREEK:
            return ENCiConvertStringMacgreekToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_X_MAC_CE:
            return ENCiConvertStringMacceToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_IBM850:
            return ENCiConvertStringIbm850ToUnicode(dest, destSize, src, srcSize, context->breakType);
        case ENC_IBM852:
            return ENCiConvertStringIbm852ToUnicode(dest, destSize, src, srcSize, context->breakType);
        default:
            return ENC_ERR_UNSUPPORTED;
    }
}

static ENCResult convertFromUnicode(ENCContext* context, void* dest, s32* destSize, const u16* src, s32* srcSize) {
    switch (context->encoding) {
        case ENC_NONE:
            return ENC_ERR_UNKNOWN_ENCODING;
        case ENC_US_ASCII:
            return ENCiConvertStringUnicodeToAscii(dest, destSize, src, srcSize, context->breakType);
        case ENC_UTF_8:
            return ENCiConvertStringUtf16ToUtf8(dest, destSize, src, srcSize, context->breakType);
        case ENC_UTF_16BE:
            return ENCiConvertStringUtf16ToUtf16(dest, destSize, src, srcSize, context->breakType, &context->state);
        case ENC_UTF_32BE:
            return ENCiConvertStringUtf16ToUtf32(dest, destSize, src, srcSize, context->breakType);
        case ENC_ISO_8859_1:
            return ENCiConvertStringUnicodeToLatin1(dest, destSize, src, srcSize, context->breakType);
        case ENC_ISO_8859_2:
            return ENCiConvertStringUnicodeToLatin2(dest, destSize, src, srcSize, context->breakType);
        case ENC_ISO_8859_3:
            return ENCiConvertStringUnicodeToLatin3(dest, destSize, src, srcSize, context->breakType);
        case ENC_ISO_8859_7:
            return ENCiConvertStringUnicodeToGreek(dest, destSize, src, srcSize, context->breakType);
        case ENC_ISO_8859_10:
            return ENCiConvertStringUnicodeToLatin6(dest, destSize, src, srcSize, context->breakType);
        case ENC_ISO_8859_15:
            return ENCiConvertStringUnicodeToLatin9(dest, destSize, src, srcSize, context->breakType);
        case ENC_ISO_2022_JP:
            return ENCiConvertStringUnicodeToJis(dest, destSize, src, srcSize, context->breakType, &context->state);
        case ENC_SHIFT_JIS:
            return ENCiConvertStringUnicodeToSjis(dest, destSize, src, srcSize, context->breakType);
        case ENC_WINDOWS_1252:
            return ENCiConvertStringUnicodeToWin1252(dest, destSize, src, srcSize, context->breakType);
        case ENC_EUC_KR:
            return ENCiConvertStringUnicodeToUhc(dest, destSize, src, srcSize, context->breakType);
        case ENC_GB2312:
            return ENCiConvertStringUnicodeToGb2312(dest, destSize, src, srcSize, context->breakType);
        default:
            return ENC_ERR_UNSUPPORTED;
    }
}
