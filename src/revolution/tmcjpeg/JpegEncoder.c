#include "revolution/tmcjpeg_internal.h"
#include "string.h"

#define MARKER_START 0xFFD8
#define MARKER_FRAME 0xFFC0
#define MARKER_HUFFMAN 0xFFC4
#define MARKER_RESTART 0xFFD0
#define MARKER_SCAN 0xFFDA
#define MARKER_QUANT 0xFFDB
#define MARKER_RESTART_INTERVAL 0xFFDD

static s32 WriteScanHeader(JpegContext* context);

static s32 WriteFrameHeader(JpegContext* context) {
    JpegStream* stream = &context->stream;
    u16 height = context->height;
    u16 width = context->width;
    u32 samplingY = 1 << context->shiftY;
    u32 samplingX = 1 << context->shiftX;

    JpegPutShort(stream, MARKER_FRAME);
    JpegPutShort(stream, 17);
    JpegPutByte(stream, 8);
    JpegPutShort(stream, height);
    JpegPutShort(stream, width);

    // The number, the sampling and the quantization table of each component
    JpegPutByte(stream, 3);
    JpegPutByte(stream, 0);
    JpegPutBits(stream, samplingX, 4);
    JpegPutBits(stream, samplingY, 4);
    JpegPutByte(stream, 0);
    JpegPutByte(stream, 1);
    JpegPutByte(stream, 0x11);
    JpegPutByte(stream, 1);
    JpegPutByte(stream, 2);
    JpegPutByte(stream, 0x11);
    JpegPutByte(stream, 1);
    if (WriteScanHeader(context) < 0) {
        return JPEG_ERROR_ENCODE;
    }
    return 0;
}

static s32 WriteHeaders(JpegContext* context) {
    JpegStream* stream = &context->stream;
    int i;
    s32* chromaQuant = context->chromaQuant;
    const s32* zigzag = context->zigzag;
    s32* lumaQuant;

    JpegPutShort(stream, MARKER_START);
    JpegPutShort(stream, MARKER_QUANT);
    JpegPutShort(stream, 67);
    JpegPutByte(stream, 0);
    lumaQuant = context->lumaQuant;
    for (i = 0; i < 64; i++) {
        JpegPutByte(stream, lumaQuant[zigzag[i]]);
    }
    JpegPutShort(stream, MARKER_QUANT);
    JpegPutShort(stream, 67);
    JpegPutByte(stream, 1);
    for (i = 0; i < 64; i++) {
        JpegPutByte(stream, chromaQuant[zigzag[i]]);
    }

    JpegPutShort(stream, MARKER_HUFFMAN);
    JpegPutShort(stream, 31);
    JpegPutByte(stream, 0x00);
    JpegPutBytes(stream, context->lumaDcCounts, 16);
    JpegPutBytes(stream, context->lumaDcValues, 12);
    JpegPutShort(stream, MARKER_HUFFMAN);
    JpegPutShort(stream, 31);
    JpegPutByte(stream, 0x01);
    JpegPutBytes(stream, context->chromaDcCounts, 16);
    JpegPutBytes(stream, context->chromaDcValues, 12);
    JpegPutShort(stream, MARKER_HUFFMAN);
    JpegPutShort(stream, 181);
    JpegPutByte(stream, 0x10);
    JpegPutBytes(stream, context->lumaAcCounts, 16);
    JpegPutBytes(stream, context->lumaAcValues, 162);
    JpegPutShort(stream, MARKER_HUFFMAN);
    JpegPutShort(stream, 181);
    JpegPutByte(stream, 0x11);
    JpegPutBytes(stream, context->chromaAcCounts, 16);
    JpegPutBytes(stream, context->chromaAcValues, 162);

    if (context->restartInterval != 0) {
        JpegPutShort(stream, MARKER_RESTART_INTERVAL);
        JpegPutShort(stream, 4);
        JpegPutShort(stream, context->restartInterval);
    }
    if (WriteFrameHeader(context) < 0) {
        return JPEG_ERROR_ENCODE;
    }
    return 0;
}

