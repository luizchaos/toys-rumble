#ifndef REVOLUTION_OS_OSFASTCAST_H
#define REVOLUTION_OS_OSFASTCAST_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// The graphics quantization registers convert between integers and floats in the paired-single loads and stores

#define OS_GQR_TYPE_U8 4
#define OS_GQR_TYPE_U16 5
#define OS_GQR_TYPE_S8 6
#define OS_GQR_TYPE_S16 7

// GQR2 to GQR5: one register for each integer type, without a scale
static inline void OSInitFastCast(void) {
    asm {
        li r3, OS_GQR_TYPE_U8
        oris r3, r3, OS_GQR_TYPE_U8
        mtspr GQR2, r3
        li r3, OS_GQR_TYPE_U16
        oris r3, r3, OS_GQR_TYPE_U16
        mtspr GQR3, r3
        li r3, OS_GQR_TYPE_S8
        oris r3, r3, OS_GQR_TYPE_S8
        mtspr GQR4, r3
        li r3, OS_GQR_TYPE_S16
        oris r3, r3, OS_GQR_TYPE_S16
        mtspr GQR5, r3
    }
}

static inline void OSSetGQR6(register u32 type, register u32 scale) {
    register u32 value = ((scale << 8 | type) << 16) | (scale << 8 | type);
    asm { mtspr GQR6, value }
}

static inline void OSSetGQR7(register u32 type, register u32 scale) {
    register u32 value = ((scale << 8 | type) << 16) | (scale << 8 | type);
    asm { mtspr GQR7, value }
}

#ifdef __cplusplus
}
#endif

#endif
