#include "revolution/cx/CXInternal.h"

u32 CXGetUncompressedSize(const void* src) {
    u32 size = swap32(*(u32*)src) >> 8;

    if (size == 0) {
        size = swap32(*((u32*)src + 1));
    }
    return size;
}

void CXUncompressLZ(const void* src, void* dest) {
    const u8* in = (const u8*)src;
    u8* out = (u8*)dest;
    u32 left = swap32(*(u32*)in) >> 8;
    BOOL longLengths = (*in & 0xF) ? TRUE : FALSE;

    in += 4;
    if (left == 0) {
        left = swap32(*(u32*)in);
        in += 4;
    }

    while (left > 0) {
        u32 i;
        u32 flags = *in++;

        for (i = 0; i < 8; i++) {
            if (!(flags & 0x80)) {
                *out++ = *in++;
                left--;
            } else {
                s32 length = *in >> 4;
                s32 offset;

                if (!longLengths) {
                    length += 3;
                } else if (length == 1) {
                    length = (*in++ & 0xF) << 12;
                    length |= *in++ << 4;
                    length |= *in >> 4;
                    length += 0x111;
                } else if (length == 0) {
                    length = (*in++ & 0xF) << 4;
                    length |= *in >> 4;
                    length += 0x11;
                } else {
                    length += 1;
                }

                offset = (*in++ & 0xF) << 8;
                offset = (offset | *in++) + 1;

                if (length > left) {
                    length = (s32)left;
                }
                left -= length;

                do {
                    *out = out[-offset];
                    out++;
                } while (--length > 0);
            }

            if (left == 0) {
                break;
            }
            flags <<= 1;
        }
    }
}

void CXUncompressHuffman(const void* src, void* dest) {
    u32* in = (u32*)src;
    u32* out = (u32*)dest;
    s32 left = (s32)(swap32(*in) >> 8);
    u8* node = (left != 0) ? (u8*)in + 4 : (u8*)in + 8;
    u8* root = node + 1;
    u32 bits = *(u8*)in & 0xF;
    u32 outWord = 0;
    u32 count = 0;
    u32 symbolsPerWord = 4 + (bits & 7);

    if (left == 0) {
        left = (s32)swap32(*(in + 1));
    }

    in = (u32*)(node + ((*node + 1) << 1));
    node = root;

    while (left > 0) {
        s32 inBits = 32;
        u32 inWord = swap32(*in++);

        while (--inBits >= 0) {
            u32 side = inWord >> 31;
            u32 flags = *node;

            flags <<= side;
            node = (u8*)(((u32)node & ~1) + (((*node & 0x3F) + 1) << 1) + side);

            if (flags & 0x80) {
                outWord >>= bits;
                outWord |= *node << (32 - bits);
                node = root;

                if (++count == symbolsPerWord) {
                    *out++ = swap32(outWord);
                    left -= 4;
                    count = 0;
                }
            }

            if (left <= 0) {
                break;
            }
            inWord <<= 1;
        }
    }
}
