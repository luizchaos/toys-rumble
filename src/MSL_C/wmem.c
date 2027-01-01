#include <wchar.h>

wchar_t* wmemcpy(wchar_t* to, const wchar_t* from, size_t count) {
    return (wchar_t*)memcpy(to, from, count * sizeof(wchar_t));
}

wchar_t* wmemmove(wchar_t* to, const wchar_t* from, size_t count) {
    return (wchar_t*)memmove(to, from, count * sizeof(wchar_t));
}

wchar_t* wmemset(wchar_t* to, wchar_t value, size_t count) {
    wchar_t* start = to;
    while (count--) {
        *to++ = value;
    }
    return start;
}

wchar_t* wmemchr(const wchar_t* data, wchar_t c, size_t count) {
    while (count != 0) {
        if (*data == c) {
            return (wchar_t*)data;
        }
        data++;
        count--;
    }
    return NULL;
}

int wmemcmp(const wchar_t* lhs, const wchar_t* rhs, size_t count) {
    int difference = 0;
    while (count--) {
        difference = *lhs - *rhs;
        if (difference != 0) {
            break;
        }
        lhs++;
        rhs++;
    }
    return difference;
}
