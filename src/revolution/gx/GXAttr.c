#include "revolution/gx/GXInternal.h"

// Tells the transform unit how many colors, normals and texture coordinates come with each vertex.
static inline void SendVtxSpec(void) {
    u32 colors;
    u32 normals;
    u32 textures;
    u32 reg;

    normals = gx->hasBinormal ? 2 : (gx->hasNormal ? 1 : 0);

    // Two bits for each one, and the highest that is present gives the count
    colors = __cntlzw(GX_GET(gx->vtxDescLo, VTXDESC_LO_CLR_ALL));
    colors = (33 - colors) >> 1;
    textures = __cntlzw(GX_GET(gx->vtxDescHi, VTXDESC_HI_TEX_ALL));
    textures = (33 - textures) >> 1;

    reg = GX_BITS(VTXSPEC_COLORS, colors) | GX_BITS(VTXSPEC_NORMALS, normals) | GX_BITS(VTXSPEC_TEXTURES, textures);
    GX_LOAD_XF(XF_REG_VTX_SPEC, reg);
    GX_SENT_XF();
}

static inline void SetVtxDescField(GXAttr attr, GXAttrType type) {
    switch (attr) {
        case GX_VA_PNMTXIDX:
            GX_SET(gx->vtxDescLo, VTXDESC_LO_PNMTX, type);
            break;
        case GX_VA_TEX0MTXIDX:
            GX_SET(gx->vtxDescLo, VTXDESC_LO_TEX0MTX, type);
            break;
        case GX_VA_TEX1MTXIDX:
            GX_SET(gx->vtxDescLo, VTXDESC_LO_TEX1MTX, type);
            break;
        case GX_VA_TEX2MTXIDX:
            GX_SET(gx->vtxDescLo, VTXDESC_LO_TEX2MTX, type);
            break;
        case GX_VA_TEX3MTXIDX:
            GX_SET(gx->vtxDescLo, VTXDESC_LO_TEX3MTX, type);
            break;
        case GX_VA_TEX4MTXIDX:
            GX_SET(gx->vtxDescLo, VTXDESC_LO_TEX4MTX, type);
            break;
        case GX_VA_TEX5MTXIDX:
            GX_SET(gx->vtxDescLo, VTXDESC_LO_TEX5MTX, type);
            break;
        case GX_VA_TEX6MTXIDX:
            GX_SET(gx->vtxDescLo, VTXDESC_LO_TEX6MTX, type);
            break;
        case GX_VA_TEX7MTXIDX:
            GX_SET(gx->vtxDescLo, VTXDESC_LO_TEX7MTX, type);
            break;
        case GX_VA_POS:
            GX_SET(gx->vtxDescLo, VTXDESC_LO_POS, type);
            break;
        case GX_VA_NRM:
            if (type != GX_NONE) {
                gx->hasNormal = GX_TRUE;
                gx->hasBinormal = GX_FALSE;
                gx->normalType = type;
            } else {
                gx->hasNormal = GX_FALSE;
            }
            break;
        case GX_VA_NBT:
            if (type != GX_NONE) {
                gx->hasBinormal = GX_TRUE;
                gx->hasNormal = GX_FALSE;
                gx->normalType = type;
            } else {
                gx->hasBinormal = GX_FALSE;
            }
            break;
        case GX_VA_CLR0:
            GX_SET(gx->vtxDescLo, VTXDESC_LO_CLR0, type);
            break;
        case GX_VA_CLR1:
            GX_SET(gx->vtxDescLo, VTXDESC_LO_CLR1, type);
            break;
        case GX_VA_TEX0:
            GX_SET(gx->vtxDescHi, VTXDESC_HI_TEX0, type);
            break;
        case GX_VA_TEX1:
            GX_SET(gx->vtxDescHi, VTXDESC_HI_TEX1, type);
            break;
        case GX_VA_TEX2:
            GX_SET(gx->vtxDescHi, VTXDESC_HI_TEX2, type);
            break;
        case GX_VA_TEX3:
            GX_SET(gx->vtxDescHi, VTXDESC_HI_TEX3, type);
            break;
        case GX_VA_TEX4:
            GX_SET(gx->vtxDescHi, VTXDESC_HI_TEX4, type);
            break;
        case GX_VA_TEX5:
            GX_SET(gx->vtxDescHi, VTXDESC_HI_TEX5, type);
            break;
        case GX_VA_TEX6:
            GX_SET(gx->vtxDescHi, VTXDESC_HI_TEX6, type);
            break;
        case GX_VA_TEX7:
            GX_SET(gx->vtxDescHi, VTXDESC_HI_TEX7, type);
            break;
        default:
            break;
    }
}

