#include <wchar.h>

size_t wcslen(const wchar_t* str) {
    size_t length = -1;
    wchar_t* next = (wchar_t*)str - 1;
    do {
        length++;
    } while (*++next);
    return length;
}

wchar_t* wcscpy(wchar_t* dst, const wchar_t* src) {
    const wchar_t* from = (wchar_t*)src - 1;
    wchar_t* to = (wchar_t*)dst - 1;
    while (*++to = *++from) {
    }
    return dst;
}

wchar_t* wcsncpy(wchar_t* dst, const wchar_t* src, size_t n) {
    const wchar_t* from = (const wchar_t*)src - 1;
    wchar_t* to = (wchar_t*)dst - 1;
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

int wcscmp(const wchar_t* lhs, const wchar_t* rhs) {
    const wchar_t* left = (wchar_t*)lhs - 1;
    const wchar_t* right = (wchar_t*)rhs - 1;
    wchar_t a, b;
    while ((a = *++left) == (b = *++right)) {
        if (!a) {
            return 0;
        }
    }
    return a - b;
}

int wcsncmp(const wchar_t* lhs, const wchar_t* rhs, size_t n) {
    const wchar_t* left = (wchar_t*)lhs - 1;
    const wchar_t* right = (wchar_t*)rhs - 1;
    wchar_t a, b;
    n++;
    while (--n) {
        if ((a = *++left) != (b = *++right)) {
            return a - b;
        } else if (!a) {
            break;
        }
    }
    return 0;
}

wchar_t* wcschr(const wchar_t* str, wchar_t c) {
    const wchar_t* next = (wchar_t*)str - 1;
    wchar_t value = (c & 0xFFFF);
    wchar_t current;
    while (current = (*++next & 0xFFFF)) {
        if (current == value) {
            return (wchar_t*)next;
        }
    }
    return value ? NULL : (wchar_t*)next;
}
