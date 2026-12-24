#include "game/graphics/Display.h"

#include "game/core/Memory.h"
#include "game/graphics/Screen.h"
#include "nw4r/g3d.h"
#include "nw4r/ut.h"
#include "revolution/vi.h"

#define FIFO_SIZE 0x40000
#define MAX_DEPTH 0xFFFFFF

namespace Display {

static bool sIsBlack = true; // Until the first frame
static GXPixelFmt sPixelFormat = static_cast<GXPixelFmt>(-1);
static GXZFmt16 sDepthFormat = static_cast<GXZFmt16>(-1);
static void* sFifoMemory;
static GXFifoObj* sFifo;
static void* sBuffers[2];
static void* sNextBuffer;

void Init(const GXRenderModeObj* mode) {
    VIInit();
    nw4r::g3d::G3dInit(true);
    nw4r::g3d::G3DState::SetRenderModeObj(mode != NULL ? *mode : Screen::ChooseRenderMode());
    mode = nw4r::g3d::G3DState::GetRenderModeObj();

    u16 width = (mode->fbWidth + 15) & ~15;
    u32 size = width * mode->xfbHeight * 2; // Two bytes for each pixel
    sFifoMemory = Memory::AllocFromMEM1(FIFO_SIZE, 32);
    sBuffers[0] = Memory::AllocFromMEM1(size, 32);
    sBuffers[1] = Memory::AllocFromMEM1(size, 32);
    sFifo = GXInit(sFifoMemory, FIFO_SIZE);

    GXSetViewport(0.0f, 0.0f, mode->fbWidth, mode->efbHeight, 0.0f, 1.0f);
    GXSetScissor(0, 0, mode->fbWidth, mode->efbHeight);
    u16 height = GXSetDispCopyYScale(GXGetYScaleFactor(mode->efbHeight, mode->xfbHeight));
    GXSetDispCopySrc(0, 0, mode->fbWidth, mode->efbHeight);
    GXSetDispCopyDst(mode->fbWidth, height);
    GXSetCopyFilter(mode->aa, mode->sample_pattern, GX_TRUE, mode->vfilter);
    GXSetDispCopyGamma(GX_GM_1_0);
    GXSetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
    sPixelFormat = GX_PF_RGB8_Z24;
    sDepthFormat = GX_ZC_LINEAR;

    // A copy of the empty EFB, to erase it
    GXColor black = {};
    SetClearColor(black, MAX_DEPTH, GX_PF_RGB8_Z24);
    GXCopyDisp(sBuffers[1], GX_TRUE);

    VIConfigure(mode);
    VISetNextFrameBuffer(sBuffers[0]);
    sNextBuffer = sBuffers[1];
    VIFlush();
    VIWaitForRetrace();
    if (mode->viTVmode & VI_NON_INTERLACE) {
        VIWaitForRetrace();
    }
}

void CopyFrame() {
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetColorUpdate(GX_TRUE);

    const GXRenderModeObj* mode = nw4r::g3d::G3DState::GetRenderModeObj();
    u16 height = GXSetDispCopyYScale(GXGetYScaleFactor(mode->efbHeight, mode->xfbHeight));
    GXSetDispCopySrc(0, 0, mode->fbWidth, mode->efbHeight);
    GXSetDispCopyDst(mode->fbWidth, height);
    GXSetCopyFilter(mode->aa, mode->sample_pattern, GX_TRUE, mode->vfilter);
    GXSetDispCopyGamma(GX_GM_1_0);

    // The copy only erases what can be written
    GXSetColorUpdate(GX_TRUE);
    GXSetAlphaUpdate(GX_TRUE);
    GXCopyDisp(sNextBuffer, GX_TRUE);
    GXDrawDone();
}

void ShowFrame() {
    VISetNextFrameBuffer(sNextBuffer);
    if (sIsBlack) {
        VISetBlack(FALSE);
        sIsBlack = false;
    }
    VIFlush();
    VIWaitForRetrace();
    sNextBuffer = sNextBuffer == sBuffers[0] ? sBuffers[1] : sBuffers[0];
}

void ResetState() {
    nw4r::g3d::G3dReset();

    GXSetLineWidth(6, GX_TO_ZERO); // In 1/6 of a pixel
    GXSetPointSize(6, GX_TO_ZERO);
    GXEnableTexOffsets(GX_TEXCOORD0, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD1, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD2, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD3, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD4, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD5, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD6, GX_FALSE, GX_FALSE);
    GXEnableTexOffsets(GX_TEXCOORD7, GX_FALSE, GX_FALSE);
    GXSetCullMode(GX_CULL_BACK);
    GXSetClipMode(GX_CLIP_ENABLE);
    GXSetCoPlanar(GX_FALSE);

    nw4r::ut::Color fogColor(0xFFFFFFFF);
    GXSetFog(GX_FOG_NONE, 0.0f, 0.0f, 0.0f, 0.0f, fogColor);
    GXSetFogRangeAdj(GX_FALSE, 0, NULL);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_COPY);
    GXSetColorUpdate(GX_TRUE);
    GXSetAlphaUpdate(GX_TRUE);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetZCompLoc(GX_FALSE);
    GXSetDstAlpha(GX_FALSE, 255);