static inline void SetFormat(JpegEncoder* encoder, const JpegParam* param) {
    encoder->format = param->format;
}

static s32 SetParam(JpegParam* param, JpegContext* context) {
    if (param->width == 0) {
        return JPEG_ERROR_ARGUMENT;
    }
    if (param->height == 0) {
        return JPEG_ERROR_ARGUMENT;
    }
    context->width = param->width;
    context->height = param->height;
    context->restartInterval = param->restartInterval;
    context->quantMode = param->quantMode;

    switch (context->quantMode) {
    case 1:
        if (param->quality == 0 || param->quality > 500) {
            return JPEG_ERROR_ARGUMENT;
        }
        context->quality = param->quality;
        break;
    default:
        return JPEG_ERROR_ARGUMENT;
    }

    switch (param->sampling) {
    case JPEG_SAMPLING_4x1:
        context->sampling = JPEG_SAMPLING_4x1;
        context->shiftX = 2;
        context->shiftY = 0;
        context->cbWidth = (context->width + 3) / 4;
        context->cbHeight = context->height;
        context->crWidth = (context->width + 3) / 4;
        context->crHeight = context->height;
        break;
    case JPEG_SAMPLING_2x1:
        context->sampling = JPEG_SAMPLING_2x1;
        context->shiftX = 1;
        context->shiftY = 0;
        context->cbWidth = (context->width + 1) / 2;
        context->cbHeight = context->height;
        context->crWidth = (context->width + 1) / 2;
        context->crHeight = context->height;
        break;
    case JPEG_SAMPLING_2x2:
        context->sampling = JPEG_SAMPLING_2x2;
        context->shiftX = 1;
        context->shiftY = 1;
        context->cbWidth = (context->width + 1) / 2;
        context->cbHeight = (context->height + 1) / 2;
        context->crWidth = (context->width + 1) / 2;
        context->crHeight = (context->height + 1) / 2;
        break;
    default:
        return JPEG_ERROR_ARGUMENT;
    }

    if (param->format != GX_TF_RGB565 && param->format != GX_TF_RGBA8) {
        return JPEG_ERROR_FORMAT;
    }
    SetFormat(context->scan.encoder, param);
    return 0;
}

static inline s32 GetMinQuant(const s32* scale) {
    int i;
    s32 min = 0x10000;
    for (i = 0; i < 64; i++) {
        s32 quant = 0x10000 / scale[i];
        if (min > quant) {
            min = quant;
        }
    }
    return min;
}

#define SET_PLANE(i, planeWidth, planeHeight, w, h, blocks, mode, quant, kind) \
    scan->planes[i].width = planeWidth; \
    scan->planes[i].height = planeHeight; \
    scan->planes[i].lastWidth = planeWidth % w != 0 ? planeWidth % w : w; \
    scan->planes[i].lastHeight = planeHeight % h != 0 ? planeHeight % h : h; \
    scan->planes[i].mcuWidth = w; \
    scan->planes[i].mcuHeight = h; \
    scan->planes[i].blockCount = blocks; \
    scan->planes[i].sampling = mode; \
    scan->planes[i].component.stride = w; \
    scan->planes[i].component.lastDc = 0; \
    scan->planes[i].component.minQuant = quant; \
    scan->planes[i].component.huffman = &context->kind##Huffman; \
    scan->planes[i].component.scale = kind##Scale; \
    scan->planes[i].component.zigzag = zigzag; \
    scan->planes[i].component.stream = stream

