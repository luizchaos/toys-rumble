#include <string.h>
#include "mem_funcs.h"

void* memmove(void* dst, const void* src, size_t n) {
    const unsigned char* from;
    unsigned char* to;
    int isReverse = (unsigned long)dst > (unsigned long)src;
    if (n >= 32) {
        if (((int)dst ^ (int)src) & 3) {
            if (!isReverse) {
                __copy_longs_unaligned(dst, src, n);
            } else {
                __copy_longs_rev_unaligned(dst, src, n);
            }
        } else {
            if (!isReverse) {
                __copy_longs_aligned(dst, src, n);
            } else {
                __copy_longs_rev_aligned(dst, src, n);
            }
        }
        return dst;
    }

    if (!isReverse) {
        from = (const unsigned char*)src - 1;
        to = (unsigned char*)dst - 1;
        n++;
        while (--n) {
            *++to = *++from;
        }
    } else {
        from = (const unsigned char*)src + n;
        to = (unsigned char*)dst + n;
        n++;
        while (--n) {
            *--to = *--from;
        }
    }
    return dst;
}

void* memchr(const void* data, int c, size_t n) {
    unsigned char value = (unsigned char)c;
    const unsigned char* next = (const unsigned char*)data - 1;
    n++;
    while (--n) {
        if (*++next == value) {
            return (void*)next;
        }
    }
    return NULL;
}

void* __memrchr(const void* data, int c, size_t n) {
    const unsigned char* next = (const unsigned char*)data + n;
    unsigned char value = (unsigned char)c;
    n++;
    while (--n) {
        if (*--next == value) {
            return (void*)next;
        }
    }
    return NULL;
}

int memcmp(const void* lhs, const void* rhs, size_t n) {
    const unsigned char* a = (const unsigned char*)lhs - 1;
    const unsigned char* b = (const unsigned char*)rhs - 1;
    n++;
    while (--n) {
        if (*++a != *++b) {
            return (*a < *b) ? -1 : 1;
        }
    }
    return 0;
}
