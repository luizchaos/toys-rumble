#include "revolution/cx/CXInternal.h"

// Files are padded to 32 bytes, so more than that after the end is an error
#define MAX_PADDING 32

// LH and LRC first read a value of 9 bits: a byte, or the length of a copy when it is 0x100 or more
#define SYMBOL_BITS 9
#define LH_OFFSET_BITS 5
#define LRC_OFFSET_BITS 12

#define BYTES_READ(in, src) ((u32)(in) - (u32)(src))

s32 CXSecureUncompressRL(const void* src, u32 srcSize, void* dest) {
    const u8* in = (const u8*)src;
    u8* out = (u8*)dest;
    u8 type = (u8)swap32(*(u32*)in);
    u32 destLeft = swap32(*(u32*)in) >> 8;
    s32 srcLeft = (s32)srcSize;

    if ((type & CX_TYPE_MASK) != CX_TYPE_RUN_LENGTH) {
        return CX_ERR_UNSUPPORTED;
    }
    if ((type & 0xF) != 0) {
        return CX_ERR_UNSUPPORTED;
    }
    if (srcSize <= 4) {
        return CX_ERR_SRC_SHORTAGE;
    }

    in += 4;
    srcLeft -= 4;
    if (destLeft == 0) {
        if (srcLeft < 4) {
            return CX_ERR_SRC_SHORTAGE;
        }
        destLeft = swap32(*(u32*)in);
        in += 4;
        srcLeft -= 4;
    }

    while (destLeft > 0) {
        u8 flags = *in++;
        s32 length = flags & 0x7F;

        if (--srcLeft < 0) {
            return CX_ERR_SRC_SHORTAGE;
        }

        if (!(flags & 0x80)) {
            length += 1;
            if (length > destLeft) {
                return CX_ERR_DEST_OVERRUN;
            }

            srcLeft -= length;
            if (srcLeft < 0) {
                return CX_ERR_SRC_SHORTAGE;
            }

            destLeft -= length;
            do {
                *out++ = *in++;
            } while (--length > 0);
        } else {
            u8 value;

            length += 3;
            if (length > destLeft) {
                return CX_ERR_DEST_OVERRUN;
            }

            destLeft -= length;
            value = *in++;
            if (--srcLeft < 0) {
                return CX_ERR_SRC_SHORTAGE;
            }
            do {
                *out++ = value;
            } while (--length > 0);
        }
    }

    if (srcLeft > MAX_PADDING) {
        return CX_ERR_SRC_REMAINDER;
    }
    return CX_ERR_SUCCESS;
}

s32 CXSecureUncompressLZ(const void* src, u32 srcSize, void* dest) {
    const u8* in = (const u8*)src;
    u8* out = (u8*)dest;
    u8 type = (u8)(swap32(*(u32*)in) & 0xFF);
    u32 destLeft = swap32(*(u32*)in) >> 8;
    s32 srcLeft = (s32)srcSize;
    BOOL longLengths = (*in & 0xF) ? TRUE : FALSE;

    if ((type & CX_TYPE_MASK) != CX_TYPE_LZ) {
        return CX_ERR_UNSUPPORTED;
    }
    if ((type & 0xF) != 0 && (type & 0xF) != 1) {
        return CX_ERR_UNSUPPORTED;
    }
    if (srcSize <= 4) {
        return CX_ERR_SRC_SHORTAGE;
    }

    in += 4;
    srcLeft -= 4;
    if (destLeft == 0) {
        if (srcLeft < 4) {
            return CX_ERR_SRC_SHORTAGE;
        }
        destLeft = swap32(*(u32*)in);
        in += 4;
        srcLeft -= 4;
    }

    while (destLeft > 0) {
        u32 i;
        u32 flags = *in++;

        if (--srcLeft < 0) {
            return CX_ERR_SRC_SHORTAGE;
        }

        for (i = 0; i < 8; i++) {
            if (!(flags & 0x80)) {
                *out++ = *in++;
                if (--srcLeft < 0) {
                    return CX_ERR_SRC_SHORTAGE;
                }
                destLeft--;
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
                    srcLeft -= 2;
                } else if (length == 0) {
                    length = (*in++ & 0xF) << 4;
                    length |= *in >> 4;
                    length += 0x11;
                    srcLeft -= 1;
                } else {
                    length += 1;
                }

                offset = (*in++ & 0xF) << 8;
                offset = (offset | *in++) + 1;
                srcLeft -= 2;

                if (srcLeft < 0) {
                    return CX_ERR_SRC_SHORTAGE;
                }
                if (length > destLeft) {
                    return CX_ERR_DEST_OVERRUN;
                }
                if ((u32)&out[-offset] < (u32)dest) {
                    return CX_ERR_DEST_OVERRUN;
                }

                destLeft -= length;
                do {
                    *out = out[-offset];
                    out++;
                } while (--length > 0);
            }

            if (destLeft == 0) {
                break;
            }
            flags <<= 1;
        }
    }

    if (srcLeft > MAX_PADDING) {
        return CX_ERR_SRC_REMAINDER;
    }
    return CX_ERR_SUCCESS;
}

