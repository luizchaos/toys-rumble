#include <locale.h>
#include <string.h>
#include <wchar.h>

int mbtowc(wchar_t* dst, const char* src, size_t n) {
    return _current_locale.ctype->decodeChar(dst, src, n);
}

int __mbtowc_noconv(wchar_t* dst, const char* src, size_t n) {
    if (!src) {
        return 0;
    }
    if (!n) {
        return -1;
    }
    if (dst) {
        *dst = (unsigned char)*src;
    }
    if (!*src) {
        return 0;
    }
    return 1;
}

int __wctomb_noconv(char* dst, wchar_t c) {
    if (!dst) {
        return 0;
    }
    *dst = (char)c;
    return 1;
}

size_t mbstowcs(wchar_t* dst, const char* src, size_t n) {
    int count;
    int size;
    size_t left = strlen(src);
    if (dst) {
        for (count = 0; count < n; count++) {
            if (*src) {
                size = _current_locale.ctype->decodeChar(dst++, src, left);
                if (size > 0) {
                    src += size;
                    left -= size;
                } else {
                    return -1;
                }
            } else {
                *dst = 0;
                break;
            }
        }
    } else {
        count = 0;
    }
    return count;
}

size_t wcstombs(char* dst, const wchar_t* src, size_t n) {
    int size;
    int written = 0;
    char encoded[8];
    if (!dst || !src) {
        return 0;
    } else {
        const wchar_t* next = src;
        while (written <= n) {
            if (!*next) {
                dst[written] = 0;
                break;
            } else {
                size = _current_locale.ctype->encodeChar(encoded, *next++);
                if (written + size > n) {
                    break;
                }
                strncpy(dst + written, encoded, size);
                written += size;
            }
        }
    }
    return written;
}
