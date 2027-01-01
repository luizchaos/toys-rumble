#include "revolution/fa_internal.h"

void FaStringSetEncoding(FaString* string, u32 encoding) {
    string->encoding = encoding;
}

u32 FaStringGetEncoding(FaString* string) {
    return string->encoding;
}

void FaStringSetMark(FaString* string, const s8* mark) {
    if (string->encoding == FA_ENCODING_NARROW || mark == 0) {
        string->mark = string->start;
    } else {
        string->mark = mark;
    }
}

const s8* FaStringGetPosition(FaString* string, u32 position) {
    if (position == FA_POSITION_START) {
        return string->start;
    }
    if (position == FA_POSITION_END) {
        return string->end;
    }
    return string->mark;
}

// In the narrow encoding it looks at the first character only
void FaStringSkip(FaString* string, s16 count) {
    s16 i;
    s16 offset = 0;
    s32 width;
    const s8* narrow;
    const u16* wide;
    if (FaStringGetEncoding(string) == FA_ENCODING_NARROW) {
        narrow = string->start;
        while (count != 0) {
            if (gFaVolumeSet.charCode.isWide(*narrow, 1)) {
                offset++;
            }
            offset++;
            count--;
        }
    } else {
        wide = (const u16*)string->start;
        for (i = 0; i < count; i++) {
            width = gFaVolumeSet.charCode.getUnicodeWidth(wide);
            wide += width;
            offset += (s16)width;
        }
    }
    string->start += offset;
}

s32 FaStringInit(FaString* string, const s8* text, u32 encoding) {
    if (encoding == FA_ENCODING_NARROW) {
        string->start = text;
        string->end = text + FaStrLen(text);
    } else if (encoding == FA_ENCODING_UNICODE) {
        string->start = text;
        string->end = text + FaWideLen((const u16*)text) * sizeof(u16);
    }
    FaStringSetEncoding(string, encoding);
    return 0;
}

u16 FaStringGetSize(FaString* string) {
    return string->end - string->start;
}

u16 FaStringGetLength(FaString* string, u32 position) {
    const s8* text;
    u16 length;
    if (position == FA_POSITION_START) {
        text = string->start;
    } else {
        text = string->end;
    }
    if (string->encoding == FA_ENCODING_NARROW) {
        for (length = 0; *text != 0; length++) {
            if (gFaVolumeSet.charCode.isWide(*text, 1)) {
                text++;
            }
            text++;
        }
    } else {
        for (length = 0; text[0] != 0 || text[1] != 0; length++) {
            text += gFaVolumeSet.charCode.getUnicodeWidth((const u16*)text);
        }
    }
    return length;
}

s32 FaStringCompare(const FaString* string, const s8* text) {
    u16 c;
    const u16* wide;
    s32 result;
    if (string->encoding == FA_ENCODING_NARROW) {
        result = FaStrCompare(string->start, text);
    } else {
        wide = (const u16*)string->start;
        do {
            gFaVolumeSet.charCode.toUnicode(text, &c);
            text++;
            if (*wide++ != c) {
                break;
            }
        } while (wide[-1] != 0 && c != 0);
        result = wide[-1] - c;
    }
    return result;
}

s32 FaStringCompareAt(FaString* string, const s8* text, u32 position, s32 offset, u16 length) {
    u16 c;
    const u16* wide;
    const s8* narrow;
    s32 result;
    if (string->encoding == FA_ENCODING_NARROW || position == FA_POSITION_MARK) {
        if (position == FA_POSITION_START) {
            narrow = string->start + offset;
        } else if (position == FA_POSITION_END) {
            narrow = string->end + offset;
        } else {
            narrow = string->mark + offset;
        }
        result = FaStrCompareN(narrow, text, length);
    } else {
        if (position == FA_POSITION_START) {
            wide = (const u16*)string->start + offset;
        } else {
            wide = (const u16*)string->end + offset;
        }
        do {
            gFaVolumeSet.charCode.toUnicode(text, &c);
            text++;
            length--;
            if (*wide++ != c || length == 0) {
                break;
            }
        } while (wide[-1] != 0 && c != 0);
        result = wide[-1] - c;
    }
    return result;
}

// The wide characters go to `dst` in little endian
void FaStringToUpper(FaString* string, u16 length, s8* dst) {
    u16 c;
    const u16* wide;
    const s8* narrow;
    if (string->encoding == FA_ENCODING_NARROW) {
        for (narrow = string->start; length != 0 && *narrow != 0; narrow++, length--) {
            *dst++ = FaToUpper(*narrow);
        }
    } else {
        for (wide = (const u16*)string->start; length != 0 && *wide != 0; length--, wide++) {
            c = ('a' <= *wide && *wide <= 'z') ? *wide - ('a' - 'A') : *wide;
            dst[0] = c;
            dst[1] = c >> 8;
            dst += sizeof(u16);
        }
        *dst = 0;
    }
    *dst = 0;
}
