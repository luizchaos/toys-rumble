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

static inline void OSu8tof32(register u8* in, volatile register f32* out) {
    register f32 result;
    asm { psq_l result, 0(in), 1, 2 }
    *out = result;
}

static inline void OSu16tof32(register u16* in, volatile register f32* out) {
    register f32 result;
    asm { psq_l result, 0(in), 1, 3 }
    *out = result;
}

// To an integer, with the nearest limit for the numbers out of its range
static inline void OSf32tou8(register f32* in, volatile register u8* out) {
    f32 memory;
    register f32* buffer = &memory;
    register f32 value = *in;
    register u8 result;
    asm {
        psq_st value, 0(buffer), 1, 2
        lbz result, 0(buffer)
    }
    *out = result;
}

static inline void OSf32tou16(register f32* in, volatile register u16* out) {
    f32 memory;
    register f32* buffer = &memory;
    register f32 value = *in;
    register u16 result;
    asm {
        psq_st value, 0(buffer), 1, 3
        lhz result, 0(buffer)
    }
    *out = result;
}

static inline void OSf32tos16(register f32* in, volatile register s16* out) {
    f32 memory;
    register f32* buffer = &memory;
    register f32 value = *in;
    register s16 result;
    asm {
        psq_st value, 0(buffer), 1, 5
        lha result, 0(buffer)
    }
    *out = result;
}

#ifdef __cplusplus
}
#endif

#endif
