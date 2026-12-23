#ifndef WCHAR_H
#define WCHAR_H

#include "string.h"

#ifdef __cplusplus
extern "C" {
#else
typedef unsigned short wchar_t;
#endif

size_t wcslen(const wchar_t* str);
int wcscmp(const wchar_t* lhs, const wchar_t* rhs);
wchar_t* wcsncpy(wchar_t* dst, const wchar_t* src, size_t n);

#ifdef __cplusplus
}
#endif

#endif
