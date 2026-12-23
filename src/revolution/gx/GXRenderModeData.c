#include "revolution/vi.h"

// Every sample in the middle of the pixel
#define CENTERED_SAMPLES                                                                                               \
    { {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6}, {6, 6} }

// Vertical filters of the copy to the external framebuffer: one that softens the flicker of interlaced modes, one that
// leaves the lines as they are.
#define DEFLICKER_FILTER {8, 8, 10, 12, 10, 8, 8}
#define PLAIN_FILTER {0, 0, 21, 22, 21, 0, 0}

GXRenderModeObj GXNtsc480IntDf = {
    VI_TVMODE(VI_NTSC, VI_INTERLACE),
    640, 480, 480,
    40, 0, 640, 480,
    VI_XFBMODE_DF,
    GX_FALSE,
    GX_FALSE,
    CENTERED_SAMPLES,
    DEFLICKER_FILTER,
};

GXRenderModeObj GXNtsc480Prog = {
    VI_TVMODE(VI_NTSC, VI_PROGRESSIVE),
    640, 480, 480,
    40, 0, 640, 480,
    VI_XFBMODE_SF,
    GX_FALSE,
    GX_FALSE,
    CENTERED_SAMPLES,
    PLAIN_FILTER,
};

GXRenderModeObj GXMpal480IntDf = {
    VI_TVMODE(VI_MPAL, VI_INTERLACE),
    640, 480, 480,
    40, 0, 640, 480,
    VI_XFBMODE_DF,
    GX_FALSE,
    GX_FALSE,
    CENTERED_SAMPLES,
    DEFLICKER_FILTER,
};

GXRenderModeObj GXPal528IntDf = {
    VI_TVMODE(VI_PAL, VI_INTERLACE),
    640, 528, 528,
    40, 23, 640, 528,
    VI_XFBMODE_DF,
    GX_FALSE,
    GX_FALSE,
    CENTERED_SAMPLES,
    DEFLICKER_FILTER,
};

GXRenderModeObj GXEurgb60Hz480IntDf = {
    VI_TVMODE(VI_EURGB60, VI_INTERLACE),
    640, 480, 480,
    40, 0, 640, 480,
    VI_XFBMODE_DF,
    GX_FALSE,
    GX_FALSE,
    CENTERED_SAMPLES,
    DEFLICKER_FILTER,
};

GXRenderModeObj GXEurgb60Hz480Prog = {
    VI_TVMODE(VI_EURGB60, VI_PROGRESSIVE),
    640, 480, 480,
    40, 0, 640, 480,
    VI_XFBMODE_SF,
    GX_FALSE,
    GX_FALSE,
    CENTERED_SAMPLES,
    PLAIN_FILTER,
};