static void InitScan(JpegContext* context) {
    JpegStream* stream = &context->stream;
    s32 width;
    s32 height;
    s32 cbWidth;
    s32 cbHeight;
    s32 crWidth;
    s32 crHeight;
    s32* lumaScale = context->lumaScale;
    s32* chromaScale = context->chromaScale;
    const s32* zigzag;
    JpegScan* scan = &context->scan;

    context->restartCountdown = context->restartInterval;
    zigzag = context->zigzag;
    context->restartIndex = 0;
    width = context->width;
    height = context->height;
    cbWidth = context->cbWidth;
    cbHeight = context->cbHeight;
    crWidth = context->crWidth;
    crHeight = context->crHeight;

    switch (context->sampling) {
    case JPEG_SAMPLING_4x1:
        scan->column = 0;
        scan->columnCount = (width + 31) >> 5;
        scan->rowCount = (height + 7) >> 3;
        scan->row = 0;
        scan->restX = width % 32;
        scan->restY = height % 8;
        SET_PLANE(0, width, height, 32, 8, 4, JPEG_SAMPLING_4x1, GetMinQuant(lumaScale), luma);
        SET_PLANE(1, cbWidth, cbHeight, 8, 8, 1, JPEG_SAMPLING_4x1, GetMinQuant(chromaScale), chroma);
        SET_PLANE(2, crWidth, crHeight, 8, 8, 1, JPEG_SAMPLING_4x1, scan->planes[1].component.minQuant, chroma);
        break;
    case JPEG_SAMPLING_2x2:
        scan->column = 0;
        scan->columnCount = (width + 15) >> 4;
        scan->rowCount = (height + 15) >> 4;
        scan->row = 0;
        scan->restX = width % 16;
        scan->restY = height % 16;
        SET_PLANE(0, width, height, 16, 16, 4, JPEG_SAMPLING_2x2, GetMinQuant(lumaScale), luma);
        SET_PLANE(1, cbWidth, cbHeight, 8, 8, 1, JPEG_SAMPLING_2x2, GetMinQuant(chromaScale), chroma);
        SET_PLANE(2, crWidth, crHeight, 8, 8, 1, JPEG_SAMPLING_2x2, scan->planes[1].component.minQuant, chroma);
        break;
    case JPEG_SAMPLING_2x1:
        scan->column = 0;
        scan->columnCount = (width + 15) >> 4;
        scan->rowCount = (height + 7) >> 3;
        scan->row = 0;
        scan->restX = width % 16;
        scan->restY = height % 8;
        SET_PLANE(0, width, height, 16, 8, 2, JPEG_SAMPLING_2x1, GetMinQuant(lumaScale), luma);
        SET_PLANE(1, cbWidth, cbHeight, 8, 8, 1, JPEG_SAMPLING_2x1, GetMinQuant(chromaScale), chroma);
        SET_PLANE(2, crWidth, crHeight, 8, 8, 1, JPEG_SAMPLING_2x1, scan->planes[1].component.minQuant, chroma);
        break;
    }
}

void JpegWriteRestart(JpegContext* context) {
    JpegPutMarker(&context->stream, MARKER_RESTART + (context->restartIndex & 7));
    context->restartIndex++;
    context->scan.planes[0].component.lastDc = 0;
    context->scan.planes[1].component.lastDc = 0;
    context->scan.planes[2].component.lastDc = 0;
}

static void InitEncoderInfo(JpegContext* context, JpegEncoder* encoder) {
    encoder->column = 0;
    encoder->row = 0;
    encoder->size = 0;
    encoder->quality = context->quality;
    encoder->columnCount = context->scan.columnCount;
    encoder->rowCount = context->scan.rowCount;
    encoder->mcuCount = encoder->columnCount * encoder->rowCount;
    encoder->mcuWidth = context->scan.planes[0].mcuWidth;
    encoder->mcuHeight = context->scan.planes[0].mcuHeight;
    encoder->restX = context->scan.restX;
    encoder->restY = context->scan.restY;
    encoder->edgeX = context->scan.restX == 0 ? (encoder->columnCount + 1) * encoder->mcuWidth
                                              : (encoder->columnCount - 1) * encoder->mcuWidth;
    encoder->edgeY = context->scan.restY == 0 ? (encoder->rowCount + 1) * encoder->mcuHeight
                                              : (encoder->rowCount - 1) * encoder->mcuHeight;
    encoder->scale = 1;
    encoder->sampling = context->sampling;
    encoder->width = context->width;
    encoder->height = context->height;
    encoder->cbWidth = context->cbWidth;
    encoder->cbHeight = context->cbHeight;
}

