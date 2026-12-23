#ifndef REVOLUTION_CX_CXINTERNAL_H
#define REVOLUTION_CX_CXINTERNAL_H

#include "revolution/cx.h"

#ifdef __cplusplus
extern "C" {
#endif

BOOL CXiVerifyHuffmanTable_(const void* table, u8 bits);

// The data comes from tools for a little-endian machine

static inline u32 swap32(u32 x) {
    return ((x & 0xFF000000) >> 24) | ((x & 0x00FF0000) >> 8) | ((x & 0x0000FF00) << 8) | ((x & 0x000000FF) << 24);
}

static inline u16 swap16(u16 x) {
    return (u16)(((x & 0xFF00) >> 8) | ((x & 0x00FF) << 8));
}

#ifdef __cplusplus
}
#endif

#endif
