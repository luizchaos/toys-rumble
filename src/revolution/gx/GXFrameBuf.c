#include "revolution/gx/GXInternal.h"

#define XFB_BYTES_PER_PIXEL 2

#define COPY_CONVERT_INTENSITY 3
#define COPY_CONVERT_NONE 2

void GXSetDispCopySrc(u16 left, u16 top, u16 width, u16 height) {
    gx->dispCopySrc = 0;
    GX_SET(gx->dispCopySrc, COPYSRC_X, left);
    GX_SET(gx->dispCopySrc, COPYSRC_Y, top);
    GX_SET(gx->dispCopySrc, BP_ID, BP_COPY_SRC_POS);
    gx->dispCopySize = 0;
    GX_SET(gx->dispCopySize, COPYSRC_X, width - 1);
    GX_SET(gx->dispCopySize, COPYSRC_Y, height - 1);
    GX_SET(gx->dispCopySize, BP_ID, BP_COPY_SRC_SIZE);
}

void GXSetTexCopySrc(u16 left, u16 top, u16 width, u16 height) {
    gx->texCopySrc = 0;
    GX_SET(gx->texCopySrc, COPYSRC_X, left);
    GX_SET(gx->texCopySrc, COPYSRC_Y, top);
    GX_SET(gx->texCopySrc, BP_ID, BP_COPY_SRC_POS);
    gx->texCopySize = 0;
    GX_SET(gx->texCopySize, COPYSRC_X, width - 1);
    GX_SET(gx->texCopySize, COPYSRC_Y, height - 1);
    GX_SET(gx->texCopySize, BP_ID, BP_COPY_SRC_SIZE);
}

void GXSetDispCopyDst(u16 width, u16 height) {
    u16 stride = width * XFB_BYTES_PER_PIXEL;
    gx->dispCopyStride = 0;
    GX_SET(gx->dispCopyStride, COPYDST_STRIDE, stride >> 5);
    GX_SET(gx->dispCopyStride, BP_ID, BP_COPY_STRIDE);
}

void GXSetTexCopyDst(u16 width, u16 height, GXTexFmt fmt, GXBool mipmap) {
    u32 rowTiles;
    u32 colTiles;
    u32 planes;
    u32 copyFmt;
    u32 copyFmtHi;

    gx->texCopyDepth = GX_FALSE;
    copyFmt = fmt & 0xF;
    if (fmt == GX_TF_Z16) {
        copyFmt = 0xB;
    }

    switch (fmt) {
        case GX_TF_I4:
        case GX_TF_I8:
        case GX_TF_IA4:
        case GX_TF_IA8:
        case GX_CTF_YUVA8:
            GX_SET(gx->texCopyCmd, COPY_CONVERT, COPY_CONVERT_INTENSITY);
            break;
        default:
            GX_SET(gx->texCopyCmd, COPY_CONVERT, COPY_CONVERT_NONE);
            break;
    }

    gx->texCopyDepth = (fmt & GX_TF_DEPTH_FLAG) == GX_TF_DEPTH_FLAG;
    copyFmtHi = (copyFmt & 8) >> 3;
    GX_SET(gx->texCopyCmd, COPY_FORMAT_HI, copyFmtHi);
    copyFmt = copyFmt & 7;

    __GetImageTileCount(fmt, width, height, &rowTiles, &colTiles, &planes);
    gx->texCopyStride = 0;
    GX_SET(gx->texCopyStride, COPYDST_STRIDE, rowTiles * planes);
    GX_SET(gx->texCopyStride, BP_ID, BP_COPY_STRIDE);
    GX_SET(gx->texCopyCmd, COPY_MIPMAP, mipmap);
    GX_SET(gx->texCopyCmd, COPY_FORMAT_LO, copyFmt);
}

void GXSetDispCopyFrame2Field(GXCopyMode mode) {
    GX_SET(gx->dispCopyCmd, COPY_INTERLACE, mode);
    GX_SET(gx->texCopyCmd, COPY_INTERLACE, GX_COPY_PROGRESSIVE);
}

