#include "revolution/hw_regs.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSFont.h"
#include "revolution/os/OSUtf.h"

#define OSPhysicalToCached(paddr) ((void*)((u32)(paddr) + 0x80000000))
#define OSRoundUp32B(x) (((u32)(x) + 31) & ~31)
#define OS_TV_FORMAT (*(u32*)OSPhysicalToCached(0xCC))

#define ROM_SIZE_SJIS 0x4D000
#define ROM_SIZE_ANSI 0x3000
#define ROM_OFFSET_SJIS 0x1AFF00
#define ROM_OFFSET_ANSI (ROM_OFFSET_SJIS + ROM_SIZE_SJIS)
#define ROM_READ_SIZE 256

#define DATA_SIZE_ANSI 0x20120
#define DATA_SIZE_SJIS 0x120F00

#define VI_DTV_JAPANESE 2

#define CHARS_PER_LEAD_BYTE 188
#define FIRST_KANJI_CODE 0x2BE

#define CHARS_IN_SHEET(font) ((font)->sheetColumn * (font)->sheetRow)
#define WIDTH_TABLE(font) ((u8*)(font) + (font)->widthTable)

typedef const char* (*FontParser)(u16 encode, const char* string, OSFontHeader** font, int* fontCode);

BOOL __OSReadROM(void* buffer, s32 length, s32 offset);

static u16 FontEncode = OS_FONT_ENCODE_NULL;
static OSFontHeader* FontDataAnsi;
static OSFontHeader* FontDataSjis;
static BOOL FixedPitch;
static FontParser ParseString;

static const char* ParseStringS(u16 encode, const char* string, OSFontHeader** font, int* fontCode);
static const char* ParseStringW(u16 encode, const char* string, OSFontHeader** font, int* fontCode);

static u16 HankakuToCode[] = {
#include "assets/revolution/os/HankakuToCode.typed.inc"
};

static u16 Zenkaku2Code[] = {
#include "assets/revolution/os/Zenkaku2Code.typed.inc"
};

static BOOL IsSjisLeadByte(u8 c) {
    return (0x81 <= c && c <= 0x9F) || (0xE0 <= c && c <= 0xFC);
}

static BOOL IsSjisTrailByte(u8 c) {
    return 0x40 <= c && c <= 0xFC && c != 0x7F;
}

static int GetFontCode(u16 encode, u16 code) {
    if (encode == OS_FONT_ENCODE_SJIS) {
        if (0x20 <= code && code <= 0xDF) {
            return HankakuToCode[code - 0x20];
        } else if (0x889E < code && code <= 0x9872) {
            int lead;
            int trail;

            lead = ((code >> 8) - 0x88) * CHARS_PER_LEAD_BYTE;
            trail = code & 0xFF;
            if (!IsSjisTrailByte((u8)trail)) {
                return 0;
            }
            trail -= 0x40;
            if (trail >= 0x40) {
                trail--;
            }
            return lead + trail + FIRST_KANJI_CODE;
        } else if (0x8140 <= code && code < 0x879E) {
            int lead;
            int trail;

            lead = ((code >> 8) - 0x81) * CHARS_PER_LEAD_BYTE;
            trail = code & 0xFF;
            if (!IsSjisTrailByte((u8)trail)) {
                return 0;
            }
            trail -= 0x40;
            if (trail >= 0x40) {
                trail--;
            }
            return Zenkaku2Code[lead + trail];
        }
    } else if (code > 0x20 && code < 0x100) {
        return code - 0x20;
    }
    return 0;
}

static void Decode(u8* src, u8* dst) {
    int i;
    int link;
    int from;
    int flagOffset;
    int to;
    int linkOffset;
    int chunkOffset;
    int count;
    int size;
    u32 flagsLeft;
    u32 flags;

    size = *(int*)&src[4];
    linkOffset = *(int*)&src[8];
    chunkOffset = *(int*)&src[12];

    to = 0;
    flagsLeft = 0;
    flagOffset = 16;
    do {
        if (flagsLeft == 0) {
            flags = *(u32*)&src[flagOffset];
            flagOffset += 4;
            flagsLeft = 32;
        }

        if (flags & 0x80000000) {
            dst[to++] = src[chunkOffset++];
        } else {
            link = (src[linkOffset] << 8) | src[linkOffset + 1];
            linkOffset += 2;
            from = to - (link & 0xFFF);
            count = link >> 12;
            if (count == 0) {
                count = src[chunkOffset++] + 18;
            } else {
                count += 2;
            }

            for (i = 0; i < count; i++, to++, from++) {
                dst[to] = dst[from - 1];
            }
        }

        flags <<= 1;
        --flagsLeft;
    } while (to < size);
}