    GXSetNumTevStages(1);
    GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_OR, GX_ALWAYS, 0);
    GXSetTevSwapMode(GX_TEVSTAGE0, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE2, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE3, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE4, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE5, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE6, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE7, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE8, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE9, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE10, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE11, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE12, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE13, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE14, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapMode(GX_TEVSTAGE15, GX_TEV_SWAP0, GX_TEV_SWAP0);
    GXSetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GXSetZTexture(GX_ZT_DISABLE, GX_TF_Z8, 0);
    GXSetNumIndStages(0);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevDirect(GX_TEVSTAGE1);
    GXSetTevDirect(GX_TEVSTAGE2);
    GXSetTevDirect(GX_TEVSTAGE3);
    GXSetTevDirect(GX_TEVSTAGE4);
    GXSetTevDirect(GX_TEVSTAGE5);
    GXSetTevDirect(GX_TEVSTAGE6);
    GXSetTevDirect(GX_TEVSTAGE7);
    GXSetTevDirect(GX_TEVSTAGE8);
    GXSetTevDirect(GX_TEVSTAGE9);
    GXSetTevDirect(GX_TEVSTAGE10);
    GXSetTevDirect(GX_TEVSTAGE11);
    GXSetTevDirect(GX_TEVSTAGE12);
    GXSetTevDirect(GX_TEVSTAGE13);
    GXSetTevDirect(GX_TEVSTAGE14);
    GXSetTevDirect(GX_TEVSTAGE15);
    GXSetNumChans(0);
    GXSetNumTexGens(0);
}

void SetPixelFormat(GXPixelFmt pixelFormat, GXZFmt16 depthFormat) {
    GXSetPixelFmt(pixelFormat, depthFormat);
    sPixelFormat = pixelFormat;
    sDepthFormat = depthFormat;
}

void SetClearColor(const GXColor& color, u32 depth, GXPixelFmt pixelFormat) {
    // The EFB is erased in the current format. When the next one is other, choose the color whose 24 bits, read in the
    // next format, give the right color.
    if (pixelFormat == sPixelFormat) {
        GXSetCopyClear(color, depth);
    } else if (sPixelFormat == GX_PF_RGB8_Z24 && pixelFormat == GX_PF_RGBA6_Z24) {
        GXColor converted = {
            (color.r & 0xFC) | (color.g >> 6),
            (color.g << 2) | (color.b >> 4),
            (color.b << 4) | (color.a >> 2),
            0,
        };
        GXSetCopyClear(converted, depth);
    } else if (sPixelFormat == GX_PF_RGBA6_Z24 && pixelFormat == GX_PF_RGB8_Z24) {
        GXColor converted;
        converted.r = color.r;
        converted.g = (color.r << 6) | (color.g >> 2);
        converted.b = (color.g << 4) | (color.b >> 4);
        converted.a = color.b << 2;
        GXSetCopyClear(converted, depth);
    } else {
        GXSetCopyClear(color, depth);
    }
}

} // namespace Display