void GXSetCopyClamp(GXFBClamp clamp) {
    GXBool bottom;
    GXBool top;

    top = (clamp & GX_CLAMP_TOP) == GX_CLAMP_TOP;
    bottom = (clamp & GX_CLAMP_BOTTOM) == GX_CLAMP_BOTTOM;
    GX_SET(gx->dispCopyCmd, COPY_CLAMP_TOP, top);
    GX_SET(gx->dispCopyCmd, COPY_CLAMP_BOTTOM, bottom);
    GX_SET(gx->texCopyCmd, COPY_CLAMP_TOP, top);
    GX_SET(gx->texCopyCmd, COPY_CLAMP_BOTTOM, bottom);
}

// The vertical scale is a step between lines, with 8 bits of fraction.
#define SCALE_ONE 0x100
#define SCALE_STEP(scale) ((u32)(256.0f / (scale)) & 0x1FF)

static u32 CountXfbLines(u32 efbHeight, u32 step) {
    u32 span;
    u32 lines;
    u32 odd;

    span = (efbHeight - 1) * SCALE_ONE;
    lines = span / step + 1;

    odd = step;
    if (odd > 0x80 && odd < 0x100) {
        while ((odd & 1) == 0) {
            odd >>= 1;
        }
        if (efbHeight % odd == 0) {
            lines++;
        }
    }
    if (lines > 1024) {
        lines = 1024;
    }
    return lines;
}

// Finds the scale that gives exactly the lines asked for, after the rounding of the hardware.
f32 GXGetYScaleFactor(u16 efbHeight, u16 xfbHeight) {
    f32 best;
    f32 scale;
    u32 step;
    u32 target;
    u32 lines;

    target = xfbHeight;
    scale = (f32)xfbHeight / (f32)efbHeight;
    step = SCALE_STEP(scale);
    lines = CountXfbLines(efbHeight, step);

    while (lines > xfbHeight) {
        target--;
        scale = (f32)target / (f32)efbHeight;
        step = SCALE_STEP(scale);
        lines = CountXfbLines(efbHeight, step);
    }

    best = scale;
    while (lines < xfbHeight) {
        best = scale;
        target++;
        scale = (f32)target / (f32)efbHeight;
        step = SCALE_STEP(scale);
        lines = CountXfbLines(efbHeight, step);
    }
    return best;
}

u32 GXSetDispCopyYScale(f32 scale) {
    GXBool enable;
    u32 step;
    u32 height;
    u32 reg;

    step = SCALE_STEP(scale);
    enable = step != SCALE_ONE;

    reg = 0;
    GX_SET(reg, COPYDST_SCALE, step);
    GX_SET(reg, BP_ID, BP_COPY_SCALE);
    GX_LOAD_BP(reg);
    GX_SENT_BP();
    GX_SET(gx->dispCopyCmd, COPY_SCALE_Y, enable);

    height = GX_GET(gx->dispCopySize, COPYSRC_Y) + 1;
    return CountXfbLines(height, step);
}

void GXSetCopyClear(GXColor color, u32 depth) {
    u32 reg;

    reg = 0;
    GX_SET(reg, CLEAR_LO, color.r);
    GX_SET(reg, CLEAR_HI, color.a);
    GX_SET(reg, BP_ID, BP_CLEAR_AR);
    GX_LOAD_BP(reg);

    reg = 0;
    GX_SET(reg, CLEAR_LO, color.b);
    GX_SET(reg, CLEAR_HI, color.g);
    GX_SET(reg, BP_ID, BP_CLEAR_GB);
    GX_LOAD_BP(reg);

    reg = 0;
    GX_SET(reg, CLEAR_DEPTH, depth);
    GX_SET(reg, BP_ID, BP_CLEAR_Z);
    GX_LOAD_BP(reg);
    GX_SENT_BP();
}

#define PACK_SAMPLES(reg, samples, first, id)                                                                          \
    do {                                                                                                               \
        reg = 0;                                                                                                       \
        GX_SET(reg, SAMPLE_X0, samples[first][0]);                                                                     \
        GX_SET(reg, SAMPLE_Y0, samples[first][1]);                                                                     \
        GX_SET(reg, SAMPLE_X1, samples[(first) + 1][0]);                                                               \
        GX_SET(reg, SAMPLE_Y1, samples[(first) + 1][1]);                                                               \
        GX_SET(reg, SAMPLE_X2, samples[(first) + 2][0]);                                                               \
        GX_SET(reg, SAMPLE_Y2, samples[(first) + 2][1]);                                                               \
        GX_SET(reg, BP_ID, id);                                                                                        \
    } while (0)

