#ifndef REVOLUTION_VI_H
#define REVOLUTION_VI_H

#include "revolution/gx.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VI_NTSC 0
#define VI_PAL 1
#define VI_MPAL 2
#define VI_DEBUG 3
#define VI_DEBUG_PAL 4
#define VI_EURGB60 5
#define VI_GCA 6
#define VI_EXTRA 7
#define VI_HD720 8

#define VI_INTERLACE 0
#define VI_NON_INTERLACE 1
#define VI_PROGRESSIVE 2
#define VI_3D 3

#define VI_TVMODE(format, scan) (((format) << 2) + (scan))

#define VI_XFBMODE_SF 0
#define VI_XFBMODE_DF 1

typedef enum VITimeToDIM {
    VI_DIM_5_MINUTES,
    VI_DIM_10_MINUTES,
    VI_DIM_15_MINUTES,
} VITimeToDIM;

typedef void (*VIRetraceCallback)(u32 retraceCount);
typedef void (*VIPositionCallback)(s16 x, s16 y);

void VIInit(void);
void VIFlush(void);
void VIWaitForRetrace(void);
void VIConfigure(const GXRenderModeObj* mode);
void VIConfigurePan(u16 x, u16 y, u16 width, u16 height);
void VISetNextFrameBuffer(void* buffer);
void VISetBlack(BOOL black);
u32 VIGetRetraceCount(void);
u32 VIGetCurrentLine(void);
u32 VIGetTvFormat(void);
u32 VIGetScanMode(void);
u32 VIGetDTVStatus(void);
VIRetraceCallback VISetPreRetraceCallback(VIRetraceCallback callback);
VIRetraceCallback VISetPostRetraceCallback(VIRetraceCallback callback);
BOOL VIEnableDimming(BOOL enable);
BOOL VIEnableDVDStopMotor(BOOL enable);
VITimeToDIM VISetTimeToDimming(VITimeToDIM time);
BOOL VIResetDimmingCount(void);

void __VIInit(u32 mode);
void __VIDisplayPositionToXY(u32 hct, u32 vct, s16* x, s16* y);
void __VIGetCurrentPosition(s16* x, s16* y);
BOOL __VIResetRFIdle(void);
BOOL __VIResetSIIdle(void);
BOOL __VIResetDev0Idle(void);

#ifdef __cplusplus
}
#endif

#endif