// Each node has the distance to its pair of children in the lower 6 bits. Bits 7 and 6 say whether the left and right
// child are symbols. `isLeaf` marks those, since they must not be checked as nodes.
BOOL CXiVerifyHuffmanTable_(const void* table, u8 bits) {
    const u8* node = (const u8*)table;
    const u8* root = node + 1;
    u32 size = *node;
    const u8* end = (const u8*)table + (size + 1) * 2;
    u32 i;
    u8 isLeaf[0x40];
    u32 index;

    for (i = 0; i < sizeof(isLeaf); i++) {
        isLeaf[i] = 0;
    }

    if (bits == 4 && size >= 0x10) {
        return FALSE;
    }

    for (index = 1, node = root; node < end; index++, node++) {
        u32 offset;
        u32 children;

        if (isLeaf[index / 8] & (1 << (index % 8))) {
            continue;
        }

        offset = ((*node & 0x3F) + 1) << 1;
        children = (((u32)node >> 1) << 1) + offset;

        // Padding at the end
        if (*node == 0 && index >= (size << 1)) {
            continue;
        }
        if (children >= (u32)end) {
            return FALSE;
        }

        if (*node & 0x80) {
            u32 left = (index & ~1) + offset;

            isLeaf[left / 8] |= (u8)(1 << (left % 8));
        }
        if (*node & 0x40) {
            u32 right = (index & ~1) + offset + 1;

            isLeaf[right / 8] |= (u8)(1 << (right % 8));
        }
    }
    return TRUE;
}

s32 CXSecureUncompressHuffman(const void* src, u32 srcSize, void* dest) {
    const u8* in = (const u8*)src;
    u32* out = (u32*)dest;
    u8 type = (u8)(swap32(*(const u32*)in) & 0xFF);
    s32 destLeft = (s32)(swap32(*(u32*)in) >> 8);
    const u8* node = (destLeft != 0) ? in + 4 : in + 8;
    const u8* root = node + 1;
    u32 bits = *in & 0xF;
    u32 outWord = 0;
    u32 count = 0;
    u32 symbolsPerWord = (bits & 7) + 4;
    s32 srcLeft = (s32)srcSize;
    u32 treeSize = (*node + 1) << 1;

    if ((type & CX_TYPE_MASK) != CX_TYPE_HUFFMAN) {
        return CX_ERR_UNSUPPORTED;
    }
    if (bits != 4 && bits != 8) {
        return CX_ERR_UNSUPPORTED;
    }

    if (destLeft == 0) {
        if (srcSize < treeSize + 8) {
            return CX_ERR_SRC_SHORTAGE;
        }
        destLeft = (s32)swap32(*((u32*)in + 1));
    } else if (srcSize < treeSize + 4) {
        return CX_ERR_SRC_SHORTAGE;
    }

    if (!CXiVerifyHuffmanTable_(node, (u8)bits)) {
        return CX_ERR_ILLEGAL_TABLE;
    }

    in = node + treeSize;
    srcLeft -= BYTES_READ(in, src);
    if (srcLeft < 0) {
        return CX_ERR_SRC_SHORTAGE;
    }

    node = root;
    while (destLeft > 0) {
        s32 inBits = 32;
        u32 inWord = swap32(*(u32*)in);

        in += 4;
        srcLeft -= 4;
        if (srcLeft < 0) {
            return CX_ERR_SRC_SHORTAGE;
        }

        while (--inBits >= 0) {
            u32 side = inWord >> 31;
            u32 flags = *node;

            flags <<= side;
            node = (const u8*)((((u32)node >> 1) << 1) + (((*node & 0x3F) + 1) << 1) + side);

            if (flags & 0x80) {
                outWord >>= bits;
                outWord |= *node << (32 - bits);
                node = root;
                count++;

                if (destLeft <= (count * bits) >> 3) {
                    outWord >>= bits * (symbolsPerWord - count);
                    count = symbolsPerWord;
                }

                if (count == symbolsPerWord) {
                    *out++ = swap32(outWord);
                    destLeft -= 4;
                    count = 0;
                }
            }

            if (destLeft <= 0) {
                break;
            }
            inWord <<= 1;
        }
    }

    if (srcLeft > MAX_PADDING) {
        return CX_ERR_SRC_REMAINDER;
    }
    return CX_ERR_SUCCESS;
}

