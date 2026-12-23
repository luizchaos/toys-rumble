#include "revolution/base/PPCArch.h"
#include "revolution/gx/GXInternal.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSReset.h"
#include "revolution/os/OSTime.h"
#include "revolution/vi.h"

const char* __GXVersion = "<< RVL_SDK - GX \trelease build: Feb 27 2009 10:04:13 (0x4302_145) >>";

static GXFifoObj FifoObj;
static GXData gxData;
GXData* const __GXData = &gxData;

static u32 shutdownFuncRegistered;
static u32 calledOnce;
static OSTime time;
static u32 peCount;
volatile void* __memReg;
volatile void* __peReg;
volatile void* __cpReg;
volatile void* __piReg;

// White texture for the maps that the program has not set
static u16 DefaultTexData[] __attribute__((aligned(32))) = {
    0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
    0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF,
};

static GXVtxAttrFmtList GXDefaultVATList[] = {
    {GX_VA_POS, GX_POS_XYZ, GX_F32, 0},
    {GX_VA_NRM, GX_NRM_XYZ, GX_F32, 0},
    {GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0},
    {GX_VA_CLR1, GX_CLR_RGBA, GX_RGBA8, 0},
    {GX_VA_TEX0, GX_TEX_ST, GX_F32, 0},
    {GX_VA_TEX1, GX_TEX_ST, GX_F32, 0},
    {GX_VA_TEX2, GX_TEX_ST, GX_F32, 0},
    {GX_VA_TEX3, GX_TEX_ST, GX_F32, 0},
    {GX_VA_TEX4, GX_TEX_ST, GX_F32, 0},
    {GX_VA_TEX5, GX_TEX_ST, GX_F32, 0},
    {GX_VA_TEX6, GX_TEX_ST, GX_F32, 0},
    {GX_VA_TEX7, GX_TEX_ST, GX_F32, 0},
    {GX_VA_NULL, 0, 0, 0},
};

// In the format of GXSetProjectionv: the type and then the six elements that can change
static f32 GXDefaultProjData[] = {1.0f, 0.0f, 1.0f, 0.0f, -1.0f, -2.0f, 0.0f};

#define TMEM_LOW 0x00000
#define TMEM_HIGH 0x80000

#define TMEM_TLUTS (TMEM_HIGH + 0x40000)
#define SMALL_TLUT_COUNT 16
#define LARGE_TLUT_COUNT 4
#define SMALL_TLUT_BYTES 0x2000
#define LARGE_TLUT_BYTES 0x8000

// Texture memory of the three sets of cache regions: for each one, the even levels of the eight maps and then the odd
// ones.
static u32 GXTexRegionAddrTable[] = {
    // Small texels without mipmaps
    TMEM_LOW + 0x00000, TMEM_LOW + 0x10000, TMEM_LOW + 0x20000, TMEM_LOW + 0x30000,
    TMEM_LOW + 0x40000, TMEM_LOW + 0x50000, TMEM_LOW + 0x60000, TMEM_LOW + 0x70000,
    TMEM_LOW + 0x08000, TMEM_LOW + 0x18000, TMEM_LOW + 0x28000, TMEM_LOW + 0x38000,
    TMEM_LOW + 0x48000, TMEM_LOW + 0x58000, TMEM_LOW + 0x68000, TMEM_LOW + 0x78000,
    // Small texels with mipmaps, or 32-bit texels without them
    TMEM_LOW + 0x00000, TMEM_HIGH + 0x10000, TMEM_LOW + 0x20000, TMEM_HIGH + 0x30000,
    TMEM_LOW + 0x40000, TMEM_HIGH + 0x18000, TMEM_LOW + 0x60000, TMEM_HIGH + 0x38000,
    TMEM_HIGH + 0x00000, TMEM_LOW + 0x10000, TMEM_HIGH + 0x20000, TMEM_LOW + 0x30000,
    TMEM_HIGH + 0x08000, TMEM_LOW + 0x50000, TMEM_HIGH + 0x28000, TMEM_LOW + 0x70000,
    // 32-bit texels with mipmaps
    TMEM_LOW + 0x00000, TMEM_HIGH + 0x10000, TMEM_LOW + 0x20000, TMEM_HIGH + 0x30000,
    TMEM_LOW + 0x40000, TMEM_HIGH + 0x10000, TMEM_LOW + 0x60000, TMEM_HIGH + 0x30000,
    TMEM_HIGH + 0x00000, TMEM_LOW + 0x10000, TMEM_HIGH + 0x20000, TMEM_LOW + 0x30000,
    TMEM_HIGH + 0x00000, TMEM_LOW + 0x50000, TMEM_HIGH + 0x20000, TMEM_LOW + 0x70000,
};