static void SelectEncode(JpegContext* context, u8 sampling);

s32 JpegInitEncoder(JpegEncoder* encoder, void* buffer, const void* image, JpegParam* param) {
    JpegContext* context;
    s32 result;

    context = param->work;
    if (context == NULL) {
        return JPEG_ERROR_ARGUMENT;
    }
    memset(encoder, 0, sizeof(JpegEncoder));
    memset(context, 0, sizeof(JpegContext));
    encoder->context = context;
    context->scan.encoder = encoder;
    result = SetParam(param, context);
    if (result < 0) {
        return result;
    }

    JpegInitHuffman(context);
    JpegBuildHuffman(context);
    JpegBuildQuant(context);
    InitScan(context);
    JpegInitStream(&context->stream, buffer, param->streamSize);
    SelectEncode(context, context->sampling);
    JpegSelectEncodeEdge(context, context->sampling);
    if (WriteHeaders(context) < 0) {
        return JPEG_ERROR_ENCODE;
    }
    InitEncoderInfo(context, encoder);

    switch (encoder->format) {
    case GX_TF_RGB565:
        result = JpegSelectReadRGB565(&context->scan, encoder);
        if (result < 0) {
            return result;
        }
        break;
    case GX_TF_RGBA8:
        result = JpegSelectReadRGBA8(&context->scan, encoder);
        if (result < 0) {
            return result;
        }
        break;
    }
    JpegGetStreamSize(&context->stream, &encoder->size);
    return encoder->mcuCount;
}

s32 JpegEncodeMcus(JpegEncoder* encoder, s32 count, const void* image) {
    s32 countdown;
    s32 done;
    s32 total;
    s32 columnCount;
    s32 rowCount;
    s32 column;
    s32 row;
    JpegContext* context;
    s32 result;
    JpegScan* scan;

    encoder->image = image;
    encoder->texture = image;
    encoder->plane1 = (const u8*)image + encoder->textureWidth * encoder->textureHeight;
    encoder->plane2 = (const u8*)image + encoder->_50 * encoder->_54;
    context = encoder->context;
    scan = &context->scan;
    if (context->scan.restY != 0 || scan->restX != 0) {
        return JpegEncodeMcusWithEdges(context, encoder, count);
    }

    columnCount = scan->columnCount;
    done = 0;
    rowCount = scan->rowCount;
    column = encoder->column;
    total = columnCount * rowCount;
    row = encoder->row;
    countdown = context->restartCountdown;
    while (row < rowCount && done < count) {
        while (column < columnCount && done < count) {
            result = context->encode(column, row, scan);
            if (result < 0) {
                return result;
            }
            done++;
            column++;
            if (--countdown == 0) {
                JpegWriteRestart(context);
                countdown = context->restartInterval;
            }
        }
        if (column >= columnCount) {
            column = 0;
            row++;
        }
    }
    if (row == rowCount && column == 0) {
        JpegPutEnd(&context->stream);
        if (context->stream.isOverflow == TRUE) {
            JpegGetStreamSize(&context->stream, &encoder->size);
            return JPEG_ERROR_BUFFER;
        }
    }

    scan->column = column;
    encoder->column = column;
    scan->row = row;
    encoder->row = row;
    JpegGetStreamSize(&context->stream, &encoder->size);
    context->restartCountdown = countdown;
    return total - column - row * columnCount;
}

static s32 Encode4x1(s32 column, s32 row, JpegScan* scan);
static s32 Encode2x2(s32 column, s32 row, JpegScan* scan);
static s32 Encode2x1(s32 column, s32 row, JpegScan* scan);

