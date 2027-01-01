#ifndef CTYPE_H
#define CTYPE_H

#include "locale.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CTYPE_ALPHA 0x0001
#define CTYPE_SPACE 0x0100
#define CTYPE_ALPHANUMERIC 0x0009
#define CTYPE_DIGIT 0x0008
#define CTYPE_UPPER 0x0200
#define CTYPE_HEX_DIGIT 0x0400

inline int isalnum(int c) {
    return (c < 0 || c >= 0x100) ? 0 : (int)(_current_locale.ctype->classMap[c] & CTYPE_ALPHANUMERIC);
}

inline int isdigit(int c) {
    return (c < 0 || c >= 0x100) ? 0 : (int)(_current_locale.ctype->classMap[c] & CTYPE_DIGIT);
}

inline int isalpha(int c) {
    return (c < 0 || c >= 0x100) ? 0 : (int)(_current_locale.ctype->classMap[c] & CTYPE_ALPHA);
}

inline int isspace(int c) {
    return (c < 0 || c >= 0x100) ? 0 : (int)(_current_locale.ctype->classMap[c] & CTYPE_SPACE);
}

inline int isupper(int c) {
    return (c < 0 || c >= 0x100) ? 0 : (int)(_current_locale.ctype->classMap[c] & CTYPE_UPPER);
}

inline int isxdigit(int c) {
    return (c < 0 || c >= 0x100) ? 0 : (int)(_current_locale.ctype->classMap[c] & CTYPE_HEX_DIGIT);
}

#ifdef MSL_INTERNAL
inline int toupper(int c) {
    return (c < 0 || c >= 0x100) ? c : (int)_current_locale.ctype->upperMap[c];
}
#else
int toupper(int c);
#endif

inline int tolower(int c) {
    return (c < 0 || c >= 0x100) ? c : (int)_current_locale.ctype->lowerMap[c];
}

#ifdef __cplusplus
}
#endif

#endif
