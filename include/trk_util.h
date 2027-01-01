#ifndef TRK_UTIL_H
#define TRK_UTIL_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

// What MetroTRK uses to talk with the hardware

typedef struct TRKRing {
    u8* read;
    u8* write;
    u8* start;
    u32 capacity;
    s32 usedSize;
    u32 freeSize;
    unsigned int lock;
} TRKRing;

// These give -1 when there is not enough data or space
int TRKRingRead(TRKRing* ring, u8* data, u32 size);
int TRKRingWrite(TRKRing* ring, u8* data, u32 size);
void TRKRingInit(TRKRing* ring, u8* memory, s32 capacity);
u32 TRKRingGetSize(TRKRing* ring);

void TRKInitLock(unsigned int* lock);
void TRKLock(unsigned int* lock);
void TRKUnlock(unsigned int* lock);

struct OSContext;
typedef void (*TRKInterruptCallback)(s16 type, struct OSContext* context);

int gdev_cc_initialize(void* input, TRKInterruptCallback callback);
int gdev_cc_shutdown(void);
int gdev_cc_open(void);
int gdev_cc_close(void);
int gdev_cc_read(u8* data, int size);
int gdev_cc_write(const u8* data, int size);
int gdev_cc_pre_continue(void);
int gdev_cc_post_stop(void);
int gdev_cc_peek(void);
int gdev_cc_initinterrupts(void);

#ifdef __cplusplus
}
#endif

#endif