static void SelectEncode(JpegContext* context, u8 sampling) {
    switch (sampling) {
    case JPEG_SAMPLING_4x1:
        context->encode = Encode4x1;
        break;
    case JPEG_SAMPLING_2x2:
        context->encode = Encode2x2;
        break;
    case JPEG_SAMPLING_2x1:
        context->encode = Encode2x1;
        break;
    }
}

#define ENCODE(transform, block, stride, target) \
    transform(block, values, stride); \
    result = JpegEncodeBlock(values, target); \
    if (result < 0) { \
        return result; \
    }

static s32 Encode4x1(s32 column, s32 row, JpegScan* scan) {
    s32 values[64];
    JpegPixels pixels;
    u8* luma;
    JpegComponent* component;
    s32 result;

    result = scan->read(&pixels, scan->encoder, column * 32, row * 8);
    if (result < 0) {
        return result;
    }

    luma = pixels.values;
    component = &scan->planes[0].component;
    ENCODE(JpegTransform, luma, component->stride, component);
    ENCODE(JpegTransform, luma + 8, component->stride, component);
    ENCODE(JpegTransform, luma + 16, component->stride, component);
    ENCODE(JpegTransform, luma + 24, component->stride, component);
    component = &scan->planes[1].component;
    ENCODE(JpegTransformSigned, (s8*)pixels.values + 256, component->stride, component);
    component = &scan->planes[2].component;
    ENCODE(JpegTransformSigned, (s8*)pixels.values + 320, component->stride, component);
    return 0;
}

static s32 Encode2x2(s32 column, s32 row, JpegScan* scan) {
    s32 values[64];
    JpegPixels pixels;
    u8* luma;
    JpegComponent* component;
    s32 result;

    result = scan->read(&pixels, scan->encoder, column * 16, row * 16);
    if (result < 0) {
        return result;
    }

    luma = pixels.values;
    component = &scan->planes[0].component;
    ENCODE(JpegTransform, luma, component->stride, component);
    ENCODE(JpegTransform, luma + 8, component->stride, component);
    ENCODE(JpegTransform, luma + 128, component->stride, component);
    ENCODE(JpegTransform, luma + 136, component->stride, component);
    component = &scan->planes[1].component;
    ENCODE(JpegTransformSigned, (s8*)pixels.values + 256, component->stride, component);
    component = &scan->planes[2].component;
    ENCODE(JpegTransformSigned, (s8*)pixels.values + 320, component->stride, component);
    return 0;
}

static s32 Encode2x1(s32 column, s32 row, JpegScan* scan) {
    s32 values[64];
    JpegPixels pixels;
    u8* luma;
    JpegComponent* component;
    s32 result;

    result = scan->read(&pixels, scan->encoder, column * 16, row * 8);
    if (result < 0) {
        return result;
    }

    luma = pixels.values;
    component = &scan->planes[0].component;
    ENCODE(JpegTransform, luma, component->stride, component);
    ENCODE(JpegTransform, luma + 8, component->stride, component);
    component = &scan->planes[1].component;
    ENCODE(JpegTransformSigned, (s8*)pixels.values + 128, component->stride, component);
    component = &scan->planes[2].component;
    ENCODE(JpegTransformSigned, (s8*)pixels.values + 192, component->stride, component);
    return 0;
}

static s32 WriteScanHeader(JpegContext* context) {
    JpegStream* stream = &context->stream;

    JpegPutShort(stream, MARKER_SCAN);
    JpegPutShort(stream, 12);

    // The number and the Huffman tables of each component
    JpegPutByte(stream, 3);
    JpegPutByte(stream, 0);
    JpegPutByte(stream, 0x00);
    JpegPutByte(stream, 1);
    JpegPutByte(stream, 0x11);
    JpegPutByte(stream, 2);
    JpegPutByte(stream, 0x11);

    // All the values, from 0 to 63
    JpegPutByte(stream, 0);
    JpegPutByte(stream, 63);
    JpegPutByte(stream, 0);
    return 0;
}