// Unpacks a tree whose nodes have `bits` bits into halfwords. Returns the size of the packed tree, or a size larger
// than `srcLeft` if it does not fit there.
u32 CXiHuffImportTree(u16* table, const u8* src, u8 bits, u32 srcLeft) {
    u32 size;
    u32 index = 1;
    u32 buffer = 0;
    u32 buffered = 0;
    u32 mask = (1 << bits) - 1;
    u32 read = 0;
    const u32 maxIndex = (u32)((1 << bits) * 2);

    if (bits > 8) {
        size = swap16(*(u16*)src);
        src += 2;
        read += 2;
    } else {
        size = *src;
        src += 1;
        read += 1;
    }

    size = (size + 1) * 4;
    if (srcLeft < size) {
        return size;
    }

    while (read < size) {
        while (buffered < bits) {
            buffer <<= 8;
            buffer |= *src++;
            read++;
            buffered += 8;
        }

        if (index < maxIndex) {
            table[index++] = (u16)((buffer >> (buffered - bits)) & mask);
        }
        buffered -= bits;
    }
    return size;
}

s32 CXSecureUnfilterDiff(const void* src, u32 srcSize, void* dest) {
    const u8* in = (const u8*)src;
    u8* out = (u8*)dest;
    u8 type = (u8)swap32(*(u32*)in);
    u32 is16Bit = *in & 0xF;
    s32 destLeft = (s32)(swap32(*(u32*)in) >> 8);
    u32 sum = 0;
    s32 srcLeft = (s32)srcSize;

    if ((type & CX_TYPE_MASK) != CX_TYPE_DIFF) {
        return CX_ERR_UNSUPPORTED;
    }
    if (is16Bit != 0 && is16Bit != 1) {
        return CX_ERR_UNSUPPORTED;
    }
    if (srcSize <= 4) {
        return CX_ERR_SRC_SHORTAGE;
    }

    in += 4;
    srcLeft -= 4;

    if (is16Bit != 1) {
        do {
            u8 delta = *in++;

            if (--srcLeft < 0) {
                return CX_ERR_SRC_SHORTAGE;
            }
            sum += delta;
            *out++ = (u8)sum;
        } while (--destLeft > 0);
    } else {
        do {
            u16 delta = swap16(*(u16*)in);

            in += 2;
            srcLeft -= 2;
            if (srcLeft < 0) {
                return CX_ERR_SRC_SHORTAGE;
            }
            sum += delta;
            *(u16*)out = swap16((u16)sum);
            out += 2;
            destLeft -= 2;
        } while (destLeft > 0);
    }

    if (srcLeft > MAX_PADDING) {
        return CX_ERR_SRC_REMAINDER;
    }
    return CX_ERR_SUCCESS;
}

// Same check as CXiVerifyHuffmanTable_, for the trees unpacked by CXiHuffImportTree
BOOL CXiLHVerifyTable(const void* table, u8 bits) {
    const u16* node = (const u16*)table;
    const u16* root = node + 1;
    u32 size = *node;
    const u16* end = (const u16*)table + size;
    u32 i;
    u32 index;
    const u16 offsetMask = (u16)((1 << (bits - 2)) - 1);
    const u16 leftMask = (u16)(1 << (bits - 1));
    const u16 rightMask = (u16)(1 << (bits - 2));
    u8 isLeaf[0x80];

    for (i = 0; i < sizeof(isLeaf); i++) {
        isLeaf[i] = 0;
    }

    if (size > (1U << (bits + 1))) {
        return FALSE;
    }

    for (index = 1, node = root; node < end; index++, node++) {
        u32 offset;
        u32 children;

        if (isLeaf[index / 8] & (1 << (index % 8))) {
            continue;
        }

        offset = ((*node & offsetMask) + 1) << 1;
        children = ((u32)node & ~3) + offset * 2;

        if (*node == 0 && index >= size - 4) {
            continue;
        }
        if (children >= (u32)end) {
            return FALSE;
        }

        if (*node & leftMask) {
            u32 left = (index & ~1) + offset;

            isLeaf[left / 8] |= (u8)(1 << (left % 8));
        }
        if (*node & rightMask) {
            u32 right = offset + (index & ~1) + 1;

            isLeaf[right / 8] |= (u8)(1 << (right % 8));
        }
    }
    return TRUE;
}

typedef struct BitReader {
    const u8* src;
    u32 position;
    u32 buffer;
    u32 buffered;
    u32 size;
} BitReader;

