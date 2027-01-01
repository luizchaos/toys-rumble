#include "revolution/tmcjpeg_internal.h"
#include "string.h"

// The texture is in tiles of 4x4 pixels. Each tile has the alpha and the red of its pixels, and after them the green
// and the blue.
#define TILE(x, y) (((y) >> 2) * stride + ((x) >> 2) * 2)
#define TEXEL_AR(x, y) texture[((y) & 3) * 4 + TILE(x, y) * 16 + ((x) & 3)]
#define TEXEL_GB(x, y) texture[((y) & 3) * 4 + (TILE(x, y) + 1) * 16 + ((x) & 3)]

// The same texels, with the sum in another order
#define TEXEL_AR2(x, y) texture[((y) & 3) * 4 + ((u32)(((y) >> 2) * stride) + ((x) >> 2) * 2) * 16 + ((x) & 3)]
#define TEXEL_GB2(x, y) texture[((y) & 3) * 4 + ((u32)(((y) >> 2) * stride) + ((x) >> 2) * 2 + 1) * 16 + ((x) & 3)]

// The brightness is 0.3 red + 0.59 green + 0.11 blue. Cb and Cr are how far the blue and the red are from it.
#define LUMA(r, g, b) ((r * 77 + g * 150 + b * 29 + 128) >> 8)
#define CB(b, luma) (((b - luma) * 144 + 128) >> 8)
#define CR(r, luma) (((r - luma) * 183 + 128) >> 8)

static s32 ReadRGBA4x1(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y);
static s32 ReadRGBA2x1(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y);
static s32 ReadRGBA2x2(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y);
static s32 ReadRGBAEdge4x1(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y);
static s32 ReadRGBAEdge2x1(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y);
static s32 ReadRGBAEdge2x2(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y);

typedef struct Int {
    int value;
} Int;

static inline Int MakeInt(int value) {
    Int result;
    result.value = value;
    return result;
}

static inline int Add(Int a, Int b) {
    return a.value + b.value;
}

static inline int AddReversed(Int b, Int a) {
    return a.value + b.value;
}

static inline int SumLuma(Int ar, Int gb) {
    return (ar.value & 0xFF) * 77 + (gb.value >> 8) * 150 + (gb.value & 0xFF) * 29;
}

typedef enum Texel {
    TEXEL_MIN = 0,
    TEXEL_MAX = 0xFFFF,
} Texel;

s32 JpegSelectReadRGBA8(JpegScan* scan, JpegEncoder* encoder) {
    switch (encoder->sampling) {
    case JPEG_SAMPLING_4x1:
        scan->read = ReadRGBA4x1;
        scan->readEdge = ReadRGBAEdge4x1;
        break;
    case JPEG_SAMPLING_2x1:
        scan->read = ReadRGBA2x1;
        scan->readEdge = ReadRGBAEdge2x1;
        break;
    case JPEG_SAMPLING_2x2:
        scan->read = ReadRGBA2x2;
        scan->readEdge = ReadRGBAEdge2x2;
        break;
    default:
        return JPEG_ERROR_SAMPLING;
    }
    encoder->textureWidth = (encoder->width / 4 + (encoder->width % 4 != 0)) * 4;
    encoder->textureHeight = Add(MakeInt(encoder->height / 4), MakeInt(encoder->height % 4 != 0)) * 4;
    return 0;
}

static s32 ReadRGBA4x1(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y) {
    Int red;
    Texel green;
    Texel blue;
    const u16* texture = (const u16*)encoder->texture;
    u8* luma = pixels->values;
    s32 r, g, b;
    u8* cb = pixels->values + 256;
    s32 width;
    u8* cr = pixels->values + 320;
    s32 column;
    s32 endX;
    s32 height;
    s32 endY;
    Texel texel;
    u16 gb;
    u32 stride = encoder->textureWidth / 4 * 2;

    width = 32 / encoder->scale;
    height = 8 / encoder->scale;
    endX = x + width;
    endY = y + height;
    for (; y < endY; y++) {
        for (column = x; column < endX; column += 4) {
            texel = TEXEL_AR(column, y);
            gb = TEXEL_GB(column, y);
            r = texel & 0xFF;
            g = gb >> 8;
            b = gb & 0xFF;
            luma[0] = LUMA(r, g, b);
            *cb++ = CB(b, luma[0]);
            *cr++ = CR(r, luma[0]);

            texel = TEXEL_AR2(column + 1, y);
            texel &= 0xFF;
            blue = (Texel)(TEXEL_GB(column + 1, y) & 0xFF);
            green = (Texel)(TEXEL_GB(column + 1, y) >> 8);
            red = MakeInt(texel * 77);
            luma[1] = (Add(MakeInt(AddReversed(MakeInt(green * 150), red)), MakeInt(blue * 29)) + 128) >> 8;

            texel = TEXEL_GB2(column + 2, y);
            luma[2] = (SumLuma(MakeInt(TEXEL_AR(column + 2, y)), MakeInt(texel)) + 128) >> 8;

            luma[3] = LUMA((TEXEL_AR2(column + 3, y) & 0xFF), (TEXEL_GB(column + 3, y) >> 8),
                           (TEXEL_GB(column + 3, y) & 0xFF));
            luma += 4;
        }
        luma += 32 - width;
        cb += (32 - width) >> 2;
        cr += (32 - width) >> 2;
    }
    return 0;
}

