#ifndef REVOLUTION_GX_GXINTERNAL_H
#define REVOLUTION_GX_GXINTERNAL_H

#include "revolution/gx.h"
#include "revolution/gx/GXRegs.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GX_PHYSICAL(ptr) ((u32)(ptr) & 0x3FFFFFFF)

// Offset the rasterizer adds to every screen coordinate
#define GX_SCREEN_OFFSET 342.0f

#define GX_DIRTY_TEX_SCALE 0x00000001
#define GX_DIRTY_IND_MASK 0x00000002
#define GX_DIRTY_GEN_MODE 0x00000004
#define GX_DIRTY_VTX_DESC 0x00000008
#define GX_DIRTY_VTX_FMT 0x00000010
#define GX_DIRTY_BP_ALL 0x000000FF
#define GX_DIRTY_AMB_COLOR0 0x00000100
#define GX_DIRTY_AMB_COLOR1 0x00000200
#define GX_DIRTY_MAT_COLOR0 0x00000400
#define GX_DIRTY_MAT_COLOR1 0x00000800
#define GX_DIRTY_COLORS 0x00000F00
#define GX_DIRTY_CHAN_CTRL0 0x00001000
#define GX_DIRTY_CHAN_CTRL1 0x00002000
#define GX_DIRTY_CHAN_CTRL2 0x00004000
#define GX_DIRTY_CHAN_CTRL3 0x00008000
#define GX_DIRTY_CHAN_CTRLS 0x0000F000
#define GX_DIRTY_TEX_GEN0 0x00010000
#define GX_DIRTY_TEX_GENS 0x00FF0000
#define GX_DIRTY_NUM_CHANS 0x01000000
#define GX_DIRTY_NUM_TEX_GENS 0x02000000
#define GX_DIRTY_MATRIX_INDEX 0x04000000
#define GX_DIRTY_PROJECTION 0x08000000
#define GX_DIRTY_VIEWPORT 0x10000000

// Shadow copy of the hardware registers, which cannot be read back
typedef struct GXData {
    // Both zero: the vertices of a flush have to be sent before the next primitive
    u16 noFlush;
    u16 lastWasXF;
    u16 flushVertexCount;
    u16 vertexSize;
    u32 cpControl;
    u32 cpStatus;
    u32 cpClear;
    u32 vtxDescLo;
    u32 vtxDescHi;
    u32 vtxFmtA[8];
    u32 vtxFmtB[8];
    u32 vtxFmtC[8];
    u32 linePoint;
    u32 matrixIndexA;
    u32 matrixIndexB;
    u32 arrayBase[4];
    u32 arrayStride[4];
    u32 ambColor[2];
    u32 matColor[2];
    u32 chanCtrl[4];
    u32 texGen[8];
    u32 postTexGen[8];
    u32 coordScaleS[8];
    u32 coordScaleT[8];
    u32 scissorTL;
    u32 scissorBR;
    u32 tevOrder[8];
    u32 indOrder;
    u32 indMask;
    u32 indScale01;
    u32 indScale23;
    u32 tevColor[16];
    u32 tevAlpha[16];
    u32 tevKSel[8];
    u32 blend;
    u32 dstAlpha;
    u32 zmode;
    u32 pixelCtrl;
    u32 dispCopySrc;
    u32 dispCopySize;
    u32 dispCopyStride;
    u32 dispCopyCmd;
    u32 texCopySrc;
    u32 texCopySize;
    u32 texCopyStride;
    u32 texCopyCmd;
    GXBool texCopyDepth;
    u32 genMode;
    GXTexRegion texRegions0[8];
    GXTexRegion texRegions1[8];
    GXTexRegion texRegions2[8];
    GXTlutRegion tlutRegions[20];
    GXTexRegionCallback texRegionCallback;
    GXTlutRegionCallback tlutRegionCallback;
    GXAttrType normalType;
    GXBool hasNormal;
    GXBool hasBinormal;
    u32 projType;
    f32 projMtx[6];
    f32 vpLeft;
    f32 vpTop;
    f32 vpWidth;
    f32 vpHeight;
    f32 vpNearZ;
    f32 vpFarZ;
    f32 zOffset;
    f32 zScale;
    u32 texImage0[8];
    u32 texMode0[8];
    u32 texMap[16];
    u32 manualCoordScale;
    u32 tevCoordEnable;
    GXPerf0 perf0;
    GXPerf1 perf1;
    u32 stallMetric;
    GXBool inDisplayList;
    GXBool saveDisplayListContext;
    GXBool abortWaitCopy;
    u8 dirtyVtxFmt;
    u32 dirtyState;
} GXData;

extern GXData* const __GXData;
#define gx __GXData

#define GX_NEEDS_FLUSH() (*(u32*)&gx->noFlush == 0)
#define GX_SENT_BP() (gx->lastWasXF = GX_FALSE)
#define GX_SENT_XF() (gx->lastWasXF = GX_TRUE)

