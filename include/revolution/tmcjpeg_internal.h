#ifndef REVOLUTION_TMCJPEG_INTERNAL_H
#define REVOLUTION_TMCJPEG_INTERNAL_H

#include "revolution/tmcjpeg.h"

// The JPEG encoder. It reads a texture and writes a baseline file with the tables of the annex K of the standard.
//
// An MCU ("minimum coded unit") is the smallest piece of the image: some 8x8 blocks of brightness (Y), and one block of
// each colour (Cb and Cr), which have less detail. Each block passes by a discrete cosine transform (DCT), a division
// by the quantization table, and the Huffman codes.

#ifdef __cplusplus
extern "C" {
#endif

// How many pixels share a colour
typedef enum JpegSampling {
    JPEG_SAMPLING_4x1,
    JPEG_SAMPLING_2x1,
    JPEG_SAMPLING_2x2,
} JpegSampling;

#define JPEG_ERROR_ARGUMENT (-1)
#define JPEG_ERROR_ENCODE (-2)
#define JPEG_ERROR_BUFFER (-3)
#define JPEG_ERROR_FORMAT (-4)
#define JPEG_ERROR_SAMPLING (-112)
#define JPEG_ERROR_WORK (-144)

typedef struct JpegStream {
    u8* start;
    u8* current;
    s32 freeBits; // Of the current byte
    u8 isOverflow;
    u32 size;
    u32 writtenSize; // Before the last time that the buffer was full
} JpegStream;

typedef struct JpegCodes {
    s32 count;
    u32* codes;
    u32* sizes; // In bits
} JpegCodes;

// The DC is the first value of a block, its average. The others are the AC.
typedef struct JpegHuffman {
    JpegCodes dc;
    JpegCodes ac;
} JpegHuffman;

typedef void (*JpegPutBitsFunc)(JpegStream* stream, u32 bits, s32 count);

typedef struct JpegComponent {
    u32 _00;
    s32 stride;
    s32 lastDc; // The file has only the difference from it
    s32 minQuant;
    JpegHuffman* huffman;
    s32* scale;
    const s32* zigzag;
    JpegStream* stream;
    JpegPutBitsFunc putBits;
} JpegComponent;

typedef struct JpegPlane {
    u32 _00;
    u16 width;
    u16 height;
    u8 mcuWidth;
    u8 mcuHeight;
    u8 blockCount;
    u8 lastWidth; // Of the last MCU
    u8 lastHeight;
    u8 sampling;
    JpegComponent component;
} JpegPlane;

typedef struct JpegPixels {
    u32 _00;
    u8 values[384]; // Y, Cb, Cr
} JpegPixels;

struct JpegEncoder;

typedef s32 (*JpegReadFunc)(JpegPixels* pixels, struct JpegEncoder* encoder, s32 x, s32 y);

typedef struct JpegScan {
    u16 columnCount; // In MCUs
    u16 rowCount;
    u16 column;
    u16 row;
    u8 restX; // The pixels in the last MCU, or 0 if it is whole
    u8 restY;
    JpegPlane planes[3];
    struct JpegEncoder* encoder;
    JpegReadFunc read;
    JpegReadFunc readEdge;
} JpegScan;

typedef enum JpegEdge {
    JPEG_EDGE_RIGHT,
    JPEG_EDGE_BOTTOM,
    JPEG_EDGE_CORNER,
} JpegEdge;

typedef s32 (*JpegEncodeFunc)(s32 column, s32 row, JpegScan* scan);
typedef s32 (*JpegEncodeEdgeFunc)(s32 column, s32 row, s32 edge, JpegScan* scan);

typedef struct JpegContext {
    u8 sampling;
    u16 width;
    u16 height;
    u16 cbWidth;
    u16 cbHeight;
    u16 crWidth;
    u16 crHeight;
    u8 shiftX;
    u8 shiftY;
    u32 restartInterval; // In MCUs. 0 writes no restart marker.
    u32 restartCountdown;
    u32 restartIndex;
    u8 quantMode;
    u32 quality;
    JpegEncodeFunc encode;
    JpegEncodeEdgeFunc encodeEdge;
    // The Huffman tables as the file has them: how many codes there are of each size, and their values
    const u8* lumaDcCounts;
    const u8* lumaDcValues;
    const u8* chromaDcCounts;
    const u8* chromaDcValues;
    const u8* lumaAcCounts;
    const u8* lumaAcValues;
    const u8* chromaAcCounts;
    const u8* chromaAcValues;
    u32 lumaDcCodes[16];
    u32 lumaDcSizes[16];
    u32 chromaDcCodes[16];
    u32 chromaDcSizes[16];
    u32 lumaAcCodes[256];
    u32 lumaAcSizes[256];
    u32 chromaAcCodes[256];
    u32 chromaAcSizes[256];
    JpegHuffman lumaHuffman;
    JpegHuffman chromaHuffman;
    s32 lumaQuant[64];
    s32 lumaScale[64]; // What multiplies a value, in 1/65536, instead of the division
    s32 chromaQuant[64];
    s32 chromaScale[64];
    const s32* zigzag;
    JpegScan scan;
    JpegStream stream;
} JpegContext;

typedef struct JpegParam {
    void* work;
    s32 format;
    u16 width;
    u16 height;
    u8 sampling;
    u16 restartInterval;
    u8 quantMode;
    u32 quality;
    u32 _14;
    u8 _18[128];
    u32 streamSize;
} JpegParam;

typedef struct JpegEncoder {
    JpegContext* context;
    u32 _04;
    s32 format;
    u16 column;
    u16 row;
    u32 size;
    u32 quality;
    s32 mcuCount;
    u16 columnCount;
    u16 rowCount;
    u8 mcuWidth;
    u8 mcuHeight;
    u8 restX;
    u8 restY;
    u32 edgeX; // Where the last MCU starts, or outside the image if it is whole
    u32 edgeY;
    u8 scale;
    u8 _2D;
    u8 sampling;
    u16 width;
    u16 height;
    u16 cbWidth;
    u16 cbHeight;
    u8 _38[16];
    u32 textureWidth; // In whole 4x4 tiles
    u32 textureHeight;
    s32 _50;
    s32 _54;
    const u8* image;
    const u8* plane1;
    const u8* plane2;
    const u8* texture;
    u8 _68[1684];
} JpegEncoder;

s32 JpegInitEncoder(JpegEncoder* encoder, void* buffer, const void* image, JpegParam* param);

// The result is how many MCUs are left, or an error
s32 JpegEncodeMcus(JpegEncoder* encoder, s32 count, const void* image);
s32 JpegEncodeMcusWithEdges(JpegContext* context, JpegEncoder* encoder, s32 count);

s32 JpegEncodeBlock(s32* values, JpegComponent* component);
void JpegSelectEncodeEdge(JpegContext* context, u8 sampling);
void JpegWriteRestart(JpegContext* context);

void JpegTransform(const u8* pixels, s32* values, s32 stride);
void JpegTransformSigned(const s8* pixels, s32* values, s32 stride);

void JpegInitHuffman(JpegContext* context);
void JpegBuildHuffman(JpegContext* context);
void JpegBuildQuant(JpegContext* context);

void JpegInitStream(JpegStream* stream, void* buffer, u32 size);
void JpegGetStreamSize(JpegStream* stream, u32* size);
void JpegPutByte(JpegStream* stream, u8 value);
void JpegPutShort(JpegStream* stream, u16 value);
void JpegPutBytes(JpegStream* stream, const u8* data, s32 count);
void JpegPutMarker(JpegStream* stream, u16 marker);
void JpegPutEnd(JpegStream* stream);
void JpegSelectPutBits(JpegComponent* component);
void JpegPutBits(JpegStream* stream, u32 bits, s32 count);

s32 JpegSelectReadRGBA8(JpegScan* scan, JpegEncoder* encoder);
s32 JpegSelectReadRGB565(JpegScan* scan, JpegEncoder* encoder);

#ifdef __cplusplus
}
#endif

#endif
