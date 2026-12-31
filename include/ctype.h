#ifndef CTYPE_H
#define CTYPE_H

#include "locale.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CTYPE_ALPHANUMERIC 0x0009
#define CTYPE_DIGIT 0x0008
#define CTYPE_HEX_DIGIT 0x0400

inline int isalnum(int c) {
    return (c < 0 || c > 0xFF) ? 0 : (int)(_current_locale.ctype->classMap[c] & CTYPE_ALPHANUMERIC);
}

inline int isdigit(int c) {
    return (c < 0 || c > 0xFF) ? 0 : (int)(_current_locale.ctype->classMap[c] & CTYPE_DIGIT);
}

inline int isxdigit(int c) {
    return (c < 0 || c > 0xFF) ? 0 : (int)(_current_locale.ctype->classMap[c] & CTYPE_HEX_DIGIT);
}

int toupper(int c);

inline int tolower(int c) {
    return (c < 0 || c > 0xFF) ? c : (int)_current_locale.ctype->lowerMap[c];
}

#ifdef __cplusplus
}
#endif

#endif