static inline void initBitReader(BitReader* reader, const u8* src, u32 size) {
    reader->src = src;
    reader->position = 0;
    reader->buffer = 0;
    reader->buffered = 0;
    reader->size = size;
}

// Returns -1 at the end of the data
static inline s8 readBit(BitReader* reader) {
    s8 bit;

    if (reader->buffered == 0) {
        if (reader->position > reader->size) {
            return -1;
        }
        reader->buffer = reader->src[reader->position++];
        reader->buffered = 8;
    }

    bit = (s8)((reader->buffer >> (reader->buffered - 1)) & 1);
    reader->buffered--;
    return bit;
}

s32 CXSecureUncompressLH(const void* src, u32 srcSize, u8* dest, void* work) {
    u32 destSize;
    u32 written = 0;
    const u8* in;
    u16* offsetTree;
    u16* symbolTree;
    u16* node;
    u16 symbol;
    BitReader reader;

    if ((*(const u8*)src & CX_TYPE_MASK) != CX_TYPE_LH) {
        return CX_ERR_UNSUPPORTED;
    }
    if (srcSize <= 4) {
        return CX_ERR_SRC_SHORTAGE;
    }

    symbolTree = (u16*)work;
    offsetTree = (u16*)work + (1 << SYMBOL_BITS) * 2;
    destSize = swap32(*(u32*)src) >> 8;
    in = (const u8*)src + 4;

    if (destSize == 0) {
        destSize = swap32(*(u32*)in);
        in += 4;
        if (srcSize < 8) {
            return CX_ERR_SRC_SHORTAGE;
        }
    }

    in += CXiHuffImportTree(symbolTree, in, SYMBOL_BITS, srcSize - BYTES_READ(in, src));
    if (in > (const u8*)src + srcSize) {
        return CX_ERR_SRC_SHORTAGE;
    }
    if (!CXiLHVerifyTable(symbolTree, SYMBOL_BITS)) {
        return CX_ERR_ILLEGAL_TABLE;
    }

    in += CXiHuffImportTree(offsetTree, in, LH_OFFSET_BITS, srcSize - BYTES_READ(in, src));
    if (in > (const u8*)src + srcSize) {
        return CX_ERR_SRC_SHORTAGE;
    }
    if (!CXiLHVerifyTable(offsetTree, LH_OFFSET_BITS)) {
        return CX_ERR_ILLEGAL_TABLE;
    }

    initBitReader(&reader, in, srcSize - BYTES_READ(in, src));

    while (written < destSize) {
        node = symbolTree + 1;

        while (TRUE) {
            s8 bit = readBit(&reader);
            u32 child = (((*node & 0x7F) + 1) << 1) + bit;

            if (bit < 0) {
                return CX_ERR_SRC_SHORTAGE;
            }

            if (*node & (0x100 >> bit)) {
                node = (u16*)((u32)node & ~3);
                symbol = node[child];
                break;
            } else {
                node = (u16*)((u32)node & ~3);
                node += child;
            }
        }

        if (symbol < 0x100) {
            dest[written++] = (u8)symbol;
        } else {
            u16 length = (u16)((symbol & 0xFF) + 3);
            u16 offset;
            u16 offsetBits;

            node = offsetTree + 1;

            while (TRUE) {
                s8 bit = readBit(&reader);
                u32 child = (((*node & 7) + 1) << 1) + bit;

                if (bit < 0) {
                    return CX_ERR_SRC_SHORTAGE;
                }

                if (*node & (0x10 >> bit)) {
                    node = (u16*)((u32)node & ~3);
                    offsetBits = node[child];
                    break;
                } else {
                    node = (u16*)((u32)node & ~3);
                    node += child;
                }
            }

            // The tree gives the length of the offset. Its highest bit is always 1, and the others follow.
            offset = 0;
            if (offsetBits != 0) {
                offset = 1;
                while (--offsetBits > 0) {
                    offset <<= 1;
                    offset |= readBit(&reader);
                }
            }

            if (written + length > destSize) {
                return CX_ERR_DEST_OVERRUN;
            }

            offset++;
            while (length--) {
                dest[written] = dest[written - offset];
                written++;
            }
        }
    }

    if (reader.size - reader.position > MAX_PADDING) {
        return CX_ERR_SRC_REMAINDER;
    }
    return CX_ERR_SUCCESS;
}

// Statistics of the range coder, updated after each symbol. `lower` has the sum of the counts before each symbol.
typedef struct RangeModel {
    u32* counts;
    u32* lower;
    u32 total;
    u8 bits;
} RangeModel;

