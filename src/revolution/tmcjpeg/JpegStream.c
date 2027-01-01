#include "revolution/tmcjpeg_internal.h"

static const u8 sMasks[9] = {0x00, 0x01, 0x03, 0x07, 0x0F, 0x1F, 0x3F, 0x7F, 0xFF};

static inline u32 Mask(u32 bits, s32 count) {
    return bits & sMasks[count];
}

static void PutBitsFast(JpegStream* stream, u32 bits, s32 count);

// A full buffer starts again from the start. The file is lost, but its size is still right.
static inline void CheckOverflow(JpegStream* stream) {
    if (stream->current - stream->start >= stream->size) {
        stream->isOverflow = TRUE;
        stream->writtenSize += stream->current - stream->start;
        stream->current = stream->start;
    }
}

static inline void Put(JpegStream* stream, u8 value) {
    *stream->current++ = value;
    CheckOverflow(stream);
}

// The rest of the byte is ones
static inline void FinishByte(JpegStream* stream) {
    if (stream->freeBits != 8) {
        JpegPutBits(stream, sMasks[stream->freeBits], stream->freeBits);
    }
}

void JpegInitStream(JpegStream* stream, void* buffer, u32 size) {
    stream->start = buffer;
    stream->current = buffer;
    stream->freeBits = 8;
    stream->size = size;
    stream->writtenSize = 0;
    stream->isOverflow = FALSE;
}

void JpegGetStreamSize(JpegStream* stream, u32* size) {
    *size = stream->writtenSize + (stream->current - stream->start);
}

void JpegPutByte(JpegStream* stream, u8 value) {
    Put(stream, value);
    *stream->current = 0;
}

void JpegPutShort(JpegStream* stream, u16 value) {
    Put(stream, value >> 8);
    Put(stream, value);
    *stream->current = 0;
}

void JpegPutBytes(JpegStream* stream, const u8* data, s32 count) {
    int i;
    for (i = 0; i < count; i++) {
        CheckOverflow(stream);
        *stream->current = *data++;
        stream->current++;
    }
    *stream->current = 0;
}

void JpegPutMarker(JpegStream* stream, u16 marker) {
    FinishByte(stream);
    CheckOverflow(stream);
    JpegPutShort(stream, marker);
}

void JpegPutEnd(JpegStream* stream) {
    FinishByte(stream);
    CheckOverflow(stream);
    Put(stream, 0xFF);
    *stream->current++ = 0xD9;
}

// A block never uses 256 bytes, so far from the end there is no need to check
void JpegSelectPutBits(JpegComponent* component) {
    JpegStream* stream = component->stream;
    if (stream->current - stream->start >= stream->size - 256) {
        component->putBits = JpegPutBits;
    } else {
        component->putBits = PutBitsFast;
    }
}

// After a byte 0xFF of data there is a 0, to be different from the markers
static void PutBitsFast(JpegStream* stream, u32 bits, s32 count) {
    s32 byte = *stream->current;
    s32 freeBits = stream->freeBits;
    while (count > freeBits) {
        byte |= Mask((s32)bits >> (count - freeBits), freeBits);
        *stream->current++ = byte;
        if (byte == 0xFF) {
            *stream->current++ = 0;
        }
        count -= freeBits;
        freeBits = 8;
        byte = 0;
    }
    if (count == freeBits) {
        byte |= Mask(bits, count);
        stream->freeBits = 8;
        *stream->current++ = byte;
        if (byte == 0xFF) {
            *stream->current++ = 0;
        }
        *stream->current = 0;
    } else {
        freeBits -= count;
        byte |= Mask(bits, count) << freeBits;
        *stream->current = byte;
        stream->freeBits = freeBits;
    }
}

void JpegPutBits(JpegStream* stream, u32 bits, s32 count) {
    const u8* masks = sMasks;
    s32 byte = *stream->current;
    s32 freeBits = stream->freeBits;
    while (count > freeBits) {
        byte |= ((s32)bits >> (count - freeBits)) & masks[freeBits];
        Put(stream, byte);
        if (byte == 0xFF) {
            Put(stream, 0);
        }
        count -= freeBits;
        freeBits = 8;
        byte = 0;
    }
    if (count == freeBits) {
        byte |= Mask(bits, count);
        stream->freeBits = 8;
        Put(stream, byte);
        if (byte == 0xFF) {
            Put(stream, 0);
        }
        *stream->current = 0;
    } else {
        freeBits -= count;
        byte |= Mask(bits, count) << freeBits;
        *stream->current = byte;
        stream->freeBits = freeBits;
    }
}
