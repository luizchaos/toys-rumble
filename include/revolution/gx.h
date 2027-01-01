#ifndef REVOLUTION_GX_H
#define REVOLUTION_GX_H

#include "revolution/gx/GXTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

extern GXRenderModeObj GXNtsc480IntDf;
extern GXRenderModeObj GXNtsc480Prog;
extern GXRenderModeObj GXMpal480IntDf;
extern GXRenderModeObj GXPal528IntDf;
extern GXRenderModeObj GXEurgb60Hz480IntDf;
extern GXRenderModeObj GXEurgb60Hz480Prog;

// GXInit.c
GXFifoObj* GXInit(void* base, u32 size);

// GXFifo.c
void GXInitFifoBase(GXFifoObj* fifo, void* base, u32 size);
void GXSetCPUFifo(const GXFifoObj* fifo);
void GXSetGPFifo(const GXFifoObj* fifo);
GXBreakPtCallback GXSetBreakPtCallback(GXBreakPtCallback callback);

// GXAttr.c
void GXSetVtxDesc(GXAttr attr, GXAttrType type);
void GXGetVtxDesc(GXAttr attr, GXAttrType* type);
void GXClearVtxDesc(void);
void GXSetVtxAttrFmt(GXVtxFmt fmt, GXAttr attr, GXCompCnt count, GXCompType type, u8 frac);
void GXSetVtxAttrFmtv(GXVtxFmt fmt, const GXVtxAttrFmtList* list);
void GXGetVtxAttrFmt(GXVtxFmt fmt, GXAttr attr, GXCompCnt* count, GXCompType* type, u8* frac);
void GXSetArray(GXAttr attr, const void* base, u8 stride);
void GXInvalidateVtxCache(void);
void GXSetTexCoordGen2(GXTexCoordID coord, GXTexGenType func, GXTexGenSrc src, u32 mtx, GXBool normalize, u32 postMtx);

static inline void GXSetTexCoordGen(GXTexCoordID coord, GXTexGenType type, GXTexGenSrc source, u32 matrix) {
    GXSetTexCoordGen2(coord, type, source, matrix, GX_FALSE, GX_PTIDENTITY);
}
void GXSetNumTexGens(u8 count);

// GXMisc.c
void GXSetMisc(GXMiscToken token, u32 value);
void GXFlush(void);
void GXAbortFrame(void);
void GXSetDrawDone(void);
void GXWaitDrawDone(void);
void GXDrawDone(void);
void GXPixModeSync(void);
void GXPokeAlphaMode(GXCompare func, u8 threshold);
void GXPokeAlphaRead(GXAlphaReadMode mode);
void GXPokeAlphaUpdate(GXBool enable);
void GXPokeBlendMode(GXBlendMode type, GXBlendFactor src, GXBlendFactor dst, GXLogicOp op);
void GXPokeColorUpdate(GXBool enable);
void GXPokeDstAlpha(GXBool enable, u8 alpha);
void GXPokeDither(GXBool enable);
void GXPokeZMode(GXBool compare, GXCompare func, GXBool update);
GXDrawSyncCallback GXSetDrawSyncCallback(GXDrawSyncCallback callback);
GXDrawDoneCallback GXSetDrawDoneCallback(GXDrawDoneCallback callback);

// GXGeometry.c
void GXBegin(GXPrimitive type, GXVtxFmt fmt, u16 vertexCount);
void GXSetLineWidth(u8 width, GXTexOffset offset);
void GXSetPointSize(u8 size, GXTexOffset offset);
void GXEnableTexOffsets(GXTexCoordID coord, GXBool line, GXBool point);
void GXSetCullMode(GXCullMode mode);
void GXSetCoPlanar(GXBool enable);

// GXFrameBuf.c
void GXSetDispCopySrc(u16 left, u16 top, u16 width, u16 height);
void GXSetTexCopySrc(u16 left, u16 top, u16 width, u16 height);
void GXSetDispCopyDst(u16 width, u16 height);
void GXSetTexCopyDst(u16 width, u16 height, GXTexFmt fmt, GXBool mipmap);
void GXSetDispCopyFrame2Field(GXCopyMode mode);
void GXSetCopyClamp(GXFBClamp clamp);
f32 GXGetYScaleFactor(u16 efbHeight, u16 xfbHeight);
u32 GXSetDispCopyYScale(f32 scale);
void GXSetCopyClear(GXColor color, u32 depth);
void GXSetCopyFilter(GXBool antialias, const u8 samples[12][2], GXBool useFilter, const u8 filter[7]);
void GXSetDispCopyGamma(GXGamma gamma);
void GXCopyDisp(void* dst, GXBool clear);
void GXCopyTex(void* dst, GXBool clear);
void GXClearBoundingBox(void);