void GXSetVtxDesc(GXAttr attr, GXAttrType type) {
    SetVtxDescField(attr, type);
    if (gx->hasNormal || gx->hasBinormal) {
        GX_SET(gx->vtxDescLo, VTXDESC_LO_NRM, gx->normalType);
    } else {
        GX_SET(gx->vtxDescLo, VTXDESC_LO_NRM, GX_NONE);
    }
    gx->dirtyState |= GX_DIRTY_VTX_DESC;
}

void __GXSetVCD(void) {
    GX_LOAD_CP(CP_REG_VTX_DESC_LO, gx->vtxDescLo);
    GX_LOAD_CP(CP_REG_VTX_DESC_HI, gx->vtxDescHi);
    SendVtxSpec();
}

// Size of the largest vertex that the current descriptor can have, needed for the flush primitive.
void __GXCalculateVLim(void) {
    // Bytes by attribute type: none, direct, 8-bit index, 16-bit index
    static u8 colorSize[4] = {0, 4, 1, 2};
    static u8 texCoordSize[4] = {0, 8, 1, 2};
    static u8 vectorSize[4] = {0, 12, 1, 2};

    if (gx->flushVertexCount) {
        GXCompCnt normalCount;
        u32 size;
        u32 vectors;
        u32 lo;
        u32 hi;
        u32 fmt;

        lo = gx->vtxDescLo;
        hi = gx->vtxDescHi;
        fmt = gx->vtxFmtA[GX_VTXFMT0];
        normalCount = (GXCompCnt)GX_GET(fmt, VTXFMT_A_NRM_COUNT);

        size = GX_GET(lo, VTXDESC_LO_PNMTX);
        size += GX_GET(lo, VTXDESC_LO_TEX0MTX);
        size += GX_GET(lo, VTXDESC_LO_TEX1MTX);
        size += GX_GET(lo, VTXDESC_LO_TEX2MTX);
        size += GX_GET(lo, VTXDESC_LO_TEX3MTX);
        size += GX_GET(lo, VTXDESC_LO_TEX4MTX);
        size += GX_GET(lo, VTXDESC_LO_TEX5MTX);
        size += GX_GET(lo, VTXDESC_LO_TEX6MTX);
        size += GX_GET(lo, VTXDESC_LO_TEX7MTX);
        size += vectorSize[GX_GET(lo, VTXDESC_LO_POS)];
        vectors = normalCount == GX_NRM_NBT ? 3 : 1;
        size += vectorSize[GX_GET(lo, VTXDESC_LO_NRM)] * vectors;
        size += colorSize[GX_GET(lo, VTXDESC_LO_CLR0)];
        size += colorSize[GX_GET(lo, VTXDESC_LO_CLR1)];
        size += texCoordSize[GX_GET(hi, VTXDESC_HI_TEX0)];
        size += texCoordSize[GX_GET(hi, VTXDESC_HI_TEX1)];
        size += texCoordSize[GX_GET(hi, VTXDESC_HI_TEX2)];
        size += texCoordSize[GX_GET(hi, VTXDESC_HI_TEX3)];
        size += texCoordSize[GX_GET(hi, VTXDESC_HI_TEX4)];
        size += texCoordSize[GX_GET(hi, VTXDESC_HI_TEX5)];
        size += texCoordSize[GX_GET(hi, VTXDESC_HI_TEX6)];
        size += texCoordSize[GX_GET(hi, VTXDESC_HI_TEX7)];
        gx->vertexSize = size;
    }
}