static s32 ReadRGBA2x1(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y) {
    const u16* texture = (const u16*)encoder->texture;
    u8* luma = pixels->values;
    s32 r, g, b;
    u8* cb = pixels->values + 128;
    s32 width;
    u8* cr = pixels->values + 192;
    s32 column;
    s32 endX;
    s32 height;
    s32 endY;
    u16 ar, gb;
    u32 stride = encoder->textureWidth / 4 * 2;

    width = 16 / encoder->scale;
    height = 8 / encoder->scale;
    endX = x + width;
    endY = y + height;
    for (; y < endY; y++) {
        for (column = x; column < endX; column += 2) {
            ar = TEXEL_AR(column, y);
            gb = TEXEL_GB(column, y);
            r = ar & 0xFF;
            g = gb >> 8;
            b = gb & 0xFF;
            luma[0] = LUMA(r, g, b);
            *cb++ = CB(b, luma[0]);
            *cr++ = CR(r, luma[0]);
            luma[1] = LUMA((TEXEL_AR2(column + 1, y) & 0xFF), (TEXEL_GB(column + 1, y) >> 8),
                           (TEXEL_GB(column + 1, y) & 0xFF));
            luma += 2;
        }
        luma += 16 - width;
        cb += (16 - width) >> 1;
        cr += (16 - width) >> 1;
    }
    return 0;
}

static s32 ReadRGBA2x2(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y) {
    const u16* texture = (const u16*)encoder->texture;
    u8* luma = pixels->values;
    s32 r, g, b;
    u8* cb = pixels->values + 256;
    s32 width;
    u8* cr = pixels->values + 320;
    s32 column;
    s32 endX;
    s32 height;
    s32 endY;
    u16 ar, gb;
    u32 stride = encoder->textureWidth / 4 * 2;

    width = 16 / encoder->scale;
    height = 16 / encoder->scale;
    endX = x + width;
    endY = y + height;
    for (; y < endY; y++) {
        for (column = x; column < endX; column += 2) {
            ar = TEXEL_AR(column, y);
            gb = TEXEL_GB(column, y);
            r = ar & 0xFF;
            g = gb >> 8;
            b = gb & 0xFF;
            luma[0] = LUMA(r, g, b);
            if ((y & 1) == 0) {
                *cb++ = CB(b, luma[0]);
                *cr++ = CR(r, luma[0]);
            }
            luma[1] = LUMA((TEXEL_AR(column + 1, y) & 0xFF), (TEXEL_GB(column + 1, y) >> 8),
                           (TEXEL_GB(column + 1, y) & 0xFF));
            luma += 2;
        }
        luma += 16 - width;
        if ((y & 1) == 0) {
            cb += (16 - width) >> 1;
            cr += (16 - width) >> 1;
        }
    }
    return 0;
}

