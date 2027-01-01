#include "mem_funcs.h"

// The same pointers, seen as bytes or as words
#define SRC_BYTES ((unsigned char*)src)
#define DST_BYTES ((unsigned char*)dst)
#define SRC_WORDS ((unsigned long*)src)
#define DST_WORDS ((unsigned long*)dst)

void __copy_longs_aligned(void* dst, const void* src, size_t n) {
    unsigned long i;

    i = (-(unsigned long)dst) & 3;
    SRC_BYTES = ((unsigned char*)src) - 1;
    DST_BYTES = ((unsigned char*)dst) - 1;
    if (i) {
        n -= i;
        do {
            *++DST_BYTES = *++SRC_BYTES;
        } while (--i);
    }

    SRC_WORDS = ((unsigned long*)(SRC_BYTES + 1)) - 1;
    DST_WORDS = ((unsigned long*)(DST_BYTES + 1)) - 1;
    i = n >> 5;
    if (i) {
        do {
            DST_WORDS[1] = SRC_WORDS[1];
            DST_WORDS[2] = SRC_WORDS[2];
            DST_WORDS[3] = SRC_WORDS[3];
            DST_WORDS[4] = SRC_WORDS[4];
            DST_WORDS[5] = SRC_WORDS[5];
            DST_WORDS[6] = SRC_WORDS[6];
            DST_WORDS[7] = SRC_WORDS[7];
            *(DST_WORDS += 8) = *(SRC_WORDS += 8);
        } while (--i);
    }
    i = (n & 31) >> 2;
    if (i) {
        do {
            *++DST_WORDS = *++SRC_WORDS;
        } while (--i);
    }

    SRC_BYTES = ((unsigned char*)(SRC_WORDS + 1)) - 1;
    DST_BYTES = ((unsigned char*)(DST_WORDS + 1)) - 1;
    n &= 3;
    if (n) {
        do {
            *++DST_BYTES = *++SRC_BYTES;
        } while (--n);
    }
}

void __copy_longs_rev_aligned(void* dst, const void* src, size_t n) {
    unsigned char* to = (unsigned char*)dst + n;
    const unsigned char* from = (const unsigned char*)src + n;
    unsigned long* toWords;
    const unsigned long* fromWords;
    unsigned long i;

    i = (unsigned long)to & 3;
    if (i) {
        n -= i;
        do {
            *--to = *--from;
        } while (--i);
    }

    fromWords = (const unsigned long*)from;
    toWords = (unsigned long*)to;
    i = n >> 5;
    if (i) {
        do {
            toWords[-1] = fromWords[-1];
            toWords[-2] = fromWords[-2];
            toWords[-3] = fromWords[-3];
            toWords[-4] = fromWords[-4];
            toWords[-5] = fromWords[-5];
            toWords[-6] = fromWords[-6];
            toWords[-7] = fromWords[-7];
            *(toWords -= 8) = *(fromWords -= 8);
        } while (--i);
    }
    i = (n & 31) >> 2;
    if (i) {
        do {
            *--toWords = *--fromWords;
        } while (--i);
    }

    from = (const unsigned char*)fromWords;
    to = (unsigned char*)toWords;
    n &= 3;
    if (n) {
        do {
            *--to = *--from;
        } while (--n);
    }
}

void __copy_longs_unaligned(void* dst, const void* src, size_t n) {
    unsigned long i, a, b;
    unsigned int offset, leftShift, rightShift;

    i = (-(unsigned long)dst) & 3;
    SRC_BYTES = ((unsigned char*)src) - 1;
    DST_BYTES = ((unsigned char*)dst) - 1;
    if (i) {
        n -= i;
        do {
            *++DST_BYTES = *++SRC_BYTES;
        } while (--i);
    }

    offset = ((unsigned int)(SRC_BYTES + 1)) & 3;
    leftShift = offset << 3;
    rightShift = 32 - leftShift;
    SRC_BYTES -= offset;
    SRC_WORDS = ((unsigned long*)(SRC_BYTES + 1)) - 1;
    DST_WORDS = ((unsigned long*)(DST_BYTES + 1)) - 1;
    i = n >> 3;
    a = *++SRC_WORDS;
    do {
        b = *++SRC_WORDS;
        *++DST_WORDS = (a << leftShift) | (b >> rightShift);
        a = *++SRC_WORDS;
        *++DST_WORDS = (b << leftShift) | (a >> rightShift);
    } while (--i);
    if (n & 4) {
        b = *++SRC_WORDS;
        *++DST_WORDS = (a << leftShift) | (b >> rightShift);
    }

    SRC_BYTES = ((unsigned char*)(SRC_WORDS + 1)) - 1;
    DST_BYTES = ((unsigned char*)(DST_WORDS + 1)) - 1;
    n &= 3;
    if (n) {
        SRC_BYTES -= 4 - offset;
        do {
            *++DST_BYTES = *++SRC_BYTES;
        } while (--n);
    }
}

void __copy_longs_rev_unaligned(void* dst, const void* src, size_t n) {
    unsigned long i, a, b;
    unsigned int offset, leftShift, rightShift;

    SRC_BYTES = ((unsigned char*)src) + n;
    DST_BYTES = ((unsigned char*)dst) + n;
    i = ((unsigned long)DST_BYTES) & 3;
    if (i) {
        n -= i;
        do {
            *--DST_BYTES = *--SRC_BYTES;
        } while (--i);
    }

    offset = ((unsigned int)SRC_BYTES) & 3;
    leftShift = offset << 3;
    rightShift = 32 - leftShift;
    SRC_BYTES = SRC_BYTES + (4 - offset);
    i = n >> 3;
    a = *--SRC_WORDS;
    do {
        b = *--SRC_WORDS;
        *--DST_WORDS = (b << leftShift) | (a >> rightShift);
        a = *--SRC_WORDS;
        *--DST_WORDS = (a << leftShift) | (b >> rightShift);
    } while (--i);
    if (n & 4) {
        b = *--SRC_WORDS;
        *--DST_WORDS = (b << leftShift) | (a >> rightShift);
    }

    n &= 3;
    if (n) {
        SRC_BYTES = ((unsigned char*)SRC_WORDS) + offset;
        do {
            *--DST_BYTES = *--SRC_BYTES;
        } while (--n);
    }
}