void GXGetVtxDesc(GXAttr attr, GXAttrType* type) {
    u32 value;

    switch (attr) {
        case GX_VA_PNMTXIDX:
            value = GX_GET(gx->vtxDescLo, VTXDESC_LO_PNMTX);
            break;
        case GX_VA_TEX0MTXIDX:
            value = GX_GET(gx->vtxDescLo, VTXDESC_LO_TEX0MTX);
            break;
        case GX_VA_TEX1MTXIDX:
            value = GX_GET(gx->vtxDescLo, VTXDESC_LO_TEX1MTX);
            break;
        case GX_VA_TEX2MTXIDX:
            value = GX_GET(gx->vtxDescLo, VTXDESC_LO_TEX2MTX);
            break;
        case GX_VA_TEX3MTXIDX:
            value = GX_GET(gx->vtxDescLo, VTXDESC_LO_TEX3MTX);
            break;
        case GX_VA_TEX4MTXIDX:
            value = GX_GET(gx->vtxDescLo, VTXDESC_LO_TEX4MTX);
            break;
        case GX_VA_TEX5MTXIDX:
            value = GX_GET(gx->vtxDescLo, VTXDESC_LO_TEX5MTX);
            break;
        case GX_VA_TEX6MTXIDX:
            value = GX_GET(gx->vtxDescLo, VTXDESC_LO_TEX6MTX);
            break;
        case GX_VA_TEX7MTXIDX:
            value = GX_GET(gx->vtxDescLo, VTXDESC_LO_TEX7MTX);
            break;
        case GX_VA_POS:
            value = GX_GET(gx->vtxDescLo, VTXDESC_LO_POS);
            break;
        case GX_VA_NRM:
            value = gx->hasNormal ? GX_GET(gx->vtxDescLo, VTXDESC_LO_NRM) : GX_NONE;
            break;
        case GX_VA_NBT:
            value = gx->hasBinormal ? GX_GET(gx->vtxDescLo, VTXDESC_LO_NRM) : GX_NONE;
            break;
        case GX_VA_CLR0:
            value = GX_GET(gx->vtxDescLo, VTXDESC_LO_CLR0);
            break;
        case GX_VA_CLR1:
            value = GX_GET(gx->vtxDescLo, VTXDESC_LO_CLR1);
            break;
        case GX_VA_TEX0:
            value = GX_GET(gx->vtxDescHi, VTXDESC_HI_TEX0);
            break;
        case GX_VA_TEX1:
            value = GX_GET(gx->vtxDescHi, VTXDESC_HI_TEX1);
            break;
        case GX_VA_TEX2:
            value = GX_GET(gx->vtxDescHi, VTXDESC_HI_TEX2);
            break;
        case GX_VA_TEX3:
            value = GX_GET(gx->vtxDescHi, VTXDESC_HI_TEX3);
            break;
        case GX_VA_TEX4:
            value = GX_GET(gx->vtxDescHi, VTXDESC_HI_TEX4);
            break;
        case GX_VA_TEX5:
            value = GX_GET(gx->vtxDescHi, VTXDESC_HI_TEX5);
            break;
        case GX_VA_TEX6:
            value = GX_GET(gx->vtxDescHi, VTXDESC_HI_TEX6);
            break;
        case GX_VA_TEX7:
            value = GX_GET(gx->vtxDescHi, VTXDESC_HI_TEX7);
            break;
        default:
            value = GX_NONE;
            break;
    }
    *type = (GXAttrType)value;
}

void GXClearVtxDesc(void) {
    gx->vtxDescLo = 0;
    GX_SET(gx->vtxDescLo, VTXDESC_LO_POS, GX_DIRECT);
    gx->vtxDescHi = 0;
    gx->hasNormal = GX_FALSE;
    gx->hasBinormal = GX_FALSE;
    gx->dirtyState |= GX_DIRTY_VTX_DESC;
}

