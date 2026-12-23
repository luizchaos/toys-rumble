#include "revolution/gx/GXInternal.h"
#include <string.h>

// Register numbers of the eight texture maps. The second four are apart from the first ones.

#define TX_ID(id, map) ((map) < 4 ? (id) + (map) : (id) + 0x20 + (map) - 4)

#define BP_TEX_MODE0 0x80
#define BP_TEX_MODE1 0x84
#define BP_TEX_IMAGE0 0x88
#define BP_TEX_IMAGE1 0x8C
#define BP_TEX_IMAGE2 0x90
#define BP_TEX_IMAGE3 0x94
#define BP_TEX_TLUT 0x98

#define TX_IDS(id)                                                                                                     \
    { TX_ID(id, 0), TX_ID(id, 1), TX_ID(id, 2), TX_ID(id, 3), TX_ID(id, 4), TX_ID(id, 5), TX_ID(id, 6), TX_ID(id, 7) }

static u8 mode0Ids[8] = TX_IDS(BP_TEX_MODE0);
static u8 mode1Ids[8] = TX_IDS(BP_TEX_MODE1);
static u8 image0Ids[8] = TX_IDS(BP_TEX_IMAGE0);
static u8 image1Ids[8] = TX_IDS(BP_TEX_IMAGE1);
static u8 image2Ids[8] = TX_IDS(BP_TEX_IMAGE2);
static u8 image3Ids[8] = TX_IDS(BP_TEX_IMAGE3);
static u8 tlutIds[8] = TX_IDS(BP_TEX_TLUT);

// In the hardware bit 2 of the filter is the linear one, and the low bits are the filter between levels.
static u8 filterToHw[] = {0, 4, 1, 5, 2, 6};
static u8 filterFromHw[] = {
    GX_NEAR, GX_NEAR_MIP_NEAR, GX_NEAR_MIP_LIN, 0, GX_LINEAR, GX_LIN_MIP_NEAR, GX_LIN_MIP_LIN, 0,
};

// Log2 of the width and height of a tile, in texels
static void __GXGetTexTileShift(GXTexFmt fmt, u32* rowShift, u32* colShift) {
    switch (fmt) {
        case GX_TF_C4:
        case GX_TF_I4:
        case GX_TF_CMPR:
        case GX_CTF_R4:
        case GX_CTF_Z4:
            *rowShift = 3;
            *colShift = 3;
            break;
        case GX_TF_C8:
        case GX_TF_I8:
        case GX_TF_IA4:
        case GX_TF_A8:
        case GX_TF_Z8:
        case GX_CTF_RA4:
        case GX_CTF_R8:
        case GX_CTF_G8:
        case GX_CTF_B8:
        case GX_CTF_Z8M:
        case GX_CTF_Z8L:
            *rowShift = 3;
            *colShift = 2;
            break;
        case GX_TF_C14X2:
        case GX_TF_IA8:
        case GX_TF_RGB565:
        case GX_TF_RGB5A3:
        case GX_TF_RGBA8:
        case GX_TF_Z16:
        case GX_TF_Z24X8:
        case GX_CTF_RA8:
        case GX_CTF_RG8:
        case GX_CTF_GB8:
        case GX_CTF_Z16L:
            *rowShift = 2;
            *colShift = 2;
            break;
        default:
            *rowShift = *colShift = 0;
            break;
    }
}

#define TILE_COUNT(size, shift) (((size) + (1 << (shift)) - 1) >> (shift))

u32 GXGetTexBufferSize(u16 width, u16 height, u32 fmt, GXBool mipmap, u8 maxLod) {
    u32 rowShift;
    u32 colShift;
    u32 tileSize;
    u32 size;
    u32 rowTiles;
    u32 colTiles;
    u32 level;

    __GXGetTexTileShift((GXTexFmt)fmt, &rowShift, &colShift);
    if (fmt == GX_TF_RGBA8 || fmt == GX_TF_Z24X8) {
        tileSize = 64;
    } else {
        tileSize = 32;
    }

    if (mipmap == GX_TRUE) {
        size = 0;
        for (level = 0; level < maxLod; level++) {
            rowTiles = TILE_COUNT(width, rowShift);
            colTiles = TILE_COUNT(height, colShift);
            size += rowTiles * colTiles * tileSize;
            if (width == 1 && height == 1) {
                break;
            }
            width = width > 1 ? width >> 1 : 1;
            height = height > 1 ? height >> 1 : 1;
        }
    } else {
        rowTiles = TILE_COUNT(width, rowShift);
        colTiles = TILE_COUNT(height, colShift);
        size = rowTiles * colTiles * tileSize;
    }
    return size;
}