static BOOL __GXShutdown(BOOL final, u32 event);

static OSShutdownFunctionInfo GXShutdownFuncInfo = {__GXShutdown, 127};

#define HID2_WRITE_GATHER 0x40000000

static void EnableWriteGatherPipe(void) {
    u32 hid2 = PPCMfhid2();
    PPCMtwpar(GX_FIFO_ADDRESS - 0xC0000000);
    hid2 |= HID2_WRITE_GATHER;
    PPCMthid2(hid2);
}

static GXTexRegion* __GXDefaultTexRegionCallback(const GXTexObj* obj, GXTexMapID id) {
    GXTexFmt fmt;
    GXBool mipmap;

    fmt = GXGetTexObjFmt(obj);
    mipmap = GXGetTexObjMipMap(obj);
    id = (GXTexMapID)(id % GX_MAX_TEXMAP);

    switch (fmt) {
        case GX_TF_RGBA8:
            if (mipmap) {
                return &gx->texRegions2[id];
            } else {
                return &gx->texRegions1[id];
            }
        case GX_TF_C4:
        case GX_TF_C8:
        case GX_TF_C14X2:
            return &gx->texRegions0[id];
        default:
            if (mipmap) {
                return &gx->texRegions1[id];
            } else {
                return &gx->texRegions0[id];
            }
    }
}

static GXTlutRegion* __GXDefaultTlutRegionCallback(u32 tlut) {
    if (tlut >= SMALL_TLUT_COUNT + LARGE_TLUT_COUNT) {
        return NULL;
    }
    return &gx->tlutRegions[tlut];
}

// Before the last call, waits for the pixel engine to stop asking for memory.
static BOOL __GXShutdown(BOOL final, u32 event) {
    u32 reg;
    u32 requests;
    OSTime now;

    if (!final) {
        if (!calledOnce) {
            peCount = GX_PE_REQUESTS();
            time = OSGetTime();
            calledOnce = 1;
            return FALSE;
        }
        now = OSGetTime();
        requests = GX_PE_REQUESTS();
        if (now - time < 10) {
            return FALSE;
        }
        if (requests != peCount) {
            peCount = requests;
            time = now;
            return FALSE;
        }
    } else {
        GXSetBreakPtCallback(NULL);
        GXSetDrawSyncCallback(NULL);
        GXSetDrawDoneCallback(NULL);
        GX_PUT32(0);
        GX_PUT32(0);
        GX_PUT32(0);
        GX_PUT32(0);
        GX_PUT32(0);
        GX_PUT32(0);
        GX_PUT32(0);
        GX_PUT32(0);
        PPCSync();

        reg = 0;
        GX_CP_REG(CP_CONTROL) = reg;
        reg = GX_BITS(CP_CLEAR_OVERFLOW, 1) | GX_BITS(CP_CLEAR_UNDERFLOW, 1);
        GX_CP_REG(CP_CLEAR) = reg;
        gx->abortWaitCopy = GX_TRUE;
        __GXAbort();
    }
    return TRUE;
}

// Turns on the fixes of the last revision of the hardware.
void __GXInitRevisionBits(void) {
    u32 i;

    for (i = 0; i < GX_MAX_VTXFMT; i++) {
        GX_SET(gx->vtxFmtA[i], VTXFMT_A_BYTE_DEQUANT, 1);
        GX_SET(gx->vtxFmtB[i], VTXFMT_B_CACHE_ENHANCE, 1);
        GX_LOAD_CP(CP_REG_VTX_FMT_B | i, gx->vtxFmtB[i]);
    }

    {
        u32 error = 0;
        u32 dualTex = 0;
        GX_SET(error, XF_ERROR_COLOR_TEX_FIX, 1);
        GX_SET(error, XF_ERROR_FAN4_FIX, 1);
        GX_SET(error, XF_ERROR_FAN16_FIX, 1);
        GX_SET(error, XF_ERROR_DUAL_TEX_REG, 1);
        GX_SET(error, XF_ERROR_BYPASS_FIX, 1);
        GX_SET(error, XF_ERROR_FAST_MATRIX, 1);
        GX_LOAD_XF(XF_REG_ERROR, error);
        GX_SET(dualTex, XF_DUAL_TEX_ENABLE, 1);
        GX_LOAD_XF(XF_REG_DUAL_TEX_ENABLE, dualTex);
    }

    {
        u32 reg = 0;
        GX_SET(reg, PIXELREV_CPU_WRITE, 1);
        GX_SET(reg, PIXELREV_COPY_FORMAT, 1);
        GX_SET(reg, PIXELREV_COPY_CONVERT, 1);
        GX_SET(reg, PIXELREV_BLEND_OP, 1);
        GX_SET(reg, BP_ID, BP_PIXEL_REVISION);
        GX_LOAD_BP(reg);
    }
}

