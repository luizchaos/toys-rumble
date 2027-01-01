#include <string.h>

// A word has a byte 0 when ((word + LOW_MASK) & ~word & HIGH_BITS) is not 0
#define HIGH_BITS 0x80808080
#define LOW_MASK 0xFEFEFEFF

char* strcpy(char* dst, const char* src) {
    register unsigned char* to = (unsigned char*)dst;
    register unsigned char* from = (unsigned char*)src;
    register unsigned long word;
    register unsigned long test;
    register unsigned long align;
    register unsigned long highBits = HIGH_BITS;
    register unsigned long lowMask = LOW_MASK;

    if ((align = ((int)from & 3)) != ((int)to & 3)) {
        goto copyBytes;
    }
    if (align) {
        if ((*to = *from) == 0) {
            return dst;
        }
        for (align = 3 - align; align; align--) {
            if ((*(++to) = *(++from)) == 0) {
                return dst;
            }
        }
        ++to;
        ++from;
    }

    word = *((unsigned long*)from);
    test = word + lowMask;
    test &= ~word;
    test &= highBits;
    if (test) {
        goto copyBytes;
    }
    to -= 4;
    do {
        to += 4;
        *(unsigned long*)to = word;
        from += 4;
        word = *(unsigned long*)from;
        test = word + lowMask;
        test &= ~word;
        test &= highBits;
    } while (!test);
    to += 4;

copyBytes:
    if ((*to = *from) == 0) {
        return dst;
    }
    do {
        *(++to) = *(++from);
    } while (*to);
    return dst;
}

char* strncpy(char* dst, const char* src, size_t n) {
    const unsigned char* from = (const unsigned char*)src - 1;
    unsigned char* to = (unsigned char*)dst - 1;
    n++;
    while (--n) {
        if (!(*++to = *++from)) {
            while (--n) {
                *++to = 0;
            }
            break;
        }
    }
    return dst;
}

char* strcat(char* dst, const char* src) {
    const unsigned char* from = (const unsigned char*)src - 1;
    unsigned char* to = (unsigned char*)dst - 1;
    while (*++to) {
    }
    to--;
    while (*++to = *++from) {
    }
    return dst;
}

char* strncat(char* dst, const char* src, size_t n) {
    const unsigned char* from = (const unsigned char*)src - 1;
    unsigned char* to = (unsigned char*)dst - 1;
    while (*++to) {
    }
    to--;
    n++;
    while (--n) {
        if (!(*++to = *++from)) {
            to--;
            break;
        }
    }
    *++to = 0;
    return dst;
}

int strcmp(const char* lhs, const char* rhs) {
    register unsigned char* left = (unsigned char*)lhs;
    register unsigned char* right = (unsigned char*)rhs;
    register unsigned long leftWord;
    register unsigned long rightWord;
    register unsigned long test;
    register unsigned long align;
    register unsigned long a;
    register unsigned long b;
    register unsigned long highBits = HIGH_BITS;
    register unsigned long lowMask = LOW_MASK;

    a = *left;
    b = *right;
    if (a - b) {
        return a - b;
    }
    if ((align = ((int)left & 3)) != ((int)right & 3)) {
        goto compareBytes;
    }
    if (align) {
        if (a == 0) {
            return 0;
        }
        for (align = 3 - align; align; align--) {
            a = *(++left);
            b = *(++right);
            if (a - b) {
                return a - b;
            }
            if (!a) {
                return 0;
            }
        }
        left++;
        right++;
    }

    leftWord = *(unsigned long*)left;
    rightWord = *(unsigned long*)right;
    test = leftWord + lowMask;
    test &= ~leftWord;
    if (test & highBits) {
        goto compareFirst;
    }
    while (leftWord == rightWord) {
        left += 4;
        right += 4;
        leftWord = *(unsigned long*)left;
        rightWord = *(unsigned long*)right;
        if ((leftWord + lowMask) & highBits) {
            goto compareFirst;
        }
    }

compareFirst:
    a = *left;
    b = *right;
    if (a - b) {
        return a - b;
    }

compareBytes:
    if (!a) {
        return 0;
    }
    do {
        a = *(++left);
        b = *(++right);
        if (a - b) {
            return a - b;
        }
    } while (a);
    return 0;
}

int strncmp(const char* lhs, const char* rhs, size_t n) {
    const unsigned char* left = (const unsigned char*)lhs - 1;
    const unsigned char* right = (const unsigned char*)rhs - 1;
    unsigned long a;
    unsigned long b;
    n++;
    while (--n) {
        a = *++left;
        b = *++right;
        if (a != b) {
            return a - b;
        }
        if (!a) {
            break;
        }
    }
    return 0;
}

char* strchr(const char* str, int c) {
    const unsigned char* next = (const unsigned char*)str - 1;
    unsigned long value = (c & 0xFF);
    unsigned long current;
    while ((current = *++next) != 0) {
        if (current == value) {
            return (char*)next;
        }
    }
    return value ? NULL : (char*)next;
}

char* strstr(const char* str, const char* part) {
    unsigned char* start;
    unsigned char* partStart;
    unsigned long a;
    unsigned long b;
    unsigned long first;
    unsigned char* next;
    unsigned char* partNext;

    start = (unsigned char*)str - 1;
    partStart = (unsigned char*)part;
    if (part == NULL) {
        return (char*)str;
    }
    first = *partStart;
    if (first == 0) {
        return (char*)str;
    }
    while ((a = *++start) != 0) {
        if (a == first) {
            next = start - 1;
            partNext = partStart - 1;
            while ((a = *++next) == (b = *++partNext) && a) {
            }
            if (!b) {
                return (char*)start;
            }
        }
    }
    return NULL;
}