// The square root of 2, multiplied by the cosine of n * pi / 16, in 1/16384. They are of the fast transform of Arai, Agui and
// Nakajima. What it leaves to multiply is in the quantization tables.
#define COS_2 15137
#define COS_4 11585
#define COS_6 6270

void JpegTransform(const u8* pixels, s32* values, s32 stride) {
    s32 work[64];
    s32 oddA;
    s32 sum07;
    s32 sum16;
    s32 sum25;
    s32 sum34;
    s32 difference34;
    s32 difference25;
    s32 difference16;
    s32 difference07;
    s32 evenSumA;
    s32 evenSumB;
    s32 evenDifferenceB;
    s32 evenDifferenceA;
    s32 oddB;
    s32 oddC;
    s32 evenTurn;
    s32 turnA;
    s32 turnB;
    s32 turnC;
    s32 oddSum;
    s32 oddDifference;
    s32* row;
    int i;

    row = work;
    for (i = 0; i < 8; i++) {
        sum07 = pixels[0] + pixels[7];
        difference07 = pixels[0] - pixels[7];
        sum16 = pixels[1] + pixels[6];
        difference16 = pixels[1] - pixels[6];
        sum25 = pixels[2] + pixels[5];
        difference25 = pixels[2] - pixels[5];
        sum34 = pixels[3] + pixels[4];
        difference34 = pixels[3] - pixels[4];
        oddA = difference34 + difference25;
        oddB = difference25 + difference16;
        oddC = difference16 + difference07;
        evenSumA = sum07 + sum34;
        evenSumB = sum16 + sum25;
        evenDifferenceA = sum07 - sum34;
        evenDifferenceB = sum16 - sum25;
        evenTurn = ((evenDifferenceA + evenDifferenceB) * COS_4) >> 14;
        row[0] = evenSumA + evenSumB - 1024;
        row[32] = evenSumA - evenSumB;
        row[16] = evenDifferenceA + evenTurn;
        row[48] = evenDifferenceA - evenTurn;
        turnA = (oddA * COS_2 - oddC * COS_6) >> 14;
        turnC = (oddC * COS_2 + oddA * COS_6) >> 14;
        turnB = (oddB * COS_4) >> 14;
        oddSum = difference07 + turnB;
        oddDifference = difference07 - turnB;
        row[8] = oddSum + turnC;
        row[56] = oddSum - turnC;
        row[24] = oddDifference - turnA;
        row[40] = oddDifference + turnA;
        pixels += stride;
        row++;
    }

    row = work;
    for (i = 0; i < 8; i++) {
        sum07 = row[0] + row[7];
        difference07 = row[0] - row[7];
        sum16 = row[1] + row[6];
        difference16 = row[1] - row[6];
        sum25 = row[2] + row[5];
        difference25 = row[2] - row[5];
        sum34 = row[3] + row[4];
        difference34 = row[3] - row[4];
        oddA = difference34 + difference25;
        oddB = difference25 + difference16;
        oddC = difference16 + difference07;
        evenSumA = sum07 + sum34;
        evenDifferenceA = sum07 - sum34;
        evenSumB = sum16 + sum25;
        evenDifferenceB = sum16 - sum25;
        evenTurn = ((evenDifferenceA + evenDifferenceB) * COS_4) >> 14;
        values[0] = evenSumA + evenSumB;
        values[32] = evenSumA - evenSumB;
        values[16] = evenDifferenceA + evenTurn;
        values[48] = evenDifferenceA - evenTurn;
        turnA = (oddA * (COS_2 - COS_6) + (oddA - oddC) * COS_6) >> 14;
        turnC = (oddC * (COS_2 + COS_6) + (oddA - oddC) * COS_6) >> 14;
        turnB = (oddB * COS_4) >> 14;
        oddSum = difference07 + turnB;
        oddDifference = difference07 - turnB;
        values[40] = oddDifference + turnA;
        values[24] = oddDifference - turnA;
        values[8] = oddSum + turnC;
        values[56] = oddSum - turnC;
        row += 8;
        values++;
    }
}

