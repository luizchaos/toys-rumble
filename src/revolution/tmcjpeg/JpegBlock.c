#include "revolution/tmcjpeg_internal.h"

s32 JpegEncodeBlock(s32* values, JpegComponent* component) {
    u16 masks[17] = {0x0000, 0x0001, 0x0003, 0x0007, 0x000F, 0x001F, 0x003F, 0x007F, 0x00FF,
                     0x01FF, 0x03FF, 0x07FF, 0x0FFF, 0x1FFF, 0x3FFF, 0x7FFF, 0xFFFF};
    JpegHuffman* huffman;
    s32 value;
    s32 bitCount;
    s32 i;
    s32 zeroCount;
    s32* scale;
    JpegStream* stream;
    const s32* zigzag;
    JpegPutBitsFunc putBits;
    s32 dc;
    s32 difference;
    s32 dcBitCount;
    s32 magnitude;
    u32 bits;
    s32 freeBits;

    zigzag = component->zigzag + 1;
    stream = component->stream;
    JpegSelectPutBits(component);
    putBits = component->putBits;
    scale = component->scale;
    huffman = component->huffman;

    dc = values[0];
    if (dc < 0) {
        dc = -dc;
        dc = -((scale[0] * dc + 0x8000) >> 16);
    } else {
        dc = (scale[0] * dc + 0x8000) >> 16;
    }
    difference = dc - component->lastDc;
    component->lastDc = dc;
    magnitude = difference;
    if (difference < 0) {
        magnitude = -difference;
        difference--;
    }
    dcBitCount = 0;
    while (magnitude > 0) {
        magnitude >>= 1;
        dcBitCount++;
    }
    if (dcBitCount >= huffman->dc.count) {
        return JPEG_ERROR_ENCODE;
    }
    freeBits = 32 - huffman->dc.sizes[dcBitCount];
    bits = huffman->dc.codes[dcBitCount];
    freeBits -= dcBitCount;
    bits <<= dcBitCount;
    bits |= difference & masks[dcBitCount];
    if (freeBits < 16) {
        putBits(stream, bits, 32 - freeBits);
        bits = 0;
        freeBits = 32;
    }

    zeroCount = 0;
    for (i = 1; i < 64; i++) {
        s32 index = *zigzag++;
        s32 coefficient = values[index];
        s32 factor = scale[index];
        if (coefficient <= 0) {
            value = -((-coefficient * factor + 0x8000) >> 16);
        } else {
            value = (coefficient * factor + 0x8000) >> 16;
        }
        if (value == 0) {
            zeroCount++;
            continue;
        }

        // A code has the count of zeros before the value, until 15. 0xF0 is 16 zeros.
        while (zeroCount > 15) {
            zeroCount -= 16;
            freeBits -= huffman->ac.sizes[0xF0];
            bits <<= huffman->ac.sizes[0xF0];
            bits += huffman->ac.codes[0xF0];
            if (freeBits < 16) {
                putBits(stream, bits, 32 - freeBits);
                bits = 0;
                freeBits = 32;
            }
        }

        magnitude = value;
        if (value < 0) {
            magnitude = -value;
            value--;
        }
        bitCount = 0;
        do {
            bitCount++;
        } while (magnitude >> bitCount);
        if (bitCount >= huffman->ac.count) {
            return JPEG_ERROR_ENCODE;
        }
        freeBits -= huffman->ac.sizes[(zeroCount << 4) + bitCount];
        bits <<= huffman->ac.sizes[(zeroCount << 4) + bitCount];
        bits += huffman->ac.codes[(zeroCount << 4) + bitCount];
        zeroCount = 0;
        if (freeBits < 16) {
            putBits(stream, bits, 32 - freeBits);
            bits = 0;
            freeBits = 32;
        }
        freeBits -= bitCount;
        bits <<= bitCount;
        bits |= value & masks[bitCount];
        if (freeBits < 16) {
            putBits(stream, bits, 32 - freeBits);
            bits = 0;
            freeBits = 32;
        }
    }

    if (zeroCount > 0) { // The rest of the block is zero
        freeBits -= huffman->ac.sizes[0];
        bits <<= huffman->ac.sizes[0];
        bits += huffman->ac.codes[0];
        putBits(stream, bits, 32 - freeBits);
    } else if (freeBits != 32) {
        putBits(stream, bits, 32 - freeBits);
    }
    return 0;
}

static s32 EncodeEdge4x1(s32 column, s32 row, s32 edge, JpegScan* scan);
static s32 EncodeEdge2x2(s32 column, s32 row, s32 edge, JpegScan* scan);
static s32 EncodeEdge2x1(s32 column, s32 row, s32 edge, JpegScan* scan);

void JpegSelectEncodeEdge(JpegContext* context, u8 sampling) {
    switch (sampling) {
    case JPEG_SAMPLING_4x1:
        context->encodeEdge = EncodeEdge4x1;
        break;
    case JPEG_SAMPLING_2x2:
        context->encodeEdge = EncodeEdge2x2;
        break;
    case JPEG_SAMPLING_2x1:
        context->encodeEdge = EncodeEdge2x1;
        break;
    }
}