void __GetImageTileCount(GXTexFmt fmt, u16 width, u16 height, u32* rowTiles, u32* colTiles, u32* planes) {
    u32 rowShift;
    u32 colShift;

    __GXGetTexTileShift(fmt, &rowShift, &colShift);
    if (width == 0) {
        width = 1;
    }
    if (height == 0) {
        height = 1;
    }
    *rowTiles = TILE_COUNT(width, rowShift);
    *colTiles = TILE_COUNT(height, colShift);
    *planes = fmt == GX_TF_RGBA8 || fmt == GX_TF_Z24X8 ? 2 : 1;
}

void GXInitTexObj(GXTexObj* obj, void* image, u16 width, u16 height, GXTexFmt fmt, GXTexWrapMode wrapS,
                  GXTexWrapMode wrapT, GXBool mipmap) {
    u32 base;
    u32 maxLod;
    u16 rowShift;
    u16 colShift;
    u32 rowTiles;
    u32 colTiles;
    GXTexObjData* data = (GXTexObjData*)obj;

    memset(data, 0, sizeof(GXTexObjData));
    GX_SET(data->mode0, TEXMODE0_WRAP_S, wrapS);
    GX_SET(data->mode0, TEXMODE0_WRAP_T, wrapT);
    GX_SET(data->mode0, TEXMODE0_MAG_FILTER, 1);

    if (mipmap) {
        u8 lod;

        data->flags |= GX_TEXOBJ_MIPMAP;
        if (fmt == GX_TF_C4 || fmt == GX_TF_C8 || fmt == GX_TF_C14X2) {
            GX_SET(data->mode0, TEXMODE0_MIN_FILTER, 5);
        } else {
            GX_SET(data->mode0, TEXMODE0_MIN_FILTER, 6);
        }

        if (width > height) {
            maxLod = 31 - __cntlzw(width);
        } else {
            maxLod = 31 - __cntlzw(height);
        }
        lod = maxLod * 16.0f;
        GX_SET(data->mode1, TEXMODE1_MAX_LOD, lod);
    } else {
        GX_SET(data->mode0, TEXMODE0_MIN_FILTER, 4);
    }

    data->fmt = fmt;
    GX_SET(data->image0, TEXIMAGE0_WIDTH, width - 1);
    GX_SET(data->image0, TEXIMAGE0_HEIGHT, height - 1);
    GX_SET(data->image0, TEXIMAGE0_FORMAT, fmt & 0xF);
    base = GX_PHYSICAL(image) >> 5;
    GX_SET(data->image3, TEXIMAGE3_BASE, base);

    switch (fmt & 0xF) {
        case GX_TF_I4:
        case GX_TF_C4:
            data->blockFmt = 1;
            rowShift = 3;
            colShift = 3;
            break;
        case GX_TF_I8:
        case GX_TF_IA4:
        case GX_TF_C8:
            data->blockFmt = 2;
            rowShift = 3;
            colShift = 2;
            break;
        case GX_TF_IA8:
        case GX_TF_C14X2:
        case GX_TF_RGB565:
        case GX_TF_RGB5A3:
            data->blockFmt = 2;
            rowShift = 2;
            colShift = 2;
            break;
        case GX_TF_RGBA8:
            data->blockFmt = 3;
            rowShift = 2;
            colShift = 2;
            break;
        case GX_TF_CMPR:
            data->blockFmt = 0;
            rowShift = 3;
            colShift = 3;
            break;
        default:
            data->blockFmt = 2;
            rowShift = 2;
            colShift = 2;
            break;
    }

    rowTiles = (u32)TILE_COUNT(width, rowShift);
    colTiles = (u32)TILE_COUNT(height, colShift);
    data->blockCount = (rowTiles * colTiles) & 0x7FFF;
    data->flags |= GX_TEXOBJ_NO_TLUT;
}