static u32 GetFontSize(u8* buffer) {
    if (buffer[0] == 'Y' && buffer[1] == 'a' && buffer[2] == 'y') {
        return *(u32*)&buffer[4];
    }
    return 0;
}

u16 OSGetFontEncode(void) {
    if (FontEncode != OS_FONT_ENCODE_NULL) {
        return FontEncode;
    }

    switch (OS_TV_FORMAT) {
    case 0:
        FontEncode = (u16)((VI_REGS[55] & VI_DTV_JAPANESE) ? OS_FONT_ENCODE_SJIS : OS_FONT_ENCODE_ANSI);
        break;
    default:
        FontEncode = OS_FONT_ENCODE_ANSI;
        break;
    }

    ParseString = ParseStringS;
    return FontEncode;
}

u16 OSSetFontEncode(u16 encode) {
    u16 previous = OSGetFontEncode();

    if (encode <= OS_FONT_ENCODE_UTF32) {
        FontEncode = encode;
        if (OS_FONT_ENCODE_UTF8 <= encode && encode <= OS_FONT_ENCODE_UTF32) {
            ParseString = ParseStringW;
        }
    }
    return previous;
}

static void ReadROM(void* buffer, int length, int offset) {
    int size;

    while (length > 0) {
        size = (length <= ROM_READ_SIZE) ? length : ROM_READ_SIZE;
        length -= size;
        while (!__OSReadROM(buffer, size, offset)) {
        }
        offset += size;
        buffer = (u8*)buffer + size;
    }
}

static u32 ReadFont(void* work, u16 encode, void* fontData) {
    u32 size;

    if (encode == OS_FONT_ENCODE_SJIS) {
        ReadROM(work, ROM_SIZE_SJIS, ROM_OFFSET_SJIS);
    } else {
        ReadROM(work, ROM_SIZE_ANSI, ROM_OFFSET_ANSI);
    }

    size = GetFontSize(work);
    if (size == 0) {
        return 0;
    }
    Decode(work, fontData);

    if (encode == OS_FONT_ENCODE_SJIS) {
        OSFontHeader* font = fontData;
        int fontCode;
        u8* imageSrc;
        int sheet;
        int numChars;
        int row;
        int column;
        int x;
        int y;
        u8* src;
        const u16 fixedT[4] = {0x2ABE, 0x003D, 0x003D, 0x003D};

        fontCode = GetFontCode(encode, 'T');
        sheet = fontCode / CHARS_IN_SHEET(font);
        numChars = fontCode - sheet * CHARS_IN_SHEET(font);
        row = numChars / font->sheetColumn;
        column = numChars - row * font->sheetColumn;
        row *= font->cellHeight;
        column *= font->cellWidth;

        imageSrc = (u8*)font + font->sheetImage;
        imageSrc += sheet * font->sheetSize / 2;

        for (y = 4; y < 8; ++y) {
            x = 0;
            src = imageSrc + (font->sheetWidth / 8) * 32 / 2 * ((row + y) / 8);
            src += 32 / 2 * ((column + x) / 8);
            src += (8 / 4) * ((row + y) % 8);
            src += ((column + x) % 8) / 4;
            *(u16*)src = fixedT[y - 4];
        }
    }
    return size;
}

u32 OSLoadFont(OSFontHeader* font, void* work) {
    u32 size;

    switch (OSGetFontEncode()) {
    case OS_FONT_ENCODE_ANSI:
        FontDataAnsi = font;
        size = ReadFont(work, OS_FONT_ENCODE_ANSI, FontDataAnsi);
        break;
    case OS_FONT_ENCODE_SJIS:
        FontDataSjis = font;
        size = ReadFont(work, OS_FONT_ENCODE_SJIS, FontDataSjis);
        break;
    case OS_FONT_ENCODE_UTF8:
    case OS_FONT_ENCODE_UTF16:
    case OS_FONT_ENCODE_UTF32:
        FontDataAnsi = font;
        size = ReadFont(work, OS_FONT_ENCODE_ANSI, FontDataAnsi);
        if (size != 0) {
            FontDataSjis = (OSFontHeader*)((u8*)FontDataAnsi + size);
            size += ReadFont(work, OS_FONT_ENCODE_SJIS, FontDataSjis);
        }
        break;
    default:
        size = 0;
        break;
    }
    return size;
}