static inline void SetVtxFmtField(u32* fmtA, u32* fmtB, u32* fmtC, GXAttr attr, GXCompCnt count, GXCompType type,
                                  u8 frac) {
    switch (attr) {
        case GX_VA_POS:
            GX_SET(*fmtA, VTXFMT_A_POS_COUNT, count);
            GX_SET(*fmtA, VTXFMT_A_POS_TYPE, type);
            GX_SET(*fmtA, VTXFMT_A_POS_FRAC, frac);
            break;
        case GX_VA_NRM:
        case GX_VA_NBT:
            GX_SET(*fmtA, VTXFMT_A_NRM_TYPE, type);
            if (count == GX_NRM_NBT3) {
                GX_SET(*fmtA, VTXFMT_A_NRM_COUNT, GX_NRM_NBT);
                GX_SET(*fmtA, VTXFMT_A_NRM_INDEX3, 1);
            } else {
                GX_SET(*fmtA, VTXFMT_A_NRM_COUNT, count);
                GX_SET(*fmtA, VTXFMT_A_NRM_INDEX3, 0);
            }
            break;
        case GX_VA_CLR0:
            GX_SET(*fmtA, VTXFMT_A_CLR0_COUNT, count);
            GX_SET(*fmtA, VTXFMT_A_CLR0_TYPE, type);
            break;
        case GX_VA_CLR1:
            GX_SET(*fmtA, VTXFMT_A_CLR1_COUNT, count);
            GX_SET(*fmtA, VTXFMT_A_CLR1_TYPE, type);
            break;
        case GX_VA_TEX0:
            GX_SET(*fmtA, VTXFMT_A_TEX0_COUNT, count);
            GX_SET(*fmtA, VTXFMT_A_TEX0_TYPE, type);
            GX_SET(*fmtA, VTXFMT_A_TEX0_FRAC, frac);
            break;
        case GX_VA_TEX1:
            GX_SET(*fmtB, VTXFMT_B_TEX1_COUNT, count);
            GX_SET(*fmtB, VTXFMT_B_TEX1_TYPE, type);
            GX_SET(*fmtB, VTXFMT_B_TEX1_FRAC, frac);
            break;
        case GX_VA_TEX2:
            GX_SET(*fmtB, VTXFMT_B_TEX2_COUNT, count);
            GX_SET(*fmtB, VTXFMT_B_TEX2_TYPE, type);
            GX_SET(*fmtB, VTXFMT_B_TEX2_FRAC, frac);
            break;
        case GX_VA_TEX3:
            GX_SET(*fmtB, VTXFMT_B_TEX3_COUNT, count);
            GX_SET(*fmtB, VTXFMT_B_TEX3_TYPE, type);
            GX_SET(*fmtB, VTXFMT_B_TEX3_FRAC, frac);
            break;
        case GX_VA_TEX4:
            GX_SET(*fmtB, VTXFMT_B_TEX4_COUNT, count);
            GX_SET(*fmtB, VTXFMT_B_TEX4_TYPE, type);
            GX_SET(*fmtC, VTXFMT_C_TEX4_FRAC, frac);
            break;
        case GX_VA_TEX5:
            GX_SET(*fmtC, VTXFMT_C_TEX5_COUNT, count);
            GX_SET(*fmtC, VTXFMT_C_TEX5_TYPE, type);
            GX_SET(*fmtC, VTXFMT_C_TEX5_FRAC, frac);
            break;
        case GX_VA_TEX6:
            GX_SET(*fmtC, VTXFMT_C_TEX6_COUNT, count);
            GX_SET(*fmtC, VTXFMT_C_TEX6_TYPE, type);
            GX_SET(*fmtC, VTXFMT_C_TEX6_FRAC, frac);
            break;
        case GX_VA_TEX7:
            GX_SET(*fmtC, VTXFMT_C_TEX7_COUNT, count);
            GX_SET(*fmtC, VTXFMT_C_TEX7_TYPE, type);
            GX_SET(*fmtC, VTXFMT_C_TEX7_FRAC, frac);
            break;
        default:
            break;
    }
}

void GXSetVtxAttrFmt(GXVtxFmt fmt, GXAttr attr, GXCompCnt count, GXCompType type, u8 frac) {
    u32* fmtA = &gx->vtxFmtA[fmt];
    u32* fmtB = &gx->vtxFmtB[fmt];
    u32* fmtC = &gx->vtxFmtC[fmt];

    SetVtxFmtField(fmtA, fmtB, fmtC, attr, count, type, frac);
    gx->dirtyState |= GX_DIRTY_VTX_FMT;
    gx->dirtyVtxFmt |= (u8)(1 << (u8)fmt);
}

void GXSetVtxAttrFmtv(GXVtxFmt fmt, const GXVtxAttrFmtList* list) {
    u32* fmtA = &gx->vtxFmtA[fmt];
    u32* fmtB = &gx->vtxFmtB[fmt];
    u32* fmtC = &gx->vtxFmtC[fmt];

    while (list->attr != GX_VA_NULL) {
        SetVtxFmtField(fmtA, fmtB, fmtC, list->attr, list->cnt, list->type, list->frac);
        list++;
    }
    gx->dirtyState |= GX_DIRTY_VTX_FMT;
    gx->dirtyVtxFmt |= (u8)(1 << (u8)fmt);
}

