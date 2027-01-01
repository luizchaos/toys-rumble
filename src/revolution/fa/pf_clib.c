#include "revolution/fa_internal.h"

s32 FaToUpper(s32 c) {
    if ('a' <= c && c <= 'z') {
        c -= 'a' - 'A';
    }
    return c;
}

void* FaCopy(void* dst, const void* src, u32 size) {
    u32* toWord = (u32*)dst;
    const u32* fromWord = (const u32*)src;
    s8* to;
    const s8* from;
    if (((u32)toWord & 3) == 0 && ((u32)fromWord & 3) == 0) {
        for (; size > 3; size -= 4) {
            *toWord++ = *fromWord++;
        }
    }
    to = (s8*)toWord;
    from = (const s8*)fromWord;
    while (size-- != 0) {
        *to++ = *from++;
    }
    return dst;
}

void* FaFill(void* dst, s32 value, u32 size) {
    s8* to = (s8*)dst;
    u32* toWord;
    u32 word;
    while (((u32)to & 3) != 0) {
        *to++ = value;
        size--;
    }
    toWord = (u32*)to;
    word = (value | (value << 8)) | ((value << 24) | (value << 16));
    for (; size > 3; size -= 4) {
        *toWord++ = word;
    }
    to = (s8*)toWord;
    while (size-- != 0) {
        *to++ = value;
    }
    return dst;
}

s32 FaCompare(const void* a, const void* b, u32 size) {
    const u32* leftWord = (const u32*)a;
    const u32* rightWord = (const u32*)b;
    const u8* left;
    const u8* right;
    if (((u32)leftWord & 3) == 0 && ((u32)rightWord & 3) == 0) {
        while (size > 3) {
            if (*leftWord != *rightWord) {
                break;
            }
            size -= 4;
            leftWord++;
            rightWord++;
        }
    }
    left = (const u8*)leftWord;
    right = (const u8*)rightWord;
    while (size-- != 0) {
        if (*left != *right) {
            return *left - *right;
        }
        left++;
        right++;
    }
    return 0;
}

u32 FaStrLen(const s8* text) {
    const s8* end;
    for (end = text; *end != 0; end++) {
    }
    return end - text;
}

s8* FaStrCopy(s8* dst, const s8* src) {
    s8* to = dst;
    while ((*to = *src) != 0) {
        src++;
        to++;
    }
    return dst;
}

s32 FaStrCompare(const s8* a, const s8* b) {
    const u8* left = (const u8*)a;
    const u8* right = (const u8*)b;
    while (*left != 0 && *right != 0 && *left == *right) {
        left++;
        right++;
    }
    return *left - *right;
}

s32 FaStrCompareN(const s8* a, const s8* b, u32 length) {
    const u8* left = (const u8*)a;
    const u8* right = (const u8*)b;
    while (length-- != 0) {
        if (*left == 0 || *right == 0 || *left != *right) {
            return *left - *right;
        }
        left++;
        right++;
    }
    return 0;
}

u32 FaWideLen(const u16* text) {
    const u16* end;
    for (end = text; *end != 0; end++) {
    }
    return ((const s8*)end - (const s8*)text) >> 1;
}

u16* FaWideCopy(u16* dst, const u16* src) {
    u16* to = dst;
    while ((*to = *src) != 0) {
        src++;
        to++;
    }
    return dst;
}

s32 FaWideCompare(const u16* a, const u16* b) {
    while (*a != 0 && *b != 0 && *a == *b) {
        a++;
        b++;
    }
    return *a - *b;
}

s32 FaWideCompareN(const u16* a, const u16* b, u32 length) {
    while (length-- != 0) {
        if (*a == 0 || *b == 0 || *a != *b) {
            return *a - *b;
        }
        a++;
        b++;
    }
    return 0;
}