// GXLight.c
void GXInitLightAttn(GXLightObj* light, f32 a0, f32 a1, f32 a2, f32 k0, f32 k1, f32 k2);
void GXInitLightAttnA(GXLightObj* light, f32 a0, f32 a1, f32 a2);
void GXInitLightAttnK(GXLightObj* light, f32 k0, f32 k1, f32 k2);
void GXInitLightSpot(GXLightObj* light, f32 cutoff, GXSpotFn func);
void GXInitLightDistAttn(GXLightObj* light, f32 refDist, f32 refBrightness, GXDistAttnFn func);
void GXInitLightPos(GXLightObj* light, f32 x, f32 y, f32 z);
void GXGetLightPos(const GXLightObj* light, f32* x, f32* y, f32* z);
void GXInitLightDir(GXLightObj* light, f32 x, f32 y, f32 z);
void GXGetLightDir(const GXLightObj* light, f32* x, f32* y, f32* z);
void GXInitSpecularDir(GXLightObj* light, f32 x, f32 y, f32 z);
void GXInitLightColor(GXLightObj* light, GXColor color);
void GXLoadLightObjImm(const GXLightObj* light, GXLightID id);
void GXSetChanAmbColor(GXChannelID chan, GXColor color);
void GXSetChanMatColor(GXChannelID chan, GXColor color);
void GXSetNumChans(u8 count);
void GXSetChanCtrl(GXChannelID chan, GXBool enable, GXColorSrc ambSrc, GXColorSrc matSrc, u32 lights,
                   GXDiffuseFn diffuse, GXAttnFn attenuation);

// GXTexture.c
u32 GXGetTexBufferSize(u16 width, u16 height, u32 fmt, GXBool mipmap, u8 maxLod);
void GXInitTexObj(GXTexObj* obj, void* image, u16 width, u16 height, GXTexFmt fmt, GXTexWrapMode wrapS,
                  GXTexWrapMode wrapT, GXBool mipmap);
void GXInitTexObjCI(GXTexObj* obj, void* image, u16 width, u16 height, GXCITexFmt fmt, GXTexWrapMode wrapS,
                    GXTexWrapMode wrapT, GXBool mipmap, u32 tlut);
void GXInitTexObjLOD(GXTexObj* obj, GXTexFilter minFilter, GXTexFilter magFilter, f32 minLod, f32 maxLod, f32 lodBias,
                     GXBool biasClamp, GXBool edgeLod, GXAnisotropy aniso);
void GXInitTexObjWrapMode(GXTexObj* obj, GXTexWrapMode wrapS, GXTexWrapMode wrapT);
void GXInitTexObjTlut(GXTexObj* obj, u32 tlut);
void GXInitTexObjFilter(GXTexObj* obj, GXTexFilter minFilter, GXTexFilter magFilter);
void GXInitTexObjUserData(GXTexObj* obj, void* userData);
void* GXGetTexObjUserData(const GXTexObj* obj);
void GXGetTexObjAll(const GXTexObj* obj, void** image, u16* width, u16* height, GXTexFmt* fmt, GXTexWrapMode* wrapS,
                    GXTexWrapMode* wrapT, GXBool* mipmap);
u16 GXGetTexObjWidth(const GXTexObj* obj);
u16 GXGetTexObjHeight(const GXTexObj* obj);
GXTexFmt GXGetTexObjFmt(const GXTexObj* obj);
GXTexWrapMode GXGetTexObjWrapS(const GXTexObj* obj);
GXTexWrapMode GXGetTexObjWrapT(const GXTexObj* obj);
GXBool GXGetTexObjMipMap(const GXTexObj* obj);
void GXGetTexObjLODAll(const GXTexObj* obj, GXTexFilter* minFilter, GXTexFilter* magFilter, f32* minLod, f32* maxLod,
                       f32* lodBias, GXBool* biasClamp, GXBool* edgeLod, GXAnisotropy* aniso);
u32 GXGetTexObjTlut(const GXTexObj* obj);
void GXLoadTexObjPreLoaded(const GXTexObj* obj, const GXTexRegion* region, GXTexMapID id);
void GXLoadTexObj(const GXTexObj* obj, GXTexMapID id);
void GXInitTlutObj(GXTlutObj* obj, void* lut, GXTlutFmt fmt, u16 entryCount);
void GXLoadTlut(const GXTlutObj* obj, u32 tlut);
void GXInitTexCacheRegion(GXTexRegion* region, GXBool mipmap32b, u32 tmemEven, GXTexCacheSize sizeEven, u32 tmemOdd,
                          GXTexCacheSize sizeOdd);
void GXInitTlutRegion(GXTlutRegion* region, u32 tmem, GXTlutSize size);
void GXInvalidateTexAll(void);
GXTexRegionCallback GXSetTexRegionCallback(GXTexRegionCallback callback);
GXTlutRegionCallback GXSetTlutRegionCallback(GXTlutRegionCallback callback);

// GXBump.c
void GXSetTevIndirect(GXTevStageID stage, GXIndTexStageID indStage, GXIndTexFormat fmt, GXIndTexBiasSel bias,
                      GXIndTexMtxID mtx, GXIndTexWrap wrapS, GXIndTexWrap wrapT, GXBool addPrev, GXBool unmodifiedLod,
                      GXIndTexAlphaSel alpha);