void __GXSetVAT(void) {
    s32 i;
    u32 dirty = gx->dirtyVtxFmt;

    i = 0;
    do {
        if (dirty & 1) {
            GX_LOAD_CP(CP_REG_VTX_FMT_A | i, gx->vtxFmtA[i]);
            GX_LOAD_CP(CP_REG_VTX_FMT_B | i, gx->vtxFmtB[i]);
            GX_LOAD_CP(CP_REG_VTX_FMT_C | i, gx->vtxFmtC[i]);
        }
        dirty >>= 1;
        i++;
    } while (dirty);
    GX_PUT8(0);
    gx->dirtyVtxFmt = 0;
}

// The fraction of the normals is not in the registers: they always go from -1 to 1.
static inline u8 NormalFrac(GXCompType type) {
    u8 frac;

    switch (type) {
        case GX_S8:
            frac = 6;
            break;
        case GX_S16:
            frac = 14;
            break;
        default:
        case GX_U16:
            frac = 0;
            break;
    }
    return frac;
}

void GXGetVtxAttrFmt(GXVtxFmt fmt, GXAttr attr, GXCompCnt* count, GXCompType* type, u8* frac) {
    u32* fmtA = &gx->vtxFmtA[fmt];
    u32* fmtB = &gx->vtxFmtB[fmt];
    u32* fmtC = &gx->vtxFmtC[fmt];

    switch (attr) {
        case GX_VA_POS:
            *count = (GXCompCnt)GX_GET(*fmtA, VTXFMT_A_POS_COUNT);
            *type = (GXCompType)GX_GET(*fmtA, VTXFMT_A_POS_TYPE);
            *frac = GX_GET(*fmtA, VTXFMT_A_POS_FRAC);
            return;
        case GX_VA_NRM:
        case GX_VA_NBT:
            *count = (GXCompCnt)GX_GET(*fmtA, VTXFMT_A_NRM_COUNT);
            if (*count == GX_NRM_NBT && GX_GET(*fmtA, VTXFMT_A_NRM_INDEX3)) {
                *count = GX_NRM_NBT3;
            }
            *type = (GXCompType)GX_GET(*fmtA, VTXFMT_A_NRM_TYPE);
            *frac = NormalFrac(*type);
            return;
        case GX_VA_CLR0:
            *count = (GXCompCnt)GX_GET(*fmtA, VTXFMT_A_CLR0_COUNT);
            *type = (GXCompType)GX_GET(*fmtA, VTXFMT_A_CLR0_TYPE);
            *frac = 0;
            return;
        case GX_VA_CLR1:
            *count = (GXCompCnt)GX_GET(*fmtA, VTXFMT_A_CLR1_COUNT);
            *type = (GXCompType)GX_GET(*fmtA, VTXFMT_A_CLR1_TYPE);
            *frac = 0;
            return;
        case GX_VA_TEX0:
            *count = (GXCompCnt)GX_GET(*fmtA, VTXFMT_A_TEX0_COUNT);
            *type = (GXCompType)GX_GET(*fmtA, VTXFMT_A_TEX0_TYPE);
            *frac = GX_GET(*fmtA, VTXFMT_A_TEX0_FRAC);
            return;
        case GX_VA_TEX1:
            *count = (GXCompCnt)GX_GET(*fmtB, VTXFMT_B_TEX1_COUNT);
            *type = (GXCompType)GX_GET(*fmtB, VTXFMT_B_TEX1_TYPE);
            *frac = GX_GET(*fmtB, VTXFMT_B_TEX1_FRAC);
            return;
        case GX_VA_TEX2:
            *count = (GXCompCnt)GX_GET(*fmtB, VTXFMT_B_TEX2_COUNT);
            *type = (GXCompType)GX_GET(*fmtB, VTXFMT_B_TEX2_TYPE);
            *frac = GX_GET(*fmtB, VTXFMT_B_TEX2_FRAC);
            return;
        case GX_VA_TEX3:
            *count = (GXCompCnt)GX_GET(*fmtB, VTXFMT_B_TEX3_COUNT);
            *type = (GXCompType)GX_GET(*fmtB, VTXFMT_B_TEX3_TYPE);
            *frac = GX_GET(*fmtB, VTXFMT_B_TEX3_FRAC);
            return;
        case GX_VA_TEX4:
            *count = (GXCompCnt)GX_GET(*fmtB, VTXFMT_B_TEX4_COUNT);
            *type = (GXCompType)GX_GET(*fmtB, VTXFMT_B_TEX4_TYPE);
            *frac = GX_GET(*fmtC, VTXFMT_C_TEX4_FRAC);
            return;
        case GX_VA_TEX5:
            *count = (GXCompCnt)GX_GET(*fmtC, VTXFMT_C_TEX5_COUNT);
            *type = (GXCompType)GX_GET(*fmtC, VTXFMT_C_TEX5_TYPE);
            *frac = GX_GET(*fmtC, VTXFMT_C_TEX5_FRAC);
            return;
        case GX_VA_TEX6:
            *count = (GXCompCnt)GX_GET(*fmtC, VTXFMT_C_TEX6_COUNT);
            *type = (GXCompType)GX_GET(*fmtC, VTXFMT_C_TEX6_TYPE);
            *frac = GX_GET(*fmtC, VTXFMT_C_TEX6_FRAC);
            return;
        case GX_VA_TEX7:
            *count = (GXCompCnt)GX_GET(*fmtC, VTXFMT_C_TEX7_COUNT);
            *type = (GXCompType)GX_GET(*fmtC, VTXFMT_C_TEX7_TYPE);
            *frac = GX_GET(*fmtC, VTXFMT_C_TEX7_FRAC);
            return;
        default:
            *count = GX_POS_XYZ;
            *type = GX_U8;
            *frac = 0;
            return;
    }
}