static const char* ParseStringS(u16 encode, const char* string, OSFontHeader** outFont, int* fontCode) {
    OSFontHeader* font;
    u16 code = 0;

    switch (encode) {
    case OS_FONT_ENCODE_ANSI:
        font = FontDataAnsi;
        code = (u8)*string;
        if (code == '\0') {
            break;
        }
        ++string;
        break;
    case OS_FONT_ENCODE_SJIS:
        font = FontDataSjis;
        code = (u8)*string;
        if (code == '\0') {
            break;
        }
        ++string;
        if (IsSjisLeadByte((u8)code) && IsSjisTrailByte((u8)*string)) {
            code = (u16)((code << 8) | (u8)*string++);
        }
        break;
    }

    *outFont = font;
    *fontCode = GetFontCode(encode, code);
    return string;
}

static const char* ParseStringW(u16 encode, const char* string, OSFontHeader** outFont, int* fontCode) {
    OSFontHeader* font;
    u16 code = 0;
    u32 utf32 = 0;

    switch (encode) {
    case OS_FONT_ENCODE_ANSI:
        font = FontDataAnsi;
        code = (u8)*string;
        if (code == '\0') {
            break;
        }
        ++string;
        break;
    case OS_FONT_ENCODE_SJIS:
        font = FontDataSjis;
        code = (u8)*string;
        if (code == '\0') {
            break;
        }
        ++string;
        if (IsSjisLeadByte((u8)code) && IsSjisTrailByte((u8)*string)) {
            code = (u16)((code << 8) | (u8)*string++);
        }
        break;
    case OS_FONT_ENCODE_UTF8:
        string = (const char*)OSUTF8to32((void*)string, &utf32);
        break;
    case OS_FONT_ENCODE_UTF16:
        string = (const char*)OSUTF16to32((void*)string, &utf32);
        break;
    case OS_FONT_ENCODE_UTF32:
        utf32 = *(const u32*)string;
        if (utf32 != 0) {
            string += sizeof(u32);
        }
        break;
    }

    if (utf32 != 0) {
        encode = OS_FONT_ENCODE_ANSI;
        font = FontDataAnsi;
        code = OSUTF32toANSI(utf32);
        if (code == 0 || (FixedPitch && utf32 <= 0x7F)) {
            code = OSUTF32toSJIS(utf32);
            if (code != 0) {
                encode = OS_FONT_ENCODE_SJIS;
                font = FontDataSjis;
            }
        }
    }

    *outFont = font;
    *fontCode = GetFontCode(encode, code);
    return string;
}

const char* OSGetFontTexel(const char* string, void* image, s32 pos, s32 stride, s32* width) {
    OSFontHeader* font;
    u8* src;
    u8* dst;
    int fontCode;
    int sheet;
    int numChars;
    int row;
    int column;
    int x;
    int y;
    int srcPixel;
    int dstPixel;
    u8* colorIndex;
    u8* imageSrc;

    string = ParseString(OSGetFontEncode(), string, &font, &fontCode);
    colorIndex = &font->c0;

    sheet = fontCode / CHARS_IN_SHEET(font);
    numChars = fontCode - sheet * CHARS_IN_SHEET(font);
    row = numChars / font->sheetColumn;
    column = numChars - row * font->sheetColumn;
    row *= font->cellHeight;
    column *= font->cellWidth;

    imageSrc = (u8*)font + font->sheetImage;
    imageSrc += sheet * font->sheetSize / 2;

    for (y = 0; y < font->cellHeight; ++y) {
        for (x = 0; x < font->cellWidth; ++x) {
            src = imageSrc + (font->sheetWidth / 8) * 32 / 2 * ((row + y) / 8);
            src += 32 / 2 * ((column + x) / 8);
            src += (8 / 4) * ((row + y) % 8);
            src += ((column + x) % 8) / 4;
            srcPixel = (column + x) % 4;

            dst = (u8*)image + (stride * 4 / 8) * 32 * (y / 8);
            dst += 32 * ((pos + x) / 8);
            dst += (8 / 2) * (y % 8);
            dst += ((pos + x) % 8) / 2;
            dstPixel = (pos + x) % 2;

            *dst |= (u8)(colorIndex[(*src >> (6 - 2 * srcPixel)) & 3] & (dstPixel ? 0x0F : 0xF0));
        }
    }

    if (width != NULL) {
        *width = WIDTH_TABLE(font)[fontCode];
    }
    return string;
}

