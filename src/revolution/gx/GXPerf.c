#include "revolution/gx/GXInternal.h"

// Each unit has its own metric register, and zero stops the counting.

#define TRANSFORM_METRIC(value) GX_LOAD_XF(XF_REG_METRIC, value)
#define SETUP_METRIC(value) GX_LOAD_BP(GX_BITS(BP_ID, BP_METRIC_SETUP) | (value))
#define RASTER_METRIC(value) GX_LOAD_BP(GX_BITS(BP_ID, BP_METRIC_RASTER) | (value))
#define TEXTURE_METRIC(value) GX_LOAD_BP(GX_BITS(BP_ID, BP_METRIC_TEXTURE) | (value))

#define STALL_METRIC(value)                                                                                            \
    do {                                                                                                               \
        GX_SET(gx->stallMetric, STALL_METRIC_SEL, value);                                                              \
        GX_LOAD_CP(CP_REG_STALL_METRIC, gx->stallMetric);                                                              \
    } while (0)

#define MEMORY_METRIC(value)                                                                                           \
    do {                                                                                                               \
        reg = value;                                                                                                   \
        GX_CP_REG(CP_MEM_METRIC) = reg;                                                                                \
    } while (0)

void GXSetGPMetric(GXPerf0 perf0, GXPerf1 perf1) {
    u32 reg;

    // Stop the previous metrics
    switch (gx->perf0) {
        case GX_PERF0_VERTICES:
        case GX_PERF0_CLIP_VTX:
        case GX_PERF0_CLIP_CLKS:
        case GX_PERF0_XF_WAIT_IN:
        case GX_PERF0_XF_WAIT_OUT:
        case GX_PERF0_XF_XFRM_CLKS:
        case GX_PERF0_XF_LIT_CLKS:
        case GX_PERF0_XF_BOT_CLKS:
        case GX_PERF0_XF_REGLD_CLKS:
        case GX_PERF0_XF_REGRD_CLKS:
        case GX_PERF0_CLOCKS:
        case GX_PERF0_CLIP_RATIO:
            TRANSFORM_METRIC(0);
            break;
        case GX_PERF0_TRIANGLES:
        case GX_PERF0_TRIANGLES_CULLED:
        case GX_PERF0_TRIANGLES_PASSED:
        case GX_PERF0_TRIANGLES_SCISSORED:
        case GX_PERF0_TRIANGLES_0TEX:
        case GX_PERF0_TRIANGLES_1TEX:
        case GX_PERF0_TRIANGLES_2TEX:
        case GX_PERF0_TRIANGLES_3TEX:
        case GX_PERF0_TRIANGLES_4TEX:
        case GX_PERF0_TRIANGLES_5TEX:
        case GX_PERF0_TRIANGLES_6TEX:
        case GX_PERF0_TRIANGLES_7TEX:
        case GX_PERF0_TRIANGLES_8TEX:
        case GX_PERF0_TRIANGLES_0CLR:
        case GX_PERF0_TRIANGLES_1CLR:
        case GX_PERF0_TRIANGLES_2CLR:
            SETUP_METRIC(0);
            break;
        case GX_PERF0_QUAD_0CVG:
        case GX_PERF0_QUAD_NON0CVG:
        case GX_PERF0_QUAD_1CVG:
        case GX_PERF0_QUAD_2CVG:
        case GX_PERF0_QUAD_3CVG:
        case GX_PERF0_QUAD_4CVG:
        case GX_PERF0_AVG_QUAD_CNT:
            RASTER_METRIC(0);
            break;
        case GX_PERF0_NONE:
        default:
            break;
    }

    switch (gx->perf1) {
        case GX_PERF1_TEXELS:
        case GX_PERF1_TX_IDLE:
        case GX_PERF1_TX_REGS:
        case GX_PERF1_TX_MEMSTALL:
        case GX_PERF1_TC_MISS:
        case GX_PERF1_CLOCKS:
        case GX_PERF1_TC_CHECK1_2:
        case GX_PERF1_TC_CHECK3_4:
        case GX_PERF1_TC_CHECK5_6:
        case GX_PERF1_TC_CHECK7_8:
            TEXTURE_METRIC(0);
            break;
        case GX_PERF1_VC_ELEMQ_FULL:
        case GX_PERF1_VC_MISSQ_FULL:
        case GX_PERF1_VC_MEMREQ_FULL:
        case GX_PERF1_VC_STATUS7:
        case GX_PERF1_VC_MISSREP_FULL:
        case GX_PERF1_VC_STREAMBUF_LOW:
        case GX_PERF1_VC_ALL_STALLS:
        case GX_PERF1_VERTICES:
            STALL_METRIC(0);
            break;
        case GX_PERF1_FIFO_REQ:
        case GX_PERF1_CALL_REQ:
        case GX_PERF1_VC_MISS_REQ:
        case GX_PERF1_CP_ALL_REQ:
            MEMORY_METRIC(0);
            break;
        case GX_PERF1_NONE:
        default:
            break;
    }

    gx->perf0 = perf0;
    switch (gx->perf0) {
        case GX_PERF0_VERTICES:
            TRANSFORM_METRIC(0x273);
            break;
        case GX_PERF0_CLIP_VTX:
            TRANSFORM_METRIC(0x14A);
            break;
        case GX_PERF0_CLIP_CLKS:
            TRANSFORM_METRIC(0x16B);
            break;
        case GX_PERF0_XF_WAIT_IN:
            TRANSFORM_METRIC(0x084);
            break;
        case GX_PERF0_XF_WAIT_OUT:
            TRANSFORM_METRIC(0x0C6);
            break;
        case GX_PERF0_XF_XFRM_CLKS:
            TRANSFORM_METRIC(0x210);
            break;
        case GX_PERF0_XF_LIT_CLKS:
            TRANSFORM_METRIC(0x252);
            break;
        case GX_PERF0_XF_BOT_CLKS:
            TRANSFORM_METRIC(0x231);
            break;
        case GX_PERF0_XF_REGLD_CLKS:
            TRANSFORM_METRIC(0x1AD);
            break;
        case GX_PERF0_XF_REGRD_CLKS:
            TRANSFORM_METRIC(0x1CE);
            break;
        case GX_PERF0_CLOCKS:
            TRANSFORM_METRIC(0x021);
            break;
        case GX_PERF0_CLIP_RATIO:
            TRANSFORM_METRIC(0x153);
            break;
        case GX_PERF0_TRIANGLES:
            SETUP_METRIC(0xAE7F);
            break;
        case GX_PERF0_TRIANGLES_CULLED:
            SETUP_METRIC(0x8E7F);
            break;
        case GX_PERF0_TRIANGLES_PASSED:
            SETUP_METRIC(0x9E7F);
            break;
        case GX_PERF0_TRIANGLES_SCISSORED:
            SETUP_METRIC(0x1E7F);
            break;
        case GX_PERF0_TRIANGLES_0TEX:
            SETUP_METRIC(0xAC3F);
            break;
        case GX_PERF0_TRIANGLES_1TEX:
            SETUP_METRIC(0xAC7F);
            break;
        case GX_PERF0_TRIANGLES_2TEX:
            SETUP_METRIC(0xACBF);
            break;
        case GX_PERF0_TRIANGLES_3TEX:
            SETUP_METRIC(0xACFF);
            break;
        case GX_PERF0_TRIANGLES_4TEX:
            SETUP_METRIC(0xAD3F);
            break;
        case GX_PERF0_TRIANGLES_5TEX:
            SETUP_METRIC(0xAD7F);
            break;
        case GX_PERF0_TRIANGLES_6TEX:
            SETUP_METRIC(0xADBF);
            break;
        case GX_PERF0_TRIANGLES_7TEX:
            SETUP_METRIC(0xADFF);
            break;
        case GX_PERF0_TRIANGLES_8TEX:
            SETUP_METRIC(0xAE3F);
            break;
        case GX_PERF0_TRIANGLES_0CLR:
            SETUP_METRIC(0xA27F);
            break;
        case GX_PERF0_TRIANGLES_1CLR:
            SETUP_METRIC(0xA67F);
            break;
        case GX_PERF0_TRIANGLES_2CLR:
            SETUP_METRIC(0xAA7F);
            break;
        case GX_PERF0_QUAD_0CVG:
            RASTER_METRIC(0x2C0C6);
            break;
        case GX_PERF0_QUAD_NON0CVG:
            RASTER_METRIC(0x2C16B);
            break;
        case GX_PERF0_QUAD_1CVG:
            RASTER_METRIC(0x2C0E7);
            break;
        case GX_PERF0_QUAD_2CVG:
            RASTER_METRIC(0x2C108);
            break;
        case GX_PERF0_QUAD_3CVG:
            RASTER_METRIC(0x2C129);
            break;
        case GX_PERF0_QUAD_4CVG:
            RASTER_METRIC(0x2C14A);
            break;
        case GX_PERF0_AVG_QUAD_CNT:
            RASTER_METRIC(0x2C1AD);
            break;
        case GX_PERF0_NONE:
            break;
        default:
            break;
    }

    gx->perf1 = perf1;
    switch (gx->perf1) {
        case GX_PERF1_TEXELS:
            TEXTURE_METRIC(0x042);
            break;
        case GX_PERF1_TX_IDLE:
            TEXTURE_METRIC(0x084);
            break;
        case GX_PERF1_TX_REGS:
            TEXTURE_METRIC(0x063);
            break;
        case GX_PERF1_TX_MEMSTALL:
            TEXTURE_METRIC(0x129);
            break;
        case GX_PERF1_TC_MISS:
            TEXTURE_METRIC(0x252);
            break;
        case GX_PERF1_CLOCKS:
            TEXTURE_METRIC(0x021);
            break;
        case GX_PERF1_TC_CHECK1_2:
            TEXTURE_METRIC(0x14B);
            break;
        case GX_PERF1_TC_CHECK3_4:
            TEXTURE_METRIC(0x18D);
            break;
        case GX_PERF1_TC_CHECK5_6:
            TEXTURE_METRIC(0x1CF);
            break;
        case GX_PERF1_TC_CHECK7_8:
            TEXTURE_METRIC(0x211);
            break;
        case GX_PERF1_VC_ELEMQ_FULL:
            STALL_METRIC(2);
            break;
        case GX_PERF1_VC_MISSQ_FULL:
            STALL_METRIC(3);
            break;
        case GX_PERF1_VC_MEMREQ_FULL:
            STALL_METRIC(4);
            break;
        case GX_PERF1_VC_STATUS7:
            STALL_METRIC(5);
            break;
        case GX_PERF1_VC_MISSREP_FULL:
            STALL_METRIC(6);
            break;
        case GX_PERF1_VC_STREAMBUF_LOW:
            STALL_METRIC(7);
            break;
        case GX_PERF1_VC_ALL_STALLS:
            STALL_METRIC(9);
            break;
        case GX_PERF1_VERTICES:
            STALL_METRIC(8);
            break;
        case GX_PERF1_FIFO_REQ:
            MEMORY_METRIC(2);
            break;
        case GX_PERF1_CALL_REQ:
            MEMORY_METRIC(3);
            break;
        case GX_PERF1_VC_MISS_REQ:
            MEMORY_METRIC(4);
            break;
        case GX_PERF1_CP_ALL_REQ:
            MEMORY_METRIC(5);
            break;
        case GX_PERF1_NONE:
            break;
        default:
            break;
    }

    GX_SENT_BP();
}

void GXClearGPMetric(void) {
    GX_CP_REG(CP_CLEAR) = GX_BITS(CP_CLEAR_METRIC, 1);
}
