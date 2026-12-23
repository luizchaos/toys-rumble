#ifndef CTYPE_H
#define CTYPE_H

#include "locale.h"

#ifdef __cplusplus
extern "C" {
#endif

inline int tolower(int c) {
    return (c < 0 || c > 0xFF) ? c : (int)_current_locale.ctype->lowerMap[c];
}

#ifdef __cplusplus
}
#endif

#endif