#define CENTERED_SAMPLES(id) (0x666666 | GX_BITS(BP_ID, id))

void GXSetCopyFilter(GXBool antialias, const u8 samples[12][2], GXBool useFilter, const u8 filter[7]) {
    u32 sample[4];
    u32 filterLo;
    u32 filterHi;

    if (antialias) {
        PACK_SAMPLES(sample[0], samples, 0, BP_SAMPLE_POS);
        PACK_SAMPLES(sample[1], samples, 3, BP_SAMPLE_POS + 1);
        PACK_SAMPLES(sample[2], samples, 6, BP_SAMPLE_POS + 2);
        PACK_SAMPLES(sample[3], samples, 9, BP_SAMPLE_POS + 3);
    } else {
        sample[0] = CENTERED_SAMPLES(BP_SAMPLE_POS);
        sample[1] = CENTERED_SAMPLES(BP_SAMPLE_POS + 1);
        sample[2] = CENTERED_SAMPLES(BP_SAMPLE_POS + 2);
        sample[3] = CENTERED_SAMPLES(BP_SAMPLE_POS + 3);
    }
    GX_LOAD_BP(sample[0]);
    GX_LOAD_BP(sample[1]);
    GX_LOAD_BP(sample[2]);
    GX_LOAD_BP(sample[3]);

    filterLo = 0;
    GX_SET(filterLo, BP_ID, BP_COPY_FILTER_LO);
    filterHi = 0;
    GX_SET(filterHi, BP_ID, BP_COPY_FILTER_HI);
    if (useFilter) {
        GX_SET(filterLo, COPYFILTER_0, filter[0]);
        GX_SET(filterLo, COPYFILTER_1, filter[1]);
        GX_SET(filterLo, COPYFILTER_2, filter[2]);
        GX_SET(filterLo, COPYFILTER_3, filter[3]);
        GX_SET(filterHi, COPYFILTER_0, filter[4]);
        GX_SET(filterHi, COPYFILTER_1, filter[5]);
        GX_SET(filterHi, COPYFILTER_2, filter[6]);
    } else {
        GX_SET(filterLo, COPYFILTER_0, 0);
        GX_SET(filterLo, COPYFILTER_1, 0);
        GX_SET(filterLo, COPYFILTER_2, 21);
        GX_SET(filterLo, COPYFILTER_3, 22);
        GX_SET(filterHi, COPYFILTER_0, 21);
        GX_SET(filterHi, COPYFILTER_1, 0);
        GX_SET(filterHi, COPYFILTER_2, 0);
    }
    GX_LOAD_BP(filterLo);
    GX_LOAD_BP(filterHi);
    GX_SENT_BP();
}

void GXSetDispCopyGamma(GXGamma gamma) {
    GX_SET(gx->dispCopyCmd, COPY_GAMMA, gamma);
}

// A copy that clears goes through the pixel pipeline, so the depth test and the blending cannot get in the way.
#define PREPARE_CLEAR(reg)                                                                                             \
    do {                                                                                                               \
        reg = gx->zmode;                                                                                               \
        GX_SET(reg, ZMODE_COMPARE, GX_TRUE);                                                                           \
        GX_SET(reg, ZMODE_FUNC, GX_ALWAYS);                                                                            \
        GX_LOAD_BP(reg);                                                                                               \
        reg = gx->blend;                                                                                               \
        GX_SET(reg, BLEND_ENABLE, 0);                                                                                  \
        GX_SET(reg, BLEND_LOGIC_ENABLE, 0);                                                                            \
        GX_LOAD_BP(reg);                                                                                               \
    } while (0)