void GXSetIndTexMtx(GXIndTexMtxID id, const f32 mtx[2][3], s8 scaleExp);
void GXSetIndTexCoordScale(GXIndTexStageID stage, GXIndTexScale scaleS, GXIndTexScale scaleT);
void GXSetIndTexOrder(GXIndTexStageID stage, GXTexCoordID coord, GXTexMapID map);
void GXSetNumIndStages(u8 count);
void GXSetTevDirect(GXTevStageID stage);

// GXTev.c
void GXSetTevOp(GXTevStageID stage, GXTevMode mode);
void GXSetTevColorIn(GXTevStageID stage, GXTevColorArg a, GXTevColorArg b, GXTevColorArg c, GXTevColorArg d);
void GXSetTevAlphaIn(GXTevStageID stage, GXTevAlphaArg a, GXTevAlphaArg b, GXTevAlphaArg c, GXTevAlphaArg d);
void GXSetTevColorOp(GXTevStageID stage, GXTevOp op, GXTevBias bias, GXTevScale scale, GXBool clamp, GXTevRegID out);
void GXSetTevAlphaOp(GXTevStageID stage, GXTevOp op, GXTevBias bias, GXTevScale scale, GXBool clamp, GXTevRegID out);
void GXSetTevColor(GXTevRegID id, GXColor color);
void GXSetTevColorS10(GXTevRegID id, GXColorS10 color);
void GXSetTevKColor(GXTevKColorID id, GXColor color);
void GXSetTevKColorSel(GXTevStageID stage, GXTevKColorSel sel);
void GXSetTevKAlphaSel(GXTevStageID stage, GXTevKAlphaSel sel);
void GXSetTevSwapMode(GXTevStageID stage, GXTevSwapSel rasSel, GXTevSwapSel texSel);
void GXSetTevSwapModeTable(GXTevSwapSel table, GXTevColorChan red, GXTevColorChan green, GXTevColorChan blue,
                           GXTevColorChan alpha);
void GXSetAlphaCompare(GXCompare comp0, u8 ref0, GXAlphaOp op, GXCompare comp1, u8 ref1);
void GXSetZTexture(GXZTexOp op, GXTexFmt fmt, u32 bias);
void GXSetTevOrder(GXTevStageID stage, GXTexCoordID coord, GXTexMapID map, GXChannelID color);
void GXSetNumTevStages(u8 count);

// GXPixel.c
void GXSetFog(GXFogType type, f32 startZ, f32 endZ, f32 nearZ, f32 farZ, GXColor color);
void GXInitFogAdjTable(GXFogAdjTable* table, u16 width, const f32 proj[4][4]);
void GXSetFogRangeAdj(GXBool enable, u16 center, const GXFogAdjTable* table);
void GXSetBlendMode(GXBlendMode type, GXBlendFactor src, GXBlendFactor dst, GXLogicOp op);
void GXSetColorUpdate(GXBool enable);
void GXSetAlphaUpdate(GXBool enable);
void GXSetZMode(GXBool compare, GXCompare func, GXBool update);
void GXSetZCompLoc(GXBool beforeTexture);
void GXSetPixelFmt(GXPixelFmt pixelFmt, GXZFmt16 depthFmt);
void GXSetDither(GXBool enable);
void GXSetDstAlpha(GXBool enable, u8 alpha);
void GXSetFieldMask(GXBool odd, GXBool even);
void GXSetFieldMode(GXBool fieldMode, GXBool halfAspect);

// GXDisplayList.c
void GXCallDisplayList(const void* list, u32 size);

// GXTransform.c
#define GX_PROJECTION_SZ 7 // The type and 6 values

void GXSetProjection(const f32 mtx[4][4], GXProjectionType type);
void GXSetProjectionv(const f32* values);
void GXGetProjectionv(f32* values);
void GXLoadPosMtxImm(const f32 mtx[3][4], u32 id);
void GXLoadPosMtxIndx(u16 index, u32 id);
void GXLoadNrmMtxImm(const f32 mtx[3][4], u32 id);
void GXLoadNrmMtxIndx3x3(u16 index, u32 id);
void GXSetCurrentMtx(u32 id);
void GXLoadTexMtxImm(const f32 mtx[3][4], u32 id, GXTexMtxType type);
void GXProject(f32 x, f32 y, f32 z, const f32 view[3][4], const f32* projection, const f32* viewport, f32* screenX,
               f32* screenY, f32* screenZ);
void GXSetViewportJitter(f32 left, f32 top, f32 width, f32 height, f32 nearZ, f32 farZ, u32 field);
void GXSetViewport(f32 left, f32 top, f32 width, f32 height, f32 nearZ, f32 farZ);
void GXSetScissor(u32 left, u32 top, u32 width, u32 height);
void GXSetScissorBoxOffset(s32 x, s32 y);
void GXSetClipMode(GXClipMode mode);

// GXPerf.c
void GXSetGPMetric(GXPerf0 perf0, GXPerf1 perf1);
void GXClearGPMetric(void);

#ifdef __cplusplus
}
#endif

#endif