void GXInitTexObjCI(GXTexObj* obj, void* image, u16 width, u16 height, GXCITexFmt fmt, GXTexWrapMode wrapS,
                    GXTexWrapMode wrapT, GXBool mipmap, u32 tlut) {
    GXTexObjData* data = (GXTexObjData*)obj;
    GXInitTexObj(obj, image, width, height, (GXTexFmt)fmt, wrapS, wrapT, mipmap);
    data->flags &= ~GX_TEXOBJ_NO_TLUT;
    data->tlut = tlut;
}

void GXInitTexObjLOD(GXTexObj* obj, GXTexFilter minFilter, GXTexFilter magFilter, f32 minLod, f32 maxLod, f32 lodBias,
                     GXBool biasClamp, GXBool edgeLod, GXAnisotropy aniso) {
    u8 bias;
    u8 lodMin;
    u8 lodMax;
    GXTexObjData* data = (GXTexObjData*)obj;

    if (lodBias < -4.0f) {
        lodBias = -4.0f;
    } else if (lodBias >= 4.0f) {
        lodBias = 3.99f;
    }
    bias = (s8)(lodBias * 32.0f);
    GX_SET(data->mode0, TEXMODE0_LOD_BIAS, bias);
    GX_SET(data->mode0, TEXMODE0_MAG_FILTER, magFilter == GX_LINEAR ? 1 : 0);
    GX_SET(data->mode0, TEXMODE0_MIN_FILTER, filterToHw[minFilter]);
    GX_SET(data->mode0, TEXMODE0_NO_EDGE_LOD, edgeLod ? 0 : 1);
    GX_SET(data->mode0, TEXMODE0_ROUND, 0);
    GX_SET(data->mode0, TEXMODE0_FIELD_PREDICT, 0);
    GX_SET(data->mode0, TEXMODE0_ANISOTROPY, aniso);
    GX_SET(data->mode0, TEXMODE0_BIAS_CLAMP, biasClamp);

    if (minLod < 0) {
        minLod = 0;
    } else if (minLod > 10.0f) {
        minLod = 10.0f;
    }
    lodMin = minLod * 16.0f;
    if (maxLod < 0) {
        maxLod = 0;
    } else if (maxLod > 10.0f) {
        maxLod = 10.0f;
    }
    lodMax = maxLod * 16.0f;
    GX_SET(data->mode1, TEXMODE1_MIN_LOD, lodMin);
    GX_SET(data->mode1, TEXMODE1_MAX_LOD, lodMax);
}

void GXInitTexObjWrapMode(GXTexObj* obj, GXTexWrapMode wrapS, GXTexWrapMode wrapT) {
    GXTexObjData* data = (GXTexObjData*)obj;
    GX_SET(data->mode0, TEXMODE0_WRAP_S, wrapS);
    GX_SET(data->mode0, TEXMODE0_WRAP_T, wrapT);
}

void GXInitTexObjTlut(GXTexObj* obj, u32 tlut) {
    GXTexObjData* data = (GXTexObjData*)obj;
    data->tlut = tlut;
}

void GXInitTexObjFilter(GXTexObj* obj, GXTexFilter minFilter, GXTexFilter magFilter) {
    GXTexObjData* data = (GXTexObjData*)obj;
    GX_SET(data->mode0, TEXMODE0_MAG_FILTER, magFilter == GX_LINEAR ? 1 : 0);
    GX_SET(data->mode0, TEXMODE0_MIN_FILTER, filterToHw[minFilter]);
}

void GXInitTexObjUserData(GXTexObj* obj, void* userData) {
    GXTexObjData* data = (GXTexObjData*)obj;
    data->userData = userData;
}

void* GXGetTexObjUserData(const GXTexObj* obj) {
    const GXTexObjData* data = (const GXTexObjData*)obj;
    return data->userData;
}

