#ifndef WCTYPE_H
#define WCTYPE_H

#include "ctype.h"
#include "stddef.h"
#ifndef __cplusplus
#include "wchar.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

inline int iswalpha(wchar_t c) {
    return c >= 0x100 ? 0 : (int)(_current_locale.ctype->wideClassMap[c] & CTYPE_ALPHA);
}

inline int iswspace(wchar_t c) {
    return c >= 0x100 ? 0 : (int)(_current_locale.ctype->wideClassMap[c] & CTYPE_SPACE);
}

inline int iswupper(wchar_t c) {
    return c >= 0x100 ? 0 : (int)(_current_locale.ctype->wideClassMap[c] & CTYPE_UPPER);
}

inline int iswdigit(wchar_t c) {
    return c >= 0x100 ? 0 : (int)(_current_locale.ctype->wideClassMap[c] & CTYPE_DIGIT);
}

inline int iswxdigit(wchar_t c) {
    return c >= 0x100 ? 0 : (int)(_current_locale.ctype->wideClassMap[c] & CTYPE_HEX_DIGIT);
}

#ifdef MSL_INTERNAL
inline wchar_t towupper(wchar_t c) {
    return c >= 0x100 ? c : _current_locale.ctype->wideUpperMap[c];
}
#else
wchar_t towupper(wchar_t c);
#endif

inline wchar_t towlower(wchar_t c) {
    return c >= 0x100 ? c : _current_locale.ctype->wideLowerMap[c];
}

#ifdef __cplusplus
}
#endif

#endif