GXFifoObj* GXInit(void* base, u32 size) {
    u32 i;

    OSRegisterVersion(__GXVersion);

    gx->inDisplayList = GX_FALSE;
    gx->saveDisplayListContext = GX_TRUE;
    gx->abortWaitCopy = GX_TRUE;
    gx->manualCoordScale = 0;
    gx->tevCoordEnable = 0;
    GXSetMisc(GX_MT_XF_FLUSH, GX_XF_FLUSH_NONE);

    __piReg = (void*)0xCC003000;
    __cpReg = (void*)0xCC000000;
    __peReg = (void*)0xCC001000;
    __memReg = (void*)0xCC004000;

    __GXFifoInit();
    GXInitFifoBase(&FifoObj, base, size);
    GXSetCPUFifo(&FifoObj);
    GXSetGPFifo(&FifoObj);

    if (!shutdownFuncRegistered) {
        OSRegisterShutdownFunction(&GXShutdownFuncInfo);
        shutdownFuncRegistered = 1;
    }
    __GXPEInit();
    EnableWriteGatherPipe();

    // Every shadow register carries its own number.
    gx->genMode = 0;
    GX_SET(gx->genMode, BP_ID, BP_GEN_MODE);
    gx->indMask = 0xFF;
    GX_SET(gx->indMask, BP_ID, BP_IND_MASK);
    gx->linePoint = 0;
    GX_SET(gx->linePoint, BP_ID, BP_LINE_POINT);

    for (i = 0; i < GX_MAX_TEVSTAGE; i++) {
        gx->tevColor[i] = 0;
        gx->tevAlpha[i] = 0;
        gx->tevOrder[i / 2] = 0;
        gx->texMap[i] = GX_TEXMAP_NULL;
        GX_SET(gx->tevColor[i], BP_ID, BP_TEV_COLOR + i * 2);
        GX_SET(gx->tevAlpha[i], BP_ID, BP_TEV_ALPHA + i * 2);
        GX_SET(gx->tevKSel[i / 2], BP_ID, BP_TEV_KSEL + i / 2);
        GX_SET(gx->tevOrder[i / 2], BP_ID, BP_TEV_ORDER + i / 2);
    }

    gx->indOrder = 0;
    GX_SET(gx->indOrder, BP_ID, BP_IND_ORDER);

    for (i = 0; i < GX_MAX_TEXCOORD; i++) {
        gx->coordScaleS[i] = 0;
        gx->coordScaleT[i] = 0;
        GX_SET(gx->coordScaleS[i], BP_ID, BP_COORD_SCALE_S + i * 2);
        GX_SET(gx->coordScaleT[i], BP_ID, BP_COORD_SCALE_T + i * 2);
    }

    GX_SET(gx->scissorTL, BP_ID, BP_SCISSOR_TL);
    GX_SET(gx->scissorBR, BP_ID, BP_SCISSOR_BR);
    GX_SET(gx->blend, BP_ID, BP_BLEND);
    GX_SET(gx->dstAlpha, BP_ID, BP_DST_ALPHA);
    GX_SET(gx->zmode, BP_ID, BP_ZMODE);
    GX_SET(gx->pixelCtrl, BP_ID, BP_PIXEL_CTRL);
    GX_SET(gx->texCopyCmd, COPY_GAMMA, 0);

    gx->zScale = 16777216.0f;
    gx->zOffset = 0.0f;
    gx->dirtyState = 0;
    gx->dirtyVtxFmt = 0;

    // Refresh of the embedded memories, counted in bus clocks
    {
        u32 reg;
        u32 clocks = OS_BUS_CLOCK / 500;

        __GXFlushTextureState();
        reg = GX_BITS(TEXREFRESH_INTERVAL, clocks / 2048) | GX_BITS(TEXREFRESH_ENABLE, 1)
              | GX_BITS(BP_ID, BP_TEX_REFRESH);
        GX_LOAD_BP(reg);
        __GXFlushTextureState();
        reg = GX_BITS(PIXELREFRESH_INTERVAL, clocks / 4224) | GX_BITS(PIXELREFRESH_ENABLE, 1)
              | GX_BITS(BP_ID, BP_PIXEL_REFRESH);
        GX_LOAD_BP(reg);
    }

    __GXInitRevisionBits();

    for (i = 0; i < GX_MAX_TEXMAP; i++) {
        GXInitTexCacheRegion(&gx->texRegions0[i], GX_FALSE, GXTexRegionAddrTable[i], GX_TEXCACHE_32K,
                             GXTexRegionAddrTable[i + 8], GX_TEXCACHE_32K);
        GXInitTexCacheRegion(&gx->texRegions1[i], GX_FALSE, GXTexRegionAddrTable[i + 16], GX_TEXCACHE_32K,
                             GXTexRegionAddrTable[i + 24], GX_TEXCACHE_32K);
        GXInitTexCacheRegion(&gx->texRegions2[i], GX_TRUE, GXTexRegionAddrTable[i + 32], GX_TEXCACHE_32K,
                             GXTexRegionAddrTable[i + 40], GX_TEXCACHE_32K);
    }

    for (i = 0; i < SMALL_TLUT_COUNT; i++) {
        GXInitTlutRegion(&gx->tlutRegions[i], TMEM_TLUTS + SMALL_TLUT_BYTES * i, GX_TLUT_256);
    }
    for (i = 0; i < LARGE_TLUT_COUNT; i++) {
        GXInitTlutRegion(&gx->tlutRegions[i + SMALL_TLUT_COUNT],
                         TMEM_TLUTS + SMALL_TLUT_BYTES * SMALL_TLUT_COUNT + LARGE_TLUT_BYTES * i, GX_TLUT_1K);
    }

    // No metrics
    {
        u32 reg = 0;
        GX_CP_REG(CP_MEM_METRIC) = reg;
        GX_SET(gx->stallMetric, STALL_METRIC_SEL, 0);
        GX_LOAD_CP(CP_REG_STALL_METRIC, gx->stallMetric);
        reg = 0;
        GX_LOAD_XF(XF_REG_METRIC, reg);
        reg = GX_BITS(BP_ID, BP_METRIC_SETUP);
        GX_LOAD_BP(reg);
        reg = GX_BITS(BP_ID, BP_METRIC_RASTER);
        GX_LOAD_BP(reg);
        reg = GX_BITS(BP_ID, BP_METRIC_TEXTURE);
        GX_LOAD_BP(reg);
    }

    __GXSetIndirectMask(0);
    __GXSetTmemConfig(2);
    __GXInitGX();
    return &FifoObj;
}