void GXCopyDisp(void* dst, GXBool clear) {
    u32 reg;
    u32 pixelCtrl;
    u32 addr;
    GXBool pixelCtrlChanged;

    if (clear) {
        PREPARE_CLEAR(reg);
    }

    pixelCtrlChanged = GX_FALSE;
    if ((clear || GX_GET(gx->pixelCtrl, PIXELCTRL_FORMAT) == PIXELCTRL_FORMAT_Z24)
        && GX_GET(gx->pixelCtrl, PIXELCTRL_Z_BEFORE_TEX) == 1) {
        pixelCtrlChanged = GX_TRUE;
        pixelCtrl = gx->pixelCtrl;
        GX_SET(pixelCtrl, PIXELCTRL_Z_BEFORE_TEX, 0);
        GX_LOAD_BP(pixelCtrl);
    }

    GX_LOAD_BP(gx->dispCopySrc);
    GX_LOAD_BP(gx->dispCopySize);
    GX_LOAD_BP(gx->dispCopyStride);
    addr = GX_PHYSICAL(dst);
    reg = 0;
    GX_SET(reg, COPYDST_BASE, addr >> 5);
    GX_SET(reg, BP_ID, BP_COPY_DST);
    GX_LOAD_BP(reg);

    GX_SET(gx->dispCopyCmd, COPY_CLEAR, clear);
    GX_SET(gx->dispCopyCmd, COPY_TO_XFB, 1);
    GX_SET(gx->dispCopyCmd, BP_ID, BP_COPY_CMD);
    GX_LOAD_BP(gx->dispCopyCmd);

    if (clear) {
        GX_LOAD_BP(gx->zmode);
        GX_LOAD_BP(gx->blend);
    }
    if (pixelCtrlChanged) {
        GX_LOAD_BP(gx->pixelCtrl);
    }
    GX_SENT_BP();
}

void GXCopyTex(void* dst, GXBool clear) {
    u32 reg;
    u32 pixelCtrl;
    u32 addr;
    GXBool pixelCtrlChanged;

    if (clear) {
        PREPARE_CLEAR(reg);
    }

    pixelCtrlChanged = GX_FALSE;
    pixelCtrl = gx->pixelCtrl;
    if (gx->texCopyDepth && GX_GET(pixelCtrl, PIXELCTRL_FORMAT) != PIXELCTRL_FORMAT_Z24) {
        pixelCtrlChanged = GX_TRUE;
        GX_SET(pixelCtrl, PIXELCTRL_FORMAT, PIXELCTRL_FORMAT_Z24);
    }
    if (clear || GX_GET(pixelCtrl, PIXELCTRL_FORMAT) == PIXELCTRL_FORMAT_Z24) {
        if (GX_GET(pixelCtrl, PIXELCTRL_Z_BEFORE_TEX) == 1) {
            pixelCtrlChanged = GX_TRUE;
            GX_SET(pixelCtrl, PIXELCTRL_Z_BEFORE_TEX, 0);
        }
    }
    if (pixelCtrlChanged) {
        GX_LOAD_BP(pixelCtrl);
    }

    GX_LOAD_BP(gx->texCopySrc);
    GX_LOAD_BP(gx->texCopySize);
    GX_LOAD_BP(gx->texCopyStride);
    addr = GX_PHYSICAL(dst);
    reg = 0;
    GX_SET(reg, COPYDST_BASE, addr >> 5);
    GX_SET(reg, BP_ID, BP_COPY_DST);
    GX_LOAD_BP(reg);

    GX_SET(gx->texCopyCmd, COPY_CLEAR, clear);
    GX_SET(gx->texCopyCmd, COPY_TO_XFB, 0);
    GX_SET(gx->texCopyCmd, BP_ID, BP_COPY_CMD);
    GX_LOAD_BP(gx->texCopyCmd);

    if (clear) {
        GX_LOAD_BP(gx->zmode);
        GX_LOAD_BP(gx->blend);
    }
    if (pixelCtrlChanged) {
        GX_LOAD_BP(gx->pixelCtrl);
    }
    GX_SENT_BP();
}

// An empty box has the minimum above the maximum.
void GXClearBoundingBox(void) {
    u32 reg;

    reg = GX_BITS(BOUNDS_MIN, 1023) | GX_BITS(BOUNDS_MAX, 0) | GX_BITS(BP_ID, BP_BOUNDS_X);
    GX_LOAD_BP(reg);
    reg = GX_BITS(BOUNDS_MIN, 1023) | GX_BITS(BOUNDS_MAX, 0) | GX_BITS(BP_ID, BP_BOUNDS_Y);
    GX_LOAD_BP(reg);
    GX_SENT_BP();
}
