#include "revolution/cx/CXInternal.h"

#define HEADER_SIZE 8

// Reads as much of the header as there is, and returns how many bytes that was
static inline u32 readHeader(u8* headerLeft, s32* destLeft, const u8* src, u32 size, s32 destLimit) {
    u32 read = 0;

    while (*headerLeft > 0) {
        --*headerLeft;
        if (*headerLeft <= 3) {
            *destLeft |= *src << ((3 - *headerLeft) * 8);
        } else if (*headerLeft <= 6) {
            *destLeft |= *src << ((6 - *headerLeft) * 8);
        }
        src++;
        read++;

        // The last four bytes exist only when the size in the first ones is 0
        if (*headerLeft == 4 && *destLeft > 0) {
            *headerLeft = 0;
        }
        if (--size == 0 && *headerLeft > 0) {
            return read;
        }
    }

    if (destLimit > 0 && destLimit < *destLeft) {
        *destLeft = destLimit;
    }
    return read;
}

void CXInitUncompContextHuffman(CXUncompContextHuffman* context, void* dest) {
    context->dest = (u8*)dest;
    context->destLeft = 0;
    context->symbolBits = 0;
    context->treeLeft = -1;
    context->node = &context->tree[0];
    context->destWord = 0;
    context->destBits = 0;
    context->srcWord = 0;
    context->srcBits = 0;
    context->headerLeft = HEADER_SIZE;
    context->destLimit = 0;
}

s32 CXReadUncompHuffman(CXUncompContextHuffman* context, const void* data, u32 size) {
    const u8* src = (const u8*)data;

    if (context->headerLeft > 0) {
        u32 read;

        if (context->headerLeft == HEADER_SIZE) {
            context->symbolBits = (u8)(*src & 0xF);
            if ((*src & CX_TYPE_MASK) != CX_TYPE_HUFFMAN) {
                return CX_ERR_UNSUPPORTED;
            }
            if (context->symbolBits != 4 && context->symbolBits != 8) {
                return CX_ERR_UNSUPPORTED;
            }
        }

        read = readHeader(&context->headerLeft, &context->destLeft, src, size, context->destLimit);
        src += read;
        size -= read;
        if (size == 0) {
            return context->headerLeft == 0 ? context->destLeft : CX_ERR_UNSUPPORTED;
        }
    }

    if (context->treeLeft < 0) {
        context->treeLeft = (s16)((*src + 1) * 2 - 1);
        *context->node++ = *src++;
        size--;
    }

    while (context->treeLeft > 0) {
        if (size == 0) {
            return context->destLeft;
        }

        *context->node++ = *src++;
        context->treeLeft--;
        size--;

        if (context->treeLeft == 0) {
            context->node = &context->tree[1];
            if (!CXiVerifyHuffmanTable_(context->tree, context->symbolBits)) {
                return CX_ERR_ILLEGAL_TABLE;
            }
        }
    }

    while (context->destLeft > 0) {
        while (context->srcBits < 32) {
            if (size == 0) {
                return context->destLeft;
            }
            context->srcWord |= *src++ << context->srcBits;
            size--;
            context->srcBits += 8;
        }

        while (context->srcBits > 0) {
            u32 side = context->srcWord >> 31;
            u32 isLeaf = (*(volatile u8*)context->node << side) & 0x80;

            context->node = (u8*)(((u32)context->node & ~1) + (((*context->node & 0x3F) + 1) * 2) + side);
            context->srcWord <<= 1;
            context->srcBits--;

            if (isLeaf) {
                context->destWord >>= context->symbolBits;
                context->destWord |= *context->node << (32 - context->symbolBits);
                context->node = &context->tree[1];
                context->destBits += context->symbolBits;

                if (context->destLeft <= context->destBits / 8) {
                    context->destWord >>= 32 - context->destBits;
                    context->destBits = 32;
                }

                if (context->destBits == 32) {
                    *(u32*)context->dest = swap32(context->destWord);
                    context->dest += 4;
                    context->destLeft -= 4;
                    context->destBits = 0;
                    if (context->destLeft <= 0) {
                        goto finished;
                    }
                }
            }
        }
    }

finished:
    if (context->destLimit == 0 && size > 32) {
        return CX_ERR_SRC_REMAINDER;
    }
    return CX_ERR_SUCCESS;
}
