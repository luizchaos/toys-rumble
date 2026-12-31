#include <string.h>

#include "revolution/net.h"

// SHA-1, as in FIPS 180

// It does nothing in a release, but it still counts for the size that decides the inlining
#define ASSERT(condition) ((void)0)

#define ROTATE_LEFT(x, bits) (((x) << (bits)) | ((x) >> (32 - (bits))))

// Only the last 16 words of the schedule are necessary
#define NEXT_WORD(i)                                                                                                   \
    if ((i) >= 16) {                                                                                                   \
        words[(i) & 15] = ROTATE_LEFT(words[((i) - 3) & 15] ^ words[((i) - 8) & 15] ^                                  \
                                          (words[((i) - 16) & 15] ^ words[((i) - 14) & 15]),                           \
                                      1);                                                                              \
    }

#define STEP(function, constant)                                                                                       \
    next = (function) + (constant);                                                                                    \
    NEXT_WORD(i);                                                                                                      \
    next = words[i & 15] + (ROTATE_LEFT(a, 5) + (next + e));                                                           \
    e = d;                                                                                                             \
    d = c;                                                                                                             \
    c = ROTATE_LEFT(b, 30);                                                                                            \
    b = a;                                                                                                             \
    a = next

static const u8 sEndMark = 0x80;
static const u8 sZeros[8] = {0};

static void NETSHA1ProcessBlock(NETSHA1Context* context) {
    u32 words[16];
    u32 a, b, c, d, e, next;
    int i;

    a = context->state[0];
    b = context->state[1];
    c = context->state[2];
    d = context->state[3];
    e = context->state[4];
    for (i = 0; i < 16; i++) {
        words[i] = ((u32*)context->buffer)[i];
    }

    for (i = 0; i < 20; i++) {
        STEP((b & c) | (~b & d), 0x5A827999);
    }
    for (; i < 40; i++) {
        STEP(b ^ c ^ d, 0x6ED9EBA1);
    }
    for (; i < 60; i++) {
        STEP((c & d) | (b & (c | d)), 0x8F1BBCDC);
    }
    for (; i < 80; i++) {
        STEP(b ^ c ^ d, 0xCA62C1D6);
    }

    context->state[0] += a;
    context->state[1] += b;
    context->state[2] += c;
    context->state[3] += d;
    context->state[4] += e;
}

static inline void AddZeros(NETSHA1Context* context, u32 length) {
    u32 part;

    while (length != 0) {
        part = NET_SHA1_BLOCK_SIZE - context->bufferLength;
        if (part > length) {
            part = length;
        }
        memset(context->buffer + context->bufferLength, 0, part);
        length -= part;
        context->bufferLength += part;
        if (context->bufferLength >= NET_SHA1_BLOCK_SIZE) {
            NETSHA1ProcessBlock(context);
            context->bufferLength = 0;
            if (++context->blockCountLow == 0) {
                context->blockCountHigh++;
            }
        }
    }
}

void NETSHA1GetDigest(NETSHA1Context* context, void* digest) {
    u32 bitLength[2]; // Big endian

    bitLength[1] = (context->blockCountLow << 9) + (context->bufferLength << 3);
    bitLength[0] = (context->blockCountHigh << 9) + (context->blockCountLow >> 23);
    NETSHA1Update(context, &sEndMark, 1);
    if (NET_SHA1_BLOCK_SIZE - context->bufferLength < sizeof(bitLength)) {
        NETSHA1Update(context, sZeros, NET_SHA1_BLOCK_SIZE - context->bufferLength);
    }
    AddZeros(context, NET_SHA1_BLOCK_SIZE - sizeof(bitLength) - context->bufferLength);
    NETSHA1Update(context, bitLength, sizeof(bitLength));
    memcpy(digest, context->state, NET_SHA1_DIGEST_SIZE);
}

void NETSHA1Update(NETSHA1Context* context, const void* input, u32 length) {
    u32 part;

    ASSERT(input != NULL || length == 0);

    while (length != 0) {
        part = NET_SHA1_BLOCK_SIZE - context->bufferLength;
        if (part > length) {
            part = length;
        }
        memcpy(context->buffer + context->bufferLength, input, part);
        input = (const u8*)input + part;
        length -= part;
        context->bufferLength += part;
        if (context->bufferLength >= NET_SHA1_BLOCK_SIZE) {
            NETSHA1ProcessBlock(context);
            context->bufferLength = 0;
            if (++context->blockCountLow == 0) {
                context->blockCountHigh++;
            }
        }
    }
}

void NETSHA1Init(NETSHA1Context* context) {
    context->blockCountLow = 0;
    context->blockCountHigh = 0;
    context->bufferLength = 0;
    context->state[0] = 0x67452301;
    context->state[1] = 0xEFCDAB89;
    context->state[2] = 0x98BADCFE;
    context->state[3] = 0x10325476;
    context->state[4] = 0xC3D2E1F0;
}