void GXSetArray(GXAttr attr, const void* base, u8 stride) {
    GXAttr index;
    u32 addr;

    attr = attr == GX_VA_NBT ? GX_VA_NRM : attr;
    index = (GXAttr)(attr - GX_VA_POS);
    addr = GX_PHYSICAL(base);
    GX_LOAD_CP(CP_REG_ARRAY_BASE | index, addr);
    GX_LOAD_CP(CP_REG_ARRAY_STRIDE | index, (u32)stride);
}

void GXInvalidateVtxCache(void) {
    GX_PUT8(FIFO_CMD_INVALIDATE_VTX);
}

// Rows of the vertex data that a texture coordinate can come from
#define SOURCE_ROW_COLORS 2
#define SOURCE_ROW_TEX0 5

void GXSetTexCoordGen2(GXTexCoordID coord, GXTexGenType func, GXTexGenSrc src, u32 mtx, GXBool normalize, u32 postMtx) {
    u32 reg = 0;
    u32 row;
    u32 bumpRow;
    u32 threeComp;

    threeComp = 0;
    row = bumpRow = SOURCE_ROW_TEX0;
    switch (src) {
        case GX_TG_POS:
            row = 0;
            threeComp = 1;
            break;
        case GX_TG_NRM:
            row = 1;
            threeComp = 1;
            break;
        case GX_TG_BINRM:
            row = 3;
            threeComp = 1;
            break;
        case GX_TG_TANGENT:
            row = 4;
            threeComp = 1;
            break;
        case GX_TG_COLOR0:
            row = SOURCE_ROW_COLORS;
            break;
        case GX_TG_COLOR1:
            row = SOURCE_ROW_COLORS;
            break;
        case GX_TG_TEX0:
            row = SOURCE_ROW_TEX0;
            break;
        case GX_TG_TEX1:
            row = SOURCE_ROW_TEX0 + 1;
            break;
        case GX_TG_TEX2:
            row = SOURCE_ROW_TEX0 + 2;
            break;
        case GX_TG_TEX3:
            row = SOURCE_ROW_TEX0 + 3;
            break;
        case GX_TG_TEX4:
            row = SOURCE_ROW_TEX0 + 4;
            break;
        case GX_TG_TEX5:
            row = SOURCE_ROW_TEX0 + 5;
            break;
        case GX_TG_TEX6:
            row = SOURCE_ROW_TEX0 + 6;
            break;
        case GX_TG_TEX7:
            row = SOURCE_ROW_TEX0 + 7;
            break;
        case GX_TG_TEXCOORD0:
            bumpRow = SOURCE_ROW_TEX0;
            break;
        case GX_TG_TEXCOORD1:
            bumpRow = SOURCE_ROW_TEX0 + 1;
            break;
        case GX_TG_TEXCOORD2:
            bumpRow = SOURCE_ROW_TEX0 + 2;
            break;
        case GX_TG_TEXCOORD3:
            bumpRow = SOURCE_ROW_TEX0 + 3;
            break;
        case GX_TG_TEXCOORD4:
            bumpRow = SOURCE_ROW_TEX0 + 4;
            break;
        case GX_TG_TEXCOORD5:
            bumpRow = SOURCE_ROW_TEX0 + 5;
            break;
        case GX_TG_TEXCOORD6:
            bumpRow = SOURCE_ROW_TEX0 + 6;
            break;
        default:
            break;
    }

    switch (func) {
        case GX_TG_MTX2x4:
            GX_SET(reg, TEXGEN_PROJECTION, 0);
            GX_SET(reg, TEXGEN_THREE_COMP, threeComp);
            GX_SET(reg, TEXGEN_TYPE, TEXGEN_TYPE_REGULAR);
            GX_SET(reg, TEXGEN_SOURCE_ROW, row);
            break;
        case GX_TG_MTX3x4:
            GX_SET(reg, TEXGEN_PROJECTION, 1);
            GX_SET(reg, TEXGEN_THREE_COMP, threeComp);
            GX_SET(reg, TEXGEN_TYPE, TEXGEN_TYPE_REGULAR);
            GX_SET(reg, TEXGEN_SOURCE_ROW, row);
            break;
        case GX_TG_BUMP0:
        case GX_TG_BUMP1:
        case GX_TG_BUMP2:
        case GX_TG_BUMP3:
        case GX_TG_BUMP4:
        case GX_TG_BUMP5:
        case GX_TG_BUMP6:
        case GX_TG_BUMP7:
            GX_SET(reg, TEXGEN_PROJECTION, 0);
            GX_SET(reg, TEXGEN_THREE_COMP, threeComp);
            GX_SET(reg, TEXGEN_TYPE, TEXGEN_TYPE_BUMP);
            GX_SET(reg, TEXGEN_SOURCE_ROW, row);
            GX_SET(reg, TEXGEN_BUMP_COORD, src - GX_TG_TEXCOORD0);
            GX_SET(reg, TEXGEN_BUMP_LIGHT, func - GX_TG_BUMP0);
            break;
        case GX_TG_SRTG:
            GX_SET(reg, TEXGEN_PROJECTION, 0);
            GX_SET(reg, TEXGEN_THREE_COMP, threeComp);
            if (src == GX_TG_COLOR0) {
                GX_SET(reg, TEXGEN_TYPE, TEXGEN_TYPE_COLOR0);
            } else {
                GX_SET(reg, TEXGEN_TYPE, TEXGEN_TYPE_COLOR1);
            }
            GX_SET(reg, TEXGEN_SOURCE_ROW, SOURCE_ROW_COLORS);
            break;
        default:
            break;
    }
    gx->texGen[coord] = reg;
    gx->dirtyState |= GX_DIRTY_TEX_GEN0 << coord;

    reg = 0;
    GX_SET(reg, POSTTEX_MTX, postMtx - GX_PTTEXMTX0);
    GX_SET(reg, POSTTEX_NORMALIZE, normalize);
    gx->postTexGen[coord] = reg;

    switch (coord) {
        case GX_TEXCOORD0:
            GX_SET(gx->matrixIndexA, MTXIDX_A_TEX0, mtx);
            break;
        case GX_TEXCOORD1:
            GX_SET(gx->matrixIndexA, MTXIDX_A_TEX1, mtx);
            break;
        case GX_TEXCOORD2:
            GX_SET(gx->matrixIndexA, MTXIDX_A_TEX2, mtx);
            break;
        case GX_TEXCOORD3:
            GX_SET(gx->matrixIndexA, MTXIDX_A_TEX3, mtx);
            break;
        case GX_TEXCOORD4:
            GX_SET(gx->matrixIndexB, MTXIDX_B_TEX4, mtx);
            break;
        case GX_TEXCOORD5:
            GX_SET(gx->matrixIndexB, MTXIDX_B_TEX5, mtx);
            break;
        case GX_TEXCOORD6:
            GX_SET(gx->matrixIndexB, MTXIDX_B_TEX6, mtx);
            break;
        default:
            GX_SET(gx->matrixIndexB, MTXIDX_B_TEX7, mtx);
            break;
    }
    gx->dirtyState |= GX_DIRTY_MATRIX_INDEX;
}

void GXSetNumTexGens(u8 count) {
    GX_SET(gx->genMode, GENMODE_NUM_TEX_GENS, count);
    gx->dirtyState |= GX_DIRTY_NUM_TEX_GENS | GX_DIRTY_GEN_MODE;
}
