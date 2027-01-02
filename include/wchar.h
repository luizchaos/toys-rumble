#ifndef WCHAR_H
#define WCHAR_H

#include "stdarg.h"
#include "string.h"

#ifdef __cplusplus
extern "C" {
#else
typedef unsigned short wchar_t;
#endif

size_t wcslen(const wchar_t* str) __attribute__((nothrow));
wchar_t* wmemcpy(wchar_t* to, const wchar_t* from, size_t count) __attribute__((nothrow));
wchar_t* wmemmove(wchar_t* to, const wchar_t* from, size_t count) __attribute__((nothrow));
int wmemcmp(const wchar_t* lhs, const wchar_t* rhs, size_t count) __attribute__((nothrow));
wchar_t* wmemchr(const wchar_t* data, wchar_t c, size_t count) __attribute__((nothrow));
wchar_t* wmemset(wchar_t* to, wchar_t value, size_t count) __attribute__((nothrow));
wchar_t* wcscpy(wchar_t* dst, const wchar_t* src);
int wcsncmp(const wchar_t* lhs, const wchar_t* rhs, size_t n);
int wcscmp(const wchar_t* lhs, const wchar_t* rhs);
int swprintf(wchar_t* str, size_t size, const wchar_t* format, ...);
int wtoi(const wchar_t* str);
wchar_t* wcschr(const wchar_t* str, wchar_t c);
float wcstof(const wchar_t* str, wchar_t** end);
long wcstol(const wchar_t* str, wchar_t** end, int base);
int vswprintf(wchar_t* str, size_t size, const wchar_t* format, va_list args);
int __count_wprintf(const wchar_t* format, va_list args);
wchar_t* wcsncpy(wchar_t* dst, const wchar_t* src, size_t n) __attribute__((nothrow));

#ifdef __cplusplus
}
#endif

#endif