void GXGetTexObjAll(const GXTexObj* obj, void** image, u16* width, u16* height, GXTexFmt* fmt, GXTexWrapMode* wrapS,
                    GXTexWrapMode* wrapT, GXBool* mipmap) {
    const GXTexObjData* data = (const GXTexObjData*)obj;
    *image = (void*)(GX_GET(data->image3, TEXIMAGE3_BASE) << 5);
    *width = GX_GET(data->image0, TEXIMAGE0_WIDTH) + 1;
    *height = GX_GET(data->image0, TEXIMAGE0_HEIGHT) + 1;
    *fmt = data->fmt;
    *wrapS = (GXTexWrapMode)GX_GET(data->mode0, TEXMODE0_WRAP_S);
    *wrapT = (GXTexWrapMode)GX_GET(data->mode0, TEXMODE0_WRAP_T);
    *mipmap = (data->flags & GX_TEXOBJ_MIPMAP) == GX_TEXOBJ_MIPMAP;
}

u16 GXGetTexObjWidth(const GXTexObj* obj) {
    const GXTexObjData* data = (const GXTexObjData*)obj;
    return GX_GET(data->image0, TEXIMAGE0_WIDTH) + 1;
}

u16 GXGetTexObjHeight(const GXTexObj* obj) {
    const GXTexObjData* data = (const GXTexObjData*)obj;
    return GX_GET(data->image0, TEXIMAGE0_HEIGHT) + 1;
}

GXTexFmt GXGetTexObjFmt(const GXTexObj* obj) {
    const GXTexObjData* data = (const GXTexObjData*)obj;
    return data->fmt;
}

GXTexWrapMode GXGetTexObjWrapS(const GXTexObj* obj) {
    const GXTexObjData* data = (const GXTexObjData*)obj;
    return (GXTexWrapMode)GX_GET(data->mode0, TEXMODE0_WRAP_S);
}

GXTexWrapMode GXGetTexObjWrapT(const GXTexObj* obj) {
    const GXTexObjData* data = (const GXTexObjData*)obj;
    return (GXTexWrapMode)GX_GET(data->mode0, TEXMODE0_WRAP_T);
}

GXBool GXGetTexObjMipMap(const GXTexObj* obj) {
    const GXTexObjData* data = (const GXTexObjData*)obj;
    return (data->flags & GX_TEXOBJ_MIPMAP) == GX_TEXOBJ_MIPMAP;
}

void GXGetTexObjLODAll(const GXTexObj* obj, GXTexFilter* minFilter, GXTexFilter* magFilter, f32* minLod, f32* maxLod,
                       f32* lodBias, GXBool* biasClamp, GXBool* edgeLod, GXAnisotropy* aniso) {
    s16 bias;
    const GXTexObjData* data = (const GXTexObjData*)obj;

    *minFilter = (GXTexFilter)filterFromHw[GX_GET(data->mode0, TEXMODE0_MIN_FILTER)];
    *magFilter = (GXTexFilter)GX_GET(data->mode0, TEXMODE0_MAG_FILTER);
    *minLod = GX_GET(data->mode1, TEXMODE1_MIN_LOD) / 16.0f;
    *maxLod = GX_GET(data->mode1, TEXMODE1_MAX_LOD) / 16.0f;
    bias = GX_GET(data->mode0, TEXMODE0_LOD_BIAS);
    *lodBias = (f32)(s8)bias / 32.0f;
    *biasClamp = GX_GET(data->mode0, TEXMODE0_BIAS_CLAMP);
    *edgeLod = !GX_GET(data->mode0, TEXMODE0_NO_EDGE_LOD);
    *aniso = (GXAnisotropy)GX_GET(data->mode0, TEXMODE0_ANISOTROPY);
}

u32 GXGetTexObjTlut(const GXTexObj* obj) {
    const GXTexObjData* data = (const GXTexObjData*)obj;
    return data->tlut;
}