static void ExpandFontSheet(OSFontHeader* font, u8* src, u8* dst) {
    int i;
    u8* color = &font->c0;

    if (font->sheetFormat == 0) {
        for (i = (int)font->sheetFullSize / 2 - 1; i >= 0; i--) {
            dst[i * 2 + 0] = (u8)((color[(src[i] >> 6) & 3] & 0xF0) | (color[(src[i] >> 4) & 3] & 0x0F));
            dst[i * 2 + 1] = (u8)((color[(src[i] >> 2) & 3] & 0xF0) | (color[(src[i] >> 0) & 3] & 0x0F));
        }
    } else if (font->sheetFormat == 2) {
        for (i = (int)font->sheetFullSize / 4 - 1; i >= 0; i--) {
            dst[i * 4 + 0] = color[(src[i] >> 6) & 3];
            dst[i * 4 + 1] = color[(src[i] >> 4) & 3];
            dst[i * 4 + 2] = color[(src[i] >> 2) & 3];
            dst[i * 4 + 3] = color[(src[i] >> 0) & 3];
        }
    }

    DCStoreRange(dst, font->sheetFullSize);
}

#define EXPAND_FONT(font)                                                                                              \
    do {                                                                                                               \
        src = (u8*)font + font->sheetImage;                                                                            \
        font->sheetImage = OSRoundUp32B(font->sheetImage);                                                             \
        ExpandFontSheet(font, src, (u8*)font + font->sheetImage);                                                      \
    } while (0)

BOOL OSInitFont(OSFontHeader* fontData) {
    u8* src;
    u8* work;

    switch (OSGetFontEncode()) {
    case OS_FONT_ENCODE_ANSI:
        FontDataAnsi = fontData;
        work = (u8*)fontData + DATA_SIZE_ANSI - ROM_SIZE_ANSI;
        if (ReadFont(work, OS_FONT_ENCODE_ANSI, fontData) == 0) {
            return FALSE;
        }
        EXPAND_FONT(FontDataAnsi);
        break;
    case OS_FONT_ENCODE_SJIS:
        FontDataSjis = fontData;
        work = (u8*)fontData + DATA_SIZE_SJIS - ROM_SIZE_SJIS;
        if (ReadFont(work, OS_FONT_ENCODE_SJIS, fontData) == 0) {
            return FALSE;
        }
        EXPAND_FONT(FontDataSjis);
        break;
    case OS_FONT_ENCODE_UTF8:
    case OS_FONT_ENCODE_UTF16:
    case OS_FONT_ENCODE_UTF32:
        work = (u8*)fontData + DATA_SIZE_ANSI + DATA_SIZE_SJIS - ROM_SIZE_SJIS;
        FontDataAnsi = fontData;
        if (ReadFont(work, OS_FONT_ENCODE_ANSI, fontData) == 0) {
            return FALSE;
        }
        EXPAND_FONT(FontDataAnsi);

        FontDataSjis = (OSFontHeader*)((u8*)FontDataAnsi + DATA_SIZE_ANSI);
        if (ReadFont(work, OS_FONT_ENCODE_SJIS, FontDataSjis) == 0) {
            return FALSE;
        }
        EXPAND_FONT(FontDataSjis);
        break;
    }
    return TRUE;
}

const char* OSGetFontTexture(const char* string, void** image, s32* x, s32* y, s32* width) {
    OSFontHeader* font;
    int fontCode;
    int sheet;
    int numChars;
    int row;
    int column;

    string = ParseString(OSGetFontEncode(), string, &font, &fontCode);

    sheet = fontCode / CHARS_IN_SHEET(font);
    *image = (u8*)font + font->sheetImage + font->sheetSize * sheet;
    numChars = fontCode - sheet * CHARS_IN_SHEET(font);
    row = numChars / font->sheetColumn;
    column = numChars - row * font->sheetColumn;
    *x = column * font->cellWidth;
    *y = row * font->cellHeight;

    if (width != NULL) {
        *width = WIDTH_TABLE(font)[fontCode];
    }
    return string;
}

const char* OSGetFontWidth(const char* string, s32* width) {
    OSFontHeader* font;
    int fontCode;

    string = ParseString(OSGetFontEncode(), string, &font, &fontCode);
    if (width != NULL) {
        *width = WIDTH_TABLE(font)[fontCode];
    }
    return string;
}