typedef struct RangeState {
    u32 low;
    u32 range;
    u32 code;
} RangeState;

static inline void initRangeModel(RangeModel* model, u8 bits, void* work) {
    u32 size = 1 << bits;
    u32 i;

    model->bits = bits;
    model->counts = (u32*)work;
    model->lower = (u32*)((u32)work + size * sizeof(u32));

    for (i = 0; i < size; i++) {
        model->counts[i] = 1;
        model->lower[i] = i;
    }
    model->total = size;
}

static void countSymbol(RangeModel* model, u16 symbol) {
    u32 i;
    u32 size = 1 << model->bits;

    model->counts[symbol]++;
    model->total++;
    for (i = symbol + 1U; i < size; i++) {
        model->lower[i]++;
    }

    // Halve everything before the total gets too large
    if (model->total >= 0x10000) {
        if (model->counts[0] > 1) {
            model->counts[0] >>= 1;
        }
        model->lower[0] = 0;
        model->total = model->counts[0];

        for (i = 1; i < size; i++) {
            if (model->counts[i] > 1) {
                model->counts[i] >>= 1;
            }
            model->lower[i] = model->lower[i - 1] + model->counts[i - 1];
            model->total += model->counts[i];
        }
    }
}

static __declspec(noinline) u16 findSymbol(RangeModel* model, u32 code, u32 range, u32 low) {
    u32 size = 1 << model->bits;
    u32 value = (code - low) / (range / model->total);
    u32 first = 0;
    u32 last = size - 1;

    while (first < last) {
        u32 middle = (first + last) / 2;

        if (model->lower[middle] > value) {
            last = middle;
        } else {
            first = middle + 1;
        }
    }

    while (model->lower[first] > value) {
        first--;
    }
    return (u16)first;
}

static inline void initRangeState(RangeState* state) {
    state->low = 0;
    state->range = 0x80000000;
    state->code = 0;
}

static inline u16 readSymbol(const u8* src, RangeModel* model, RangeState* state, s32* read) {
    u16 symbol = findSymbol(model, state->code, state->range, state->low);
    s32 count = 0;

    {
        u32 unit = state->range / model->total;

        state->low += model->lower[symbol] * unit;
        state->range = model->counts[symbol] * unit;
    }

    countSymbol(model, symbol);

    while (state->range < 0x1000000) {
        state->code <<= 8;
        state->code += src[count++];
        state->range <<= 8;
        state->low <<= 8;
    }

    *read = count;
    return (u16)symbol;
}

s32 CXSecureUncompressLRC(const void* src, u32 srcSize, u8* dest, void* work) {
    const u8* in = (const u8*)src;
    u32 written = 0;
    u32 destSize;
    RangeModel symbols;
    RangeModel offsets;
    RangeState state;
    s32 read;

    if ((*in & CX_TYPE_MASK) != CX_TYPE_LRC) {
        return CX_ERR_UNSUPPORTED;
    }
    if (srcSize <= 4) {
        return CX_ERR_SRC_SHORTAGE;
    }

    initRangeModel(&symbols, SYMBOL_BITS, work);
    initRangeModel(&offsets, LRC_OFFSET_BITS, (u8*)work + (1 << SYMBOL_BITS) * sizeof(u32) * 2);
    initRangeState(&state);

    destSize = swap32(*(u32*)in) >> 8;
    in += 4;
    if (destSize == 0) {
        destSize = swap32(*(u32*)in);
        in += 4;
        if (srcSize < 8) {
            return CX_ERR_SRC_SHORTAGE;
        }
    }

    if (srcSize - BYTES_READ(in, src) < 4) {
        return CX_ERR_SRC_SHORTAGE;
    }
    state.code = (u32)((in[0] << 24) | (in[1] << 16) | (in[2] << 8) | in[3]);
    in += 4;

    while (written < destSize) {
        u32 symbol = readSymbol(in, &symbols, &state, &read);

        in += read;
        if (symbol < 0x100) {
            dest[written++] = (u8)symbol;
        } else {
            u16 length = (u16)((symbol & 0xFF) + 3);
            u16 offset;

            symbol = readSymbol(in, &offsets, &state, &read);
            in += read;
            offset = (u16)(symbol + 1);

            if (written + length > destSize) {
                return CX_ERR_DEST_OVERRUN;
            }
            if (written < offset) {
                return CX_ERR_DEST_OVERRUN;
            }
            if (BYTES_READ(in, src) > srcSize) {
                return CX_ERR_SRC_SHORTAGE;
            }

            while (length--) {
                dest[written] = dest[written - offset];
                written++;
            }
        }
    }
    return CX_ERR_SUCCESS;
}
