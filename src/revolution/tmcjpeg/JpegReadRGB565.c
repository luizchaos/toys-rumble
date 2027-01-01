#include "revolution/tmcjpeg_internal.h"
#include "string.h"

// The texture is in tiles of 4x4 pixels
#define TILE(x, y) (((y) >> 2) * stride + ((x) >> 2))
#define TEXEL(x, y) texture[((y) & 3) * 4 + TILE(x, y) * 16 + ((x) & 3)]

#define RED(texel) ((u8)((texel) >> 8) & 0xF8)
#define GREEN(texel) ((u8)((texel) >> 3) & 0xFC)
#define BLUE(texel) ((u8)((texel) << 3))

// The brightness is 0.3 red + 0.59 green + 0.11 blue. Cb and Cr are how far the blue and the red are from it.
#define LUMA(r, g, b) ((r * 77 + g * 150 + b * 29 + 128) >> 8)
#define CB(b, luma) (((b - luma) * 144 + 128) >> 8)
#define CR(r, luma) (((r - luma) * 183 + 128) >> 8)

static s32 ReadRGB4x1(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y);
static s32 ReadRGB2x1(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y);
static s32 ReadRGB2x2(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y);
static s32 ReadRGBEdge4x1(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y);
static s32 ReadRGBEdge2x1(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y);
static s32 ReadRGBEdge2x2(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y);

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

s32 JpegSelectReadRGB565(JpegScan* scan, JpegEncoder* encoder) {
    switch (encoder->sampling) {
    case JPEG_SAMPLING_4x1:
        scan->read = ReadRGB4x1;
        scan->readEdge = ReadRGBEdge4x1;
        break;
    case JPEG_SAMPLING_2x1:
        scan->read = ReadRGB2x1;
        scan->readEdge = ReadRGBEdge2x1;
        break;
    case JPEG_SAMPLING_2x2:
        scan->read = ReadRGB2x2;
        scan->readEdge = ReadRGBEdge2x2;
        break;
    default:
        return JPEG_ERROR_SAMPLING;
    }
    encoder->textureWidth = (encoder->width / 4 + (encoder->width % 4 != 0)) * 4;
    encoder->textureHeight = Add(MakeInt(encoder->height / 4), MakeInt(encoder->height % 4 != 0)) * 4;
    return 0;
}

static s32 ReadRGB4x1(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y) {
    s32 texel1;
    s32 texel2;
    s32 texel3;
    const u16* texture = (const u16*)encoder->texture;
    u8* luma = pixels->values;
    u8 r, g, b;
    u8* cb = pixels->values + 256;
    s32 width;
    u8* cr = pixels->values + 320;
    s32 column;
    s32 endX;
    s32 height;
    s32 endY;
    u16 texel;
    u32 stride = encoder->textureWidth / 4;

    width = 32 / encoder->scale;
    height = 8 / encoder->scale;
    endX = x + width;
    endY = y + height;
    for (; y < endY; y++) {
        for (column = x; column < endX; column += 4) {
            texel = TEXEL(column, y);
            r = RED(texel);
            g = GREEN(texel);
            texel1 = texel;
            b = BLUE(texel1) & 0xFF;
            luma[0] = LUMA(r, g, b);
            *cb++ = CB(b, luma[0]);
            *cr++ = CR(r, luma[0]);
            texel1 = TEXEL(column + 1, y);
            r = RED(texel1);
            g = GREEN(texel1);
            b = BLUE(texel1) & 0xFF;
            luma[1] = LUMA(r, g, b);
            texel2 = TEXEL(column + 2, y);
            r = RED(texel2);
            g = GREEN(texel2);
            b = BLUE(texel2);
            luma[2] = LUMA(r, g, b);
            texel3 = TEXEL(column + 3, y);
            r = RED(texel3);
            g = GREEN(texel3);
            b = BLUE(texel3);
            luma[3] = LUMA(r, g, b);
            luma += 4;
        }
        luma += 32 - width;
        cb += (32 - width) >> 2;
        cr += (32 - width) >> 2;
    }
    return 0;
}