void GXLoadTexObjPreLoaded(const GXTexObj* obj, const GXTexRegion* region, GXTexMapID id) {
    GXTlutRegionData* tlutRegion;
    GXTexObjData* data = (GXTexObjData*)obj;
    GXTexRegionData* cache = (GXTexRegionData*)region;

    GX_SET(data->mode0, BP_ID, mode0Ids[id]);
    GX_SET(data->mode1, BP_ID, mode1Ids[id]);
    GX_SET(data->image0, BP_ID, image0Ids[id]);
    GX_SET(cache->image1, BP_ID, image1Ids[id]);
    GX_SET(cache->image2, BP_ID, image2Ids[id]);
    GX_SET(data->image3, BP_ID, image3Ids[id]);
    GX_LOAD_BP(data->mode0);
    GX_LOAD_BP(data->mode1);
    GX_LOAD_BP(data->image0);
    GX_LOAD_BP(cache->image1);
    GX_LOAD_BP(cache->image2);
    GX_LOAD_BP(data->image3);

    if (!(data->flags & GX_TEXOBJ_NO_TLUT)) {
        tlutRegion = (GXTlutRegionData*)gx->tlutRegionCallback(data->tlut);
        GX_SET(tlutRegion->obj.tlut, BP_ID, tlutIds[id]);
        GX_LOAD_BP(tlutRegion->obj.tlut);
    }

    gx->texImage0[id] = data->image0;
    gx->texMode0[id] = data->mode0;
    gx->dirtyState |= GX_DIRTY_TEX_SCALE;
    GX_SENT_BP();
}

void GXLoadTexObj(const GXTexObj* obj, GXTexMapID id) {
    GXTexRegion* region = gx->texRegionCallback(obj, id);
    GXLoadTexObjPreLoaded(obj, region, id);
}

void GXInitTlutObj(GXTlutObj* obj, void* lut, GXTlutFmt fmt, u16 entryCount) {
    GXTlutObjData* data = (GXTlutObjData*)obj;
    data->tlut = 0;
    GX_SET(data->tlut, TEXTLUT_FORMAT, fmt);
    GX_SET(data->source, TLUTSRC_BASE, GX_PHYSICAL(lut) >> 5);
    GX_SET(data->source, BP_ID, BP_TLUT_SRC);
    data->entryCount = entryCount;
}

void GXLoadTlut(const GXTlutObj* obj, u32 tlut) {
    GXTlutRegionData* region;
    u32 tmem;
    GXTlutObjData* data = (GXTlutObjData*)obj;

    region = (GXTlutRegionData*)gx->tlutRegionCallback(tlut);
    __GXFlushTextureState();
    GX_LOAD_BP(data->source);
    GX_LOAD_BP(region->destination);
    __GXFlushTextureState();

    tmem = GX_GET(region->destination, TLUTDST_TMEM);
    GX_SET(data->tlut, TEXTLUT_TMEM, tmem);
    region->obj = *data;
}

#define TMEM_UNIT 32

void GXInitTexCacheRegion(GXTexRegion* region, GXBool mipmap32b, u32 tmemEven, GXTexCacheSize sizeEven, u32 tmemOdd,
                          GXTexCacheSize sizeOdd) {
    u32 sizeLog2;
    GXTexRegionData* data = (GXTexRegionData*)region;

    switch (sizeEven) {
        case GX_TEXCACHE_32K:
            sizeLog2 = 3;
            break;
        case GX_TEXCACHE_128K:
            sizeLog2 = 4;
            break;
        case GX_TEXCACHE_512K:
            sizeLog2 = 5;
            break;
        default:
            break;
    }
    data->image1 = 0;
    GX_SET(data->image1, TEXCACHE_TMEM, tmemEven / TMEM_UNIT);
    GX_SET(data->image1, TEXCACHE_WIDTH, sizeLog2);
    GX_SET(data->image1, TEXCACHE_HEIGHT, sizeLog2);
    GX_SET(data->image1, TEXCACHE_PRELOADED, 0);

    switch (sizeOdd) {
        case GX_TEXCACHE_32K:
            sizeLog2 = 3;
            break;
        case GX_TEXCACHE_128K:
            sizeLog2 = 4;
            break;
        case GX_TEXCACHE_512K:
            sizeLog2 = 5;
            break;
        case GX_TEXCACHE_NONE:
            sizeLog2 = 0;
            break;
        default:
            break;
    }
    data->image2 = 0;
    GX_SET(data->image2, TEXCACHE_TMEM, tmemOdd / TMEM_UNIT);
    GX_SET(data->image2, TEXCACHE_WIDTH, sizeLog2);
    GX_SET(data->image2, TEXCACHE_HEIGHT, sizeLog2);
    data->mipmap32b = mipmap32b;
    data->cached = GX_TRUE;
}