void JpegTransformSigned(const s8* pixels, s32* values, s32 stride) {
    s32 work[64];
    s32 oddA;
    s32 sum07;
    s32 sum16;
    s32 sum25;
    s32 sum34;
    s32 difference34;
    s32 difference25;
    s32 difference16;
    s32 difference07;
    s32 evenSumA;
    s32 evenSumB;
    s32 evenDifferenceB;
    s32 evenDifferenceA;
    s32 oddB;
    s32 oddC;
    s32 evenTurn;
    s32 turnA;
    s32 turnB;
    s32 turnC;
    s32 oddSum;
    s32 oddDifference;
    s32* row;
    int i;

    row = work;
    for (i = 0; i < 8; i++) {
        sum07 = pixels[0] + pixels[7];
        difference07 = pixels[0] - pixels[7];
        sum16 = pixels[1] + pixels[6];
        difference16 = pixels[1] - pixels[6];
        sum25 = pixels[2] + pixels[5];
        difference25 = pixels[2] - pixels[5];
        sum34 = pixels[3] + pixels[4];
        difference34 = pixels[3] - pixels[4];
        oddA = difference34 + difference25;
        oddB = difference25 + difference16;
        oddC = difference16 + difference07;
        evenSumA = sum07 + sum34;
        evenSumB = sum16 + sum25;
        evenDifferenceA = sum07 - sum34;
        evenDifferenceB = sum16 - sum25;
        evenTurn = ((evenDifferenceA + evenDifferenceB) * COS_4) >> 14;
        row[0] = evenSumA + evenSumB;
        row[32] = evenSumA - evenSumB;
        row[16] = evenDifferenceA + evenTurn;
        row[48] = evenDifferenceA - evenTurn;
        turnA = (oddA * COS_2 - oddC * COS_6) >> 14;
        turnC = (oddC * COS_2 + oddA * COS_6) >> 14;
        turnB = (oddB * COS_4) >> 14;
        oddSum = difference07 + turnB;
        oddDifference = difference07 - turnB;
        row[8] = oddSum + turnC;
        row[56] = oddSum - turnC;
        row[24] = oddDifference - turnA;
        row[40] = oddDifference + turnA;
        pixels += stride;
        row++;
    }

    row = work;
    for (i = 0; i < 8; i++) {
        sum07 = row[0] + row[7];
        difference07 = row[0] - row[7];
        sum16 = row[1] + row[6];
        difference16 = row[1] - row[6];
        sum25 = row[2] + row[5];
        difference25 = row[2] - row[5];
        sum34 = row[3] + row[4];
        difference34 = row[3] - row[4];
        oddA = difference34 + difference25;
        oddB = difference25 + difference16;
        oddC = difference16 + difference07;
        evenSumA = sum07 + sum34;
        evenDifferenceA = sum07 - sum34;
        evenSumB = sum16 + sum25;
        evenDifferenceB = sum16 - sum25;
        evenTurn = ((evenDifferenceA + evenDifferenceB) * COS_4) >> 14;
        values[0] = evenSumA + evenSumB;
        values[32] = evenSumA - evenSumB;
        values[16] = evenDifferenceA + evenTurn;
        values[48] = evenDifferenceA - evenTurn;
        turnA = (oddA * (COS_2 - COS_6) + (oddA - oddC) * COS_6) >> 14;
        turnC = (oddC * (COS_2 + COS_6) + (oddA - oddC) * COS_6) >> 14;
        turnB = (oddB * COS_4) >> 14;
        oddSum = difference07 + turnB;
        oddDifference = difference07 - turnB;
        values[40] = oddDifference + turnA;
        values[24] = oddDifference - turnA;
        values[8] = oddSum + turnC;
        values[56] = oddSum - turnC;
        row += 8;
        values++;
    }
}