static s32 ReadRGBAEdge4x1(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y) {
    u8* luma = pixels->values;
    const u16* texture = (const u16*)encoder->texture;
    s32 r, g, b;
    s32 column;
    u8* cb = pixels->values + 256;
    s32 width;
    u8* cr = pixels->values + 320;
    s32 endX;
    s32 height;
    s32 endY;
    s32 i;
    u16 ar, gb;
    u32 stride = encoder->textureWidth / 4 * 2;

    if (encoder->edgeX == x) {
        width = encoder->restX;
    } else {
        width = 32 / encoder->scale;
    }
    if (encoder->edgeY == y) {
        height = encoder->restY;
    } else {
        height = 8 / encoder->scale;
    }
    endX = x + width;
    endY = y + height;
    for (; y < endY; y++) {
        for (column = x; column < endX; column++) {
            ar = TEXEL_AR(column, y);
            gb = TEXEL_GB(column, y);
            r = ar & 0xFF;
            g = gb >> 8;
            b = gb & 0xFF;
            *luma = LUMA(r, g, b);
            if ((column & 3) == 0) {
                *cb++ = CB(b, *luma);
                *cr++ = CR(r, *luma);
            }
            luma++;
        }
        for (i = width; i < 32; i++) { // Repeats the last pixel
            *luma = luma[-1];
            luma++;
            if ((i & 3) == 0) {
                *cb = cb[-1];
                cb++;
                *cr = cr[-1];
                cr++;
            }
        }
    }
    for (; height < 8; height++) { // Repeats the last line
        memcpy(luma, luma - 32, 32);
        luma += 32;
        memcpy(cb, cb - 8, 8);
        memcpy(cr, cr - 8, 8);
        cb += 8;
        cr += 8;
    }
    return 0;
}

static s32 ReadRGBAEdge2x1(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y) {
    u8* luma = pixels->values;
    const u16* texture = (const u16*)encoder->texture;
    s32 r, g, b;
    s32 column;
    u8* cb = pixels->values + 128;
    s32 width;
    u8* cr = pixels->values + 192;
    s32 endX;
    s32 height;
    s32 endY;
    s32 i;
    u16 ar, gb;
    u32 stride = encoder->textureWidth / 4 * 2;

    if (encoder->edgeX == x) {
        width = encoder->restX;
    } else {
        width = 16 / encoder->scale;
    }
    if (encoder->edgeY == y) {
        height = encoder->restY;
    } else {
        height = 8 / encoder->scale;
    }
    endX = x + width;
    endY = y + height;
    for (; y < endY; y++) {
        for (column = x; column < endX; column++) {
            ar = TEXEL_AR(column, y);
            gb = TEXEL_GB(column, y);
            r = ar & 0xFF;
            g = gb >> 8;
            b = gb & 0xFF;
            *luma = LUMA(r, g, b);
            if ((column & 1) == 0) {
                *cb++ = CB(b, *luma);
                *cr++ = CR(r, *luma);
            }
            luma++;
        }
        for (i = width; i < 16; i++) { // Repeats the last pixel
            *luma = luma[-1];
            luma++;
            if ((i & 1) == 0) {
                *cb = cb[-1];
                cb++;
                *cr = cr[-1];
                cr++;
            }
        }
    }
    for (; height < 8; height++) { // Repeats the last line
        memcpy(luma, luma - 16, 16);
        luma += 16;
        memcpy(cb, cb - 8, 8);
        memcpy(cr, cr - 8, 8);
        cb += 8;
        cr += 8;
    }
    return 0;
}

static s32 ReadRGBAEdge2x2(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y) {
    u8* luma = pixels->values;
    const u16* texture = (const u16*)encoder->texture;
    s32 r, g, b;
    s32 column;
    u8* cb = pixels->values + 256;
    s32 width;
    u8* cr = pixels->values + 320;
    s32 endX;
    s32 height;
    s32 endY;
    s32 i;
    u16 ar, gb;
    u32 stride = encoder->textureWidth / 4 * 2;

    if (encoder->edgeX == x) {
        width = encoder->restX;
    } else {
        width = 16 / encoder->scale;
    }
    if (encoder->edgeY == y) {
        height = encoder->restY;
    } else {
        height = 16 / encoder->scale;
    }
    endX = x + width;
    endY = y + height;
    for (; y < endY; y++) {
        for (column = x; column < endX; column++) {
            ar = TEXEL_AR(column, y);
            gb = TEXEL_GB(column, y);
            r = ar & 0xFF;
            g = gb >> 8;
            b = gb & 0xFF;
            *luma = LUMA(r, g, b);
            if ((column & 1) == 0 && (y & 1) == 0) {
                *cb++ = CB(b, *luma);
                *cr++ = CR(r, *luma);
            }
            luma++;
        }
        for (i = width; i < 16; i++) { // Repeats the last pixel
            *luma = luma[-1];
            luma++;
            if ((i & 1) == 0 && (y & 1) == 0) {
                *cb = cb[-1];
                cb++;
                *cr = cr[-1];
                cr++;
            }
        }
    }
    for (; height < 16; height++) { // Repeats the last line
        memcpy(luma, luma - 16, 16);
        luma += 16;
        if ((height & 1) == 0) {
            memcpy(cb, cb - 8, 8);
            memcpy(cr, cr - 8, 8);
            cb += 8;
            cr += 8;
        }
    }
    return 0;
}