// Lookup tables only fit in the high half of the texture memory.
void GXInitTlutRegion(GXTlutRegion* region, u32 tmem, GXTlutSize size) {
    GXTlutRegionData* data = (GXTlutRegionData*)region;
    data->destination = 0;
    tmem -= 0x80000;
    GX_SET(data->destination, TLUTDST_TMEM, tmem >> 9);
    GX_SET(data->destination, TLUTDST_COUNT, size);
    GX_SET(data->destination, BP_ID, BP_TLUT_DST);
}

void GXInvalidateTexAll(void) {
    u32 low = GX_BITS(TEXINVAL_TMEM, 0) | GX_BITS(TEXINVAL_COUNT, 8) | GX_BITS(BP_ID, BP_TEX_INVALIDATE);
    u32 high = GX_BITS(TEXINVAL_TMEM, 0x100) | GX_BITS(TEXINVAL_COUNT, 8) | GX_BITS(BP_ID, BP_TEX_INVALIDATE);

    __GXFlushTextureState();
    GX_LOAD_BP(low);
    GX_LOAD_BP(high);
    __GXFlushTextureState();
}

GXTexRegionCallback GXSetTexRegionCallback(GXTexRegionCallback callback) {
    GXTexRegionCallback previous = gx->texRegionCallback;
    gx->texRegionCallback = callback;
    return previous;
}

GXTlutRegionCallback GXSetTlutRegionCallback(GXTlutRegionCallback callback) {
    GXTlutRegionCallback previous = gx->tlutRegionCallback;
    gx->tlutRegionCallback = callback;
    return previous;
}

// The rasterizer multiplies the coordinates by the size of the texture that uses them.
__declspec(noinline) void __SetSURegs(u32 map, u32 coord) {
    u32 width;
    u32 height;
    GXBool repeatS;
    GXBool repeatT;

    width = GX_GET(gx->texImage0[map], TEXIMAGE0_WIDTH);
    height = GX_GET(gx->texImage0[map], TEXIMAGE0_HEIGHT);
    GX_SET(gx->coordScaleS[coord], COORDSCALE_SIZE, width);
    GX_SET(gx->coordScaleT[coord], COORDSCALE_SIZE, height);
    repeatS = GX_GET(gx->texMode0[map], TEXMODE0_WRAP_S) == GX_REPEAT;
    repeatT = GX_GET(gx->texMode0[map], TEXMODE0_WRAP_T) == GX_REPEAT;
    GX_SET(gx->coordScaleS[coord], COORDSCALE_REPEAT, repeatS);
    GX_SET(gx->coordScaleT[coord], COORDSCALE_REPEAT, repeatT);
    GX_LOAD_BP(gx->coordScaleS[coord]);
    GX_LOAD_BP(gx->coordScaleT[coord]);
    GX_SENT_BP();
}