s32 JpegEncodeMcusWithEdges(JpegContext* context, JpegEncoder* encoder, s32 count) {
    JpegScan* scan;
    s32 column;
    s32 row;
    s32 lastColumn;
    s32 lastRow;
    s32 result;
    s32 total;
    s32 done;
    s32 countdown;

    scan = &context->scan;
    done = 0;
    countdown = context->restartCountdown;
    lastColumn = scan->columnCount - 1;
    row = scan->row;
    total = scan->columnCount * scan->rowCount;
    column = scan->column;
    lastRow = scan->rowCount - 1;

    while (row < lastRow && done < count) {
        while (column < lastColumn && done < count) {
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
        if (done < count) {
            result = context->encodeEdge(column, row, JPEG_EDGE_RIGHT, scan);
            if (result < 0) {
                return result;
            }
            column = 0;
            done++;
            row++;
            if (--countdown == 0) {
                JpegWriteRestart(context);
                countdown = context->restartInterval;
            }
        }
    }

    while (column < lastColumn && done < count) {
        result = context->encodeEdge(column, row, JPEG_EDGE_BOTTOM, scan);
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
    if (done < count) {
        result = context->encodeEdge(column, row, JPEG_EDGE_CORNER, scan);
        if (result < 0) {
            return result;
        }
        column = 0;
        row++;
        if (--countdown == 0) {
            JpegWriteRestart(context);
            countdown = context->restartInterval;
        }
        JpegPutEnd(&context->stream);
        if (context->stream.isOverflow) {
            JpegGetStreamSize(&context->stream, &encoder->size);
            return JPEG_ERROR_BUFFER;
        }
    }

    scan->column = column;
    encoder->column = column;
    scan->row = row;
    encoder->row = row;
    context->restartCountdown = countdown;
    JpegGetStreamSize(&context->stream, &encoder->size);
    return total - column - row * scan->columnCount;
}

#define ENCODE(transform, block, stride, target) \
    transform(block, values, stride); \
    result = JpegEncodeBlock(values, target); \
    if (result < 0) { \
        return result; \
    }

static s32 EncodeEdge4x1(s32 column, s32 row, s32 edge, JpegScan* scan) {
    s32 values[64];
    JpegPixels buffer;
    JpegPixels* pixels;
    u8* luma;
    JpegComponent* component;
    s32 result;

    pixels = &buffer;
    result = scan->readEdge(pixels, scan->encoder, column * 32, row * 8);
    if (result < 0) {
        return result;
    }

    luma = pixels->values;
    component = &scan->planes[0].component;
    ENCODE(JpegTransform, luma, 32, component);
    ENCODE(JpegTransform, luma + 8, 32, component);
    ENCODE(JpegTransform, luma + 16, 32, component);
    ENCODE(JpegTransform, luma + 24, 32, component);
    ENCODE(JpegTransformSigned, (s8*)pixels->values + 256, 8, &scan->planes[1].component);
    ENCODE(JpegTransformSigned, (s8*)pixels->values + 320, 8, &scan->planes[2].component);
    return 0;
}

static s32 EncodeEdge2x2(s32 column, s32 row, s32 edge, JpegScan* scan) {
    s32 values[64];
    JpegPixels buffer;
    JpegPixels* pixels;
    u8* luma;
    JpegComponent* component;
    s32 result;

    pixels = &buffer;
    result = scan->readEdge(pixels, scan->encoder, column * 16, row * 16);
    if (result < 0) {
        return result;
    }

    luma = pixels->values;
    component = &scan->planes[0].component;
    ENCODE(JpegTransform, luma, 16, component);
    ENCODE(JpegTransform, luma + 8, 16, component);
    ENCODE(JpegTransform, luma + 128, 16, component);
    ENCODE(JpegTransform, luma + 136, 16, component);
    ENCODE(JpegTransformSigned, (s8*)pixels->values + 256, 8, &scan->planes[1].component);
    ENCODE(JpegTransformSigned, (s8*)pixels->values + 320, 8, &scan->planes[2].component);
    return 0;
}

static s32 EncodeEdge2x1(s32 column, s32 row, s32 edge, JpegScan* scan) {
    s32 values[64];
    JpegPixels buffer;
    JpegPixels* pixels;
    u8* luma;
    JpegComponent* component;
    s32 result;

    pixels = &buffer;
    result = scan->readEdge(pixels, scan->encoder, column * 16, row * 8);
    if (result < 0) {
        return result;
    }

    luma = pixels->values;
    component = &scan->planes[0].component;
    ENCODE(JpegTransform, luma, 16, component);
    ENCODE(JpegTransform, luma + 8, 16, component);
    ENCODE(JpegTransformSigned, (s8*)pixels->values + 128, 8, &scan->planes[1].component);
    ENCODE(JpegTransformSigned, (s8*)pixels->values + 192, 8, &scan->planes[2].component);
    return 0;
}