static s32 ReadRGB2x1(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y) {
    s32 texel1;
    const u16* texture = (const u16*)encoder->texture;
    u8* luma = pixels->values;
    u8 r, g, b;
    u8* cb = pixels->values + 128;
    s32 width;
    u8* cr = pixels->values + 192;
    s32 column;
    s32 endX;
    s32 height;
    s32 endY;
    u16 texel;
    u32 stride = encoder->textureWidth / 4;

    width = 16 / encoder->scale;
    height = 8 / encoder->scale;
    endX = x + width;
    endY = y + height;
    for (; y < endY; y++) {
        for (column = x; column < endX; column += 2) {
            texel = TEXEL(column, y);
            r = RED(texel);
            g = GREEN(texel);
            b = BLUE(texel) & 0xFF;
            luma[0] = LUMA(r, g, b);
            *cb++ = CB(b, luma[0]);
            *cr++ = CR(r, luma[0]);
            texel1 = TEXEL(column + 1, y);
            r = RED(texel1);
            g = GREEN(texel1);
            b = BLUE(texel1);
            luma[1] = LUMA(r, g, b);
            luma += 2;
        }
        luma += 16 - width;
        cb += (16 - width) >> 1;
        cr += (16 - width) >> 1;
    }
    return 0;
}

static s32 ReadRGB2x2(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y) {
    const u16* texture = (const u16*)encoder->texture;
    u8* luma = pixels->values;
    u8 r, g, b;
    u8* cb = pixels->values + 256;
    s32 width;
    u8* cr = pixels->values + 320;
    s32 column;
    s32 endX;
    s32 height;
    s32 endY;
    u16 texel;
    u32 stride = encoder->textureWidth / 4;

    width = 16 / encoder->scale;
    height = 16 / encoder->scale;
    endX = x + width;
    endY = y + height;
    for (; y < endY; y++) {
        for (column = x; column < endX; column += 2) {
            texel = TEXEL(column, y);
            r = RED(texel);
            g = GREEN(texel);
            b = BLUE(texel);
            luma[0] = LUMA(r, g, b);
            if ((y & 1) == 0) {
                *cb++ = CB(b, luma[0]);
                *cr++ = CR(r, luma[0]);
            }
            texel = (u64)TEXEL(column + 1, y);
            r = RED(texel);
            g = GREEN(texel);
            b = BLUE(texel);
            luma[1] = LUMA(r, g, b);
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

static s32 ReadRGBEdge4x1(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y) {
    u8* luma = pixels->values;
    const u16* texture = (const u16*)encoder->texture;
    u8 r, g, b;
    s32 column;
    u8* cb = pixels->values + 256;
    s32 width;
    u8* cr = pixels->values + 320;
    s32 endX;
    s32 height;
    s32 endY;
    s32 i;
    u16 texel;
    u32 stride = encoder->textureWidth / 4;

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
            texel = TEXEL(column, y);
            r = RED(texel);
            g = GREEN(texel);
            b = BLUE(texel);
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

static s32 ReadRGBEdge2x1(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y) {
    u8* luma = pixels->values;
    const u16* texture = (const u16*)encoder->texture;
    u8 r, g, b;
    s32 column;
    u8* cb = pixels->values + 128;
    s32 width;
    u8* cr = pixels->values + 192;
    s32 endX;
    s32 height;
    s32 endY;
    s32 i;
    u16 texel;
    u32 stride = encoder->textureWidth / 4;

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
            texel = TEXEL(column, y);
            r = RED(texel);
            g = GREEN(texel);
            b = BLUE(texel);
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

static s32 ReadRGBEdge2x2(JpegPixels* pixels, JpegEncoder* encoder, s32 x, s32 y) {
    u8* luma = pixels->values;
    const u16* texture = (const u16*)encoder->texture;
    u8 r, g, b;
    s32 column;
    u8* cb = pixels->values + 256;
    s32 width;
    u8* cr = pixels->values + 320;
    s32 endX;
    s32 height;
    s32 endY;
    s32 i;
    u16 texel;
    u32 stride = encoder->textureWidth / 4;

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
            texel = TEXEL(column, y);
            r = RED(texel);
            g = GREEN(texel);
            b = BLUE(texel);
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