void __GXSetSUTexRegs(void) {
    u32 stageCount;
    u32 indStageCount;
    u32 i;
    u32 rawMap;
    u32 map;
    u32 coord;
    u32* order;

    if (gx->manualCoordScale == 0xFF) {
        return;
    }
    stageCount = GX_GET(gx->genMode, GENMODE_NUM_TEV_STAGES) + 1;
    indStageCount = GX_GET(gx->genMode, GENMODE_NUM_IND_STAGES);

    for (i = 0; i < indStageCount; i++) {
        switch (i) {
            case GX_INDTEXSTAGE0:
                map = GX_GET(gx->indOrder, INDORDER_MAP0);
                coord = GX_GET(gx->indOrder, INDORDER_COORD0);
                break;
            case GX_INDTEXSTAGE1:
                map = GX_GET(gx->indOrder, INDORDER_MAP1);
                coord = GX_GET(gx->indOrder, INDORDER_COORD1);
                break;
            case GX_INDTEXSTAGE2:
                map = GX_GET(gx->indOrder, INDORDER_MAP2);
                coord = GX_GET(gx->indOrder, INDORDER_COORD2);
                break;
            case GX_INDTEXSTAGE3:
                map = GX_GET(gx->indOrder, INDORDER_MAP3);
                coord = GX_GET(gx->indOrder, INDORDER_COORD3);
                break;
        }
        if (!(gx->manualCoordScale & (1 << coord))) {
            __SetSURegs(map, coord);
        }
    }

    for (i = 0; i < stageCount; i++) {
        order = &gx->tevOrder[i / 2];
        rawMap = gx->texMap[i];
        map = rawMap & ~GX_TEX_DISABLE;
        if (i & 1) {
            coord = GX_GET(*order, TEVORDER_COORD1);
        } else {
            coord = GX_GET(*order, TEVORDER_COORD0);
        }
        if (map != GX_TEXMAP_NULL && !(gx->manualCoordScale & (1 << coord)) && (gx->tevCoordEnable & (1 << i))) {
            __SetSURegs(map, coord);
        }
    }
}

// Shares the texture memory out among the eight maps, 32 KB for the even and 32 KB for the odd mipmap levels.
#define CACHE_32K(tmem)                                                                                                \
    (GX_BITS(TEXCACHE_TMEM, (tmem) / TMEM_UNIT) | GX_BITS(TEXCACHE_WIDTH, 3) | GX_BITS(TEXCACHE_HEIGHT, 3))
#define SET_MAP_CACHE(map, even, odd)                                                                                  \
    do {                                                                                                               \
        GX_LOAD_BP(CACHE_32K(even) | GX_BITS(BP_ID, TX_ID(BP_TEX_IMAGE1, map)));                                       \
        GX_LOAD_BP(CACHE_32K(odd) | GX_BITS(BP_ID, TX_ID(BP_TEX_IMAGE2, map)));                                        \
    } while (0)

void __GXSetTmemConfig(u32 config) {
    switch (config) {
        case 2:
            SET_MAP_CACHE(0, 0x00000, 0x80000);
            SET_MAP_CACHE(1, 0x10000, 0x90000);
            SET_MAP_CACHE(2, 0x20000, 0xA0000);
            SET_MAP_CACHE(3, 0x30000, 0xB0000);
            SET_MAP_CACHE(4, 0x40000, 0x88000);
            SET_MAP_CACHE(5, 0x50000, 0x98000);
            SET_MAP_CACHE(6, 0x60000, 0xA8000);
            SET_MAP_CACHE(7, 0x70000, 0xB8000);
            break;
        case 1:
            SET_MAP_CACHE(0, 0x00000, 0x80000);
            SET_MAP_CACHE(1, 0x10000, 0x90000);
            SET_MAP_CACHE(2, 0x20000, 0xA0000);
            SET_MAP_CACHE(3, 0x30000, 0xB0000);
            SET_MAP_CACHE(4, 0x40000, 0xC0000);
            SET_MAP_CACHE(5, 0x50000, 0xD0000);
            SET_MAP_CACHE(6, 0x60000, 0xE0000);
            SET_MAP_CACHE(7, 0x70000, 0xF0000);
            break;
        default:
        case 0:
            SET_MAP_CACHE(0, 0x00000, 0x80000);
            SET_MAP_CACHE(1, 0x08000, 0x88000);
            SET_MAP_CACHE(2, 0x10000, 0x90000);
            SET_MAP_CACHE(3, 0x18000, 0x98000);
            SET_MAP_CACHE(4, 0x20000, 0xA0000);
            SET_MAP_CACHE(5, 0x28000, 0xA8000);
            SET_MAP_CACHE(6, 0x30000, 0xB0000);
            SET_MAP_CACHE(7, 0x38000, 0xB8000);
            break;
    }
}