typedef struct GXTexObjData {
    u32 mode0;
    u32 mode1;
    u32 image0;
    u32 image3;
    void* userData;
    GXTexFmt fmt;
    u32 tlut;
    u16 blockCount;
    u8 blockFmt;
    u8 flags;
} GXTexObjData;

#define GX_TEXOBJ_MIPMAP 0x1
#define GX_TEXOBJ_NO_TLUT 0x2

typedef struct GXTexRegionData {
    u32 image1;
    u32 image2;
    u16 sizeEven;
    u16 sizeOdd;
    u8 mipmap32b;
    u8 cached;
} GXTexRegionData;

typedef struct GXTlutObjData {
    u32 tlut;
    u32 source;
    u16 entryCount;
} GXTlutObjData;

typedef struct GXTlutRegionData {
    u32 destination;
    GXTlutObjData obj;
} GXTlutRegionData;

typedef struct GXLightObjData {
    u32 reserved[3];
    u32 color;
    f32 a[3];
    f32 k[3];
    f32 pos[3];
    f32 dir[3];
} GXLightObjData;

typedef struct GXFifoObjData {
    u8* base;
    u8* top;
    u32 size;
    u32 hiWatermark;
    u32 loWatermark;
    void* readPtr;
    void* writePtr;
    s32 count;
    GXBool wrap;
    GXBool cpuBound;
    GXBool gpBound;
} GXFifoObjData;

// The write gather pipe: everything stored here goes to the graphics FIFO.

typedef union GXFifoPort {
    u8 b;
    u16 h;
    u32 w;
    f32 f;
} GXFifoPort;

#define GX_FIFO_ADDRESS 0xCC008000

extern volatile GXFifoPort __GXFifoPort : GX_FIFO_ADDRESS;

#define GX_PUT8(value) (__GXFifoPort.b = (u8)(value))
#define GX_PUT16(value) (__GXFifoPort.h = (u16)(value))
#define GX_PUT32(value) (__GXFifoPort.w = (u32)(value))
#define GX_PUTF(value) (__GXFifoPort.f = (f32)(value))

#define GX_LOAD_BP(value)                                                                                              \
    do {                                                                                                               \
        GX_PUT8(FIFO_CMD_LOAD_BP);                                                                                     \
        GX_PUT32(value);                                                                                               \
    } while (0)

#define GX_LOAD_CP(reg, value)                                                                                         \
    do {                                                                                                               \
        GX_PUT8(FIFO_CMD_LOAD_CP);                                                                                     \
        GX_PUT8(reg);                                                                                                  \
        GX_PUT32(value);                                                                                               \
    } while (0)

#define GX_XF_HEADER(reg, count) (GX_BITS(XF_LOAD_ADDR, reg) | GX_BITS(XF_LOAD_COUNT, (count) - 1))

#define GX_LOAD_XF(reg, value)                                                                                         \
    do {                                                                                                               \
        GX_PUT8(FIFO_CMD_LOAD_XF);                                                                                     \
        GX_PUT32(GX_XF_HEADER(reg, 1));                                                                                \
        GX_PUT32(value);                                                                                               \
    } while (0)

// Memory-mapped registers, set up by GXInit

extern volatile void* __piReg;
extern volatile void* __cpReg;
extern volatile void* __peReg;
extern volatile void* __memReg;

#define GX_PI_REG(index) (((volatile u32*)__piReg)[index])
#define GX_CP_REG(index) (((volatile u16*)__cpReg)[index])
#define GX_PE_REG(index) (((volatile u16*)__peReg)[index])
#define GX_MEM_REG(index) (((volatile u16*)__memReg)[index])

// Number of memory requests the pixel engine has made. The two halves are read until they agree.
inline u32 __GXReadPERequests(u32 lo, u32 hi) {
    u32 high = GX_MEM_REG(hi);
    u32 previous;
    u32 low;
    do {
        previous = high;
        low = GX_MEM_REG(lo);
        high = GX_MEM_REG(hi);
    } while (high != previous);
    return (high << 16) | low;
}

#define GX_PE_REQUESTS() __GXReadPERequests(MEM_PE_REQUESTS_LO, MEM_PE_REQUESTS_HI)

void __GXInitRevisionBits(void);
void __GXInitGX(void);
void __GXFifoInit(void);
void __GXCleanGPFifo(void);
GXBool __GXIsGPFifoReady(void);
void __GXSetVCD(void);
void __GXSetVAT(void);
void __GXCalculateVLim(void);
void __GXAbort(void);
void __GXPEInit(void);
void __GXSetDirtyState(void);
void __GXSendFlushPrim(void);
void __GXSetGenMode(void);
void __GetImageTileCount(GXTexFmt fmt, u16 width, u16 height, u32* rowTiles, u32* colTiles, u32* planes);
void __GXSetSUTexRegs(void);
void __GXSetTmemConfig(u32 config);
void __GXUpdateBPMask(void);
void __GXSetIndirectMask(u32 mask);
void __GXFlushTextureState(void);
void __GXSetProjection(void);
void __GXSetViewport(void);
void __GXSetMatrixIndex(GXAttr attr);

#ifdef __cplusplus
}
#endif

#endif
