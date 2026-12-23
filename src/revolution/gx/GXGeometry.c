#include "revolution/gx/GXInternal.h"

inline void __GXSetAmbMat(u32 dirty) {
    if (dirty & GX_DIRTY_AMB_COLOR0) {
        GX_LOAD_XF(XF_REG_AMB_COLOR0, gx->ambColor[0]);
    }
    if (dirty & GX_DIRTY_AMB_COLOR1) {
        GX_LOAD_XF(XF_REG_AMB_COLOR1, gx->ambColor[1]);
    }
    if (dirty & GX_DIRTY_MAT_COLOR0) {
        GX_LOAD_XF(XF_REG_MAT_COLOR0, gx->matColor[0]);
    }
    if (dirty & GX_DIRTY_MAT_COLOR1) {
        GX_LOAD_XF(XF_REG_MAT_COLOR1, gx->matColor[1]);
    }
}

inline void __GXSetLightChan(u32 dirty) {
    u32 bits;
    u32 i;
    u32 reg = XF_REG_CHAN_CTRL;

    if (dirty & GX_DIRTY_NUM_CHANS) {
        bits = GX_GET(gx->genMode, GENMODE_NUM_CHANS);
        GX_LOAD_XF(XF_REG_NUM_CHANS, bits);
    }

    bits = (dirty & GX_DIRTY_CHAN_CTRLS) >> 12;
    i = 0;
    while (bits) {
        if (bits & 1) {
            GX_LOAD_XF(reg, gx->chanCtrl[i]);
        }
        i++;
        reg++;
        bits >>= 1;
    }
}

inline void __GXSetTexGen(u32 dirty) {
    u32 bits;
    u32 i;
    u32 texGenReg = XF_REG_TEX_GEN;
    u32 postTexGenReg = XF_REG_POST_TEX_GEN;

    if (dirty & GX_DIRTY_NUM_TEX_GENS) {
        bits = GX_GET(gx->genMode, GENMODE_NUM_TEX_GENS);
        GX_LOAD_XF(XF_REG_NUM_TEX_GENS, bits);
    }

    bits = (dirty & GX_DIRTY_TEX_GENS) >> 16;
    i = 0;
    while (bits) {
        if (bits & 1) {
            GX_LOAD_XF(texGenReg, gx->texGen[i]);
            GX_LOAD_XF(postTexGenReg, gx->postTexGen[i]);
        }
        postTexGenReg++;
        texGenReg++;
        i++;
        bits >>= 1;
    }
}

// Registers that depend on more than one call are only sent when something is drawn.
void __GXSetDirtyState(void) {
    u32 dirty = gx->dirtyState;

    if (dirty & GX_DIRTY_TEX_SCALE) {
        __GXSetSUTexRegs();
    }
    if (dirty & GX_DIRTY_IND_MASK) {
        __GXUpdateBPMask();
    }
    if (dirty & GX_DIRTY_GEN_MODE) {
        __GXSetGenMode();
    }
    if (dirty & GX_DIRTY_VTX_DESC) {
        __GXSetVCD();
    }
    if (dirty & GX_DIRTY_VTX_FMT) {
        __GXSetVAT();
    }
    if (dirty & (GX_DIRTY_VTX_DESC | GX_DIRTY_VTX_FMT)) {
        __GXCalculateVLim();
    }

    dirty &= ~GX_DIRTY_BP_ALL;
    if (dirty) {
        u32 part = dirty & GX_DIRTY_COLORS;
        if (part) {
            __GXSetAmbMat(part);
        }
        part = dirty & (GX_DIRTY_NUM_CHANS | GX_DIRTY_CHAN_CTRLS);
        if (part) {
            __GXSetLightChan(part);
        }
        part = dirty & (GX_DIRTY_NUM_TEX_GENS | GX_DIRTY_TEX_GENS);
        if (part) {
            __GXSetTexGen(part);
        }
        part = dirty & GX_DIRTY_MATRIX_INDEX;
        if (part) {
            __GXSetMatrixIndex(GX_VA_PNMTXIDX);
            __GXSetMatrixIndex(GX_VA_TEX4MTXIDX);
        }
        part = dirty & GX_DIRTY_VIEWPORT;
        if (part) {
            __GXSetViewport();
        }
        part = dirty & GX_DIRTY_PROJECTION;
        if (part) {
            __GXSetProjection();
        }
        GX_SENT_XF();
    }
    gx->dirtyState = 0;
}

void GXBegin(GXPrimitive type, GXVtxFmt fmt, u16 vertexCount) {
    if (gx->dirtyState) {
        __GXSetDirtyState();
    }
    if (GX_NEEDS_FLUSH()) {
        __GXSendFlushPrim();
    }
    GX_PUT8(fmt | type);
    GX_PUT16(vertexCount);
}

// Draws an empty strip, enough to push the last state changes through the transform unit.
void __GXSendFlushPrim(void) {
    u32 i;
    u32 size = gx->flushVertexCount * gx->vertexSize;

    GX_PUT8(GX_TRIANGLESTRIP | GX_VTXFMT0);
    GX_PUT16(gx->flushVertexCount);
    for (i = 0; i < size; i += 4) {
        GX_PUT32(0);
    }
    GX_SENT_XF();
}

void GXSetLineWidth(u8 width, GXTexOffset offset) {
    GX_SET(gx->linePoint, LINEPOINT_LINE_SIZE, width);
    GX_SET(gx->linePoint, LINEPOINT_LINE_OFFSET, offset);
    GX_LOAD_BP(gx->linePoint);
    GX_SENT_BP();
}

void GXSetPointSize(u8 size, GXTexOffset offset) {
    GX_SET(gx->linePoint, LINEPOINT_POINT_SIZE, size);
    GX_SET(gx->linePoint, LINEPOINT_POINT_OFFSET, offset);
    GX_LOAD_BP(gx->linePoint);
    GX_SENT_BP();
}

void GXEnableTexOffsets(GXTexCoordID coord, GXBool line, GXBool point) {
    GX_SET(gx->coordScaleS[coord], COORDSCALE_LINE_OFFSET, line);
    GX_SET(gx->coordScaleS[coord], COORDSCALE_POINT_OFFSET, point);
    GX_LOAD_BP(gx->coordScaleS[coord]);
    GX_SENT_BP();
}

void GXSetCullMode(GXCullMode mode) {
    // The hardware has the bits of the front and back faces the other way around.
    GXCullMode swapped = (GXCullMode)(((mode & 1) << 1) | ((mode & 2) >> 1));
    GX_SET(gx->genMode, GENMODE_CULL, swapped);
    gx->dirtyState |= GX_DIRTY_GEN_MODE;
}

void GXSetCoPlanar(GXBool enable) {
    u32 mask;

    GX_SET(gx->genMode, GENMODE_COPLANAR, enable);
    mask = GX_BITS(GENMODE_COPLANAR, 1) | GX_BITS(BP_ID, BP_WRITE_MASK); // only the coplanar bit
    GX_LOAD_BP(mask);
    GX_LOAD_BP(gx->genMode);
    GX_SENT_BP();
}

void __GXSetGenMode(void) {
    GX_LOAD_BP(gx->genMode);
    GX_SENT_BP();
}