// Gives every setting of the library its initial value.
void __GXInitGX(void) {
    GXRenderModeObj* mode;
    GXTexObj texture;
    f32 identity[3][4];
    GXColor clear = {64, 64, 64, 255};
    GXColor black = {0, 0, 0, 0};
    GXColor white = {255, 255, 255, 255};
    u32 i;

    switch (VIGetTvFormat()) {
        case VI_NTSC:
            mode = &GXNtsc480IntDf;
            break;
        case VI_PAL:
            mode = &GXPal528IntDf;
            break;
        case VI_EURGB60:
            mode = &GXEurgb60Hz480IntDf;
            break;
        case VI_MPAL:
            mode = &GXMpal480IntDf;
            break;
        default:
            mode = &GXNtsc480IntDf;
            break;
    }

    GXSetCopyClear(clear, 0xFFFFFF);

    // Vertices
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTexCoordGen2(GX_TEXCOORD1, GX_TG_MTX2x4, GX_TG_TEX1, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTexCoordGen2(GX_TEXCOORD2, GX_TG_MTX2x4, GX_TG_TEX2, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTexCoordGen2(GX_TEXCOORD3, GX_TG_MTX2x4, GX_TG_TEX3, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTexCoordGen2(GX_TEXCOORD4, GX_TG_MTX2x4, GX_TG_TEX4, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTexCoordGen2(GX_TEXCOORD5, GX_TG_MTX2x4, GX_TG_TEX5, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTexCoordGen2(GX_TEXCOORD6, GX_TG_MTX2x4, GX_TG_TEX6, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetTexCoordGen2(GX_TEXCOORD7, GX_TG_MTX2x4, GX_TG_TEX7, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetNumTexGens(1);
    GXClearVtxDesc();
    GXInvalidateVtxCache();
    for (i = GX_VA_POS; i <= GX_LIGHT_ARRAY; i++) {
        GXSetArray((GXAttr)i, gx, 0);
    }
    for (i = GX_VTXFMT0; i < GX_MAX_VTXFMT; i++) {
        GXSetVtxAttrFmtv((GXVtxFmt)i, GXDefaultVATList);
    }
    GXSetLineWidth(6, GX_TO_ZERO);
    GXSetPointSize(6, GX_TO_ZERO);
    GXEnableTexOffsets(GX_TEXCOORD0, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD1, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD2, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD3, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD4, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD5, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD6, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD7, GX_FALSE, GX_FALSE);

    // Matrices, viewport and clipping
    identity[0][0] = 1.0f;
    identity[0][1] = 0.0f;
    identity[0][2] = 0.0f;
    identity[0][3] = 0.0f;
    identity[1][0] = 0.0f;
    identity[1][1] = 1.0f;
    identity[1][2] = 0.0f;
    identity[1][3] = 0.0f;
    identity[2][0] = 0.0f;
    identity[2][1] = 0.0f;
    identity[2][2] = 1.0f;
    identity[2][3] = 0.0f;
    GXLoadPosMtxImm(identity, GX_PNMTX0);
    GXLoadNrmMtxImm(identity, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    GXLoadTexMtxImm(identity, GX_IDENTITY, GX_MTX3x4);
    GXLoadTexMtxImm(identity, GX_PTIDENTITY, GX_MTX3x4);
    GXSetViewport(0.0f, 0.0f, mode->fbWidth, mode->xfbHeight, 0.0f, 1.0f);
    GXSetProjectionv(GXDefaultProjData);
    __GXSetGenMode();
    GXSetCoPlanar(GX_FALSE);
    GXSetCullMode(GX_CULL_BACK);
    GXSetClipMode(GX_CLIP_ENABLE);
    GXSetScissor(0, 0, mode->fbWidth, mode->efbHeight);
    GXSetScissorBoxOffset(0, 0);

    // Lighting
    GXSetNumChans(0);
    GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanAmbColor(GX_COLOR0A0, black);
    GXSetChanMatColor(GX_COLOR0A0, white);
    GXSetChanCtrl(GX_COLOR1A1, GX_FALSE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetChanAmbColor(GX_COLOR1A1, black);
    GXSetChanMatColor(GX_COLOR1A1, white);

    // Textures
    GXInvalidateTexAll();
    GXSetTexRegionCallback(__GXDefaultTexRegionCallback);
    GXSetTlutRegionCallback(__GXDefaultTlutRegionCallback);
    GXInitTexObj(&texture, DefaultTexData, 4, 4, GX_TF_IA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
    GXLoadTexObj(&texture, GX_TEXMAP0);
    GXLoadTexObj(&texture, GX_TEXMAP1);
    GXLoadTexObj(&texture, GX_TEXMAP2);
    GXLoadTexObj(&texture, GX_TEXMAP3);
    GXLoadTexObj(&texture, GX_TEXMAP4);
    GXLoadTexObj(&texture, GX_TEXMAP5);
    GXLoadTexObj(&texture, GX_TEXMAP6);
    GXLoadTexObj(&texture, GX_TEXMAP7);

    // Color stages
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD1, GX_TEXMAP1, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE2, GX_TEXCOORD2, GX_TEXMAP2, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE3, GX_TEXCOORD3, GX_TEXMAP3, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE4, GX_TEXCOORD4, GX_TEXMAP4, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE5, GX_TEXCOORD5, GX_TEXMAP5, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE6, GX_TEXCOORD6, GX_TEXMAP6, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE7, GX_TEXCOORD7, GX_TEXMAP7, GX_COLOR0A0);
    GXSetTevOrder(GX_TEVSTAGE8, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevOrder(GX_TEVSTAGE9, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevOrder(GX_TEVSTAGE10, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevOrder(GX_TEVSTAGE11, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevOrder(GX_TEVSTAGE12, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevOrder(GX_TEVSTAGE13, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevOrder(GX_TEVSTAGE14, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetTevOrder(GX_TEVSTAGE15, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
    GXSetNumTevStages(1);
    GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
    GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
    GXSetZTexture(GX_ZT_DISABLE, GX_TF_Z8, 0);
    for (i = GX_TEVSTAGE0; i < GX_MAX_TEVSTAGE; i++) {
        GXSetTevKColorSel((GXTevStageID)i, GX_TEV_KCSEL_1_4);
        GXSetTevKAlphaSel((GXTevStageID)i, GX_TEV_KASEL_1);
        GXSetTevSwapMode((GXTevStageID)i, GX_TEV_SWAP0, GX_TEV_SWAP0);
    }
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_RED, GX_CH_RED, GX_CH_RED, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP2, GX_CH_GREEN, GX_CH_GREEN, GX_CH_GREEN, GX_CH_ALPHA);
    GXSetTevSwapModeTable(GX_TEV_SWAP3, GX_CH_BLUE, GX_CH_BLUE, GX_CH_BLUE, GX_CH_ALPHA);
    for (i = GX_TEVSTAGE0; i < GX_MAX_TEVSTAGE; i++) {
        GXSetTevDirect((GXTevStageID)i);
    }
    GXSetNumIndStages(0);
    GXSetIndTexCoordScale(GX_INDTEXSTAGE0, GX_ITS_1, GX_ITS_1);
    GXSetIndTexCoordScale(GX_INDTEXSTAGE1, GX_ITS_1, GX_ITS_1);
    GXSetIndTexCoordScale(GX_INDTEXSTAGE2, GX_ITS_1, GX_ITS_1);
    GXSetIndTexCoordScale(GX_INDTEXSTAGE3, GX_ITS_1, GX_ITS_1);

    // Pixels
    GXSetFog(GX_FOG_NONE, 0.0f, 1.0f, 0.1f, 1.0f, black);
    GXSetFogRangeAdj(GX_FALSE, 0, NULL);
    GXSetBlendMode(GX_BM_NONE, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXSetColorUpdate(GX_TRUE);
    GXSetAlphaUpdate(GX_TRUE);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetZCompLoc(GX_TRUE);
    GXSetDither(GX_TRUE);
    GXSetDstAlpha(GX_FALSE, 0);
    GXSetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
    GXSetFieldMask(GX_TRUE, GX_TRUE);
    GXSetFieldMode(mode->field_rendering, mode->viHeight == 2 * mode->xfbHeight ? GX_TRUE : GX_FALSE);

    // Copies to the external framebuffer
    GXSetDispCopySrc(0, 0, mode->fbWidth, mode->efbHeight);
    GXSetDispCopyDst(mode->fbWidth, mode->efbHeight);
    GXSetDispCopyYScale((f32)mode->xfbHeight / (f32)mode->efbHeight);
    GXSetCopyClamp((GXFBClamp)(GX_CLAMP_TOP | GX_CLAMP_BOTTOM));
    GXSetCopyFilter(mode->aa, mode->sample_pattern, GX_TRUE, mode->vfilter);
    GXSetDispCopyGamma(GX_GM_1_0);
    GXSetDispCopyFrame2Field(GX_COPY_PROGRESSIVE);
    GXClearBoundingBox();

    // Access of the processor to the embedded framebuffer
    GXPokeColorUpdate(GX_TRUE);
    GXPokeAlphaUpdate(GX_TRUE);
    GXPokeDither(GX_FALSE);
    GXPokeBlendMode(GX_BM_NONE, GX_BL_ZERO, GX_BL_ONE, GX_LO_SET);
    GXPokeAlphaMode(GX_ALWAYS, 0);
    GXPokeAlphaRead(GX_READ_FF);
    GXPokeDstAlpha(GX_FALSE, 0);
    GXPokeZMode(GX_TRUE, GX_ALWAYS, GX_TRUE);

    GXSetGPMetric(GX_PERF0_NONE, GX_PERF1_NONE);
    GXClearGPMetric();
}
