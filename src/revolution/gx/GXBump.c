#include "revolution/gx/GXInternal.h"

__declspec(noinline) void GXSetTevIndirect(GXTevStageID stage, GXIndTexStageID indStage, GXIndTexFormat fmt,
                                           GXIndTexBiasSel bias, GXIndTexMtxID mtx, GXIndTexWrap wrapS,
                                           GXIndTexWrap wrapT, GXBool addPrev, GXBool unmodifiedLod,
                                           GXIndTexAlphaSel alpha) {
    u32 reg = 0;
    GX_SET(reg, INDSTAGE_STAGE, indStage);
    GX_SET(reg, INDSTAGE_FMT, fmt);
    GX_SET(reg, INDSTAGE_BIAS, bias);
    GX_SET(reg, INDSTAGE_ALPHA, alpha);
    GX_SET(reg, INDSTAGE_MTX, mtx);
    GX_SET(reg, INDSTAGE_WRAP_S, wrapS);
    GX_SET(reg, INDSTAGE_WRAP_T, wrapT);
    GX_SET(reg, INDSTAGE_UNMODIFIED_LOD, unmodifiedLod);
    GX_SET(reg, INDSTAGE_ADD_PREV, addPrev);
    GX_SET(reg, BP_ID, BP_IND_STAGE + stage);
    GX_LOAD_BP(reg);
    GX_SENT_BP();
}

// The elements are signed, with ten bits of fraction.
#define MTX_ELEMENT(value) ((s32)((value) * (f32)(1 << 10)) & 0x7FF)

void GXSetIndTexMtx(GXIndTexMtxID id, const f32 mtx[2][3], s8 scaleExp) {
    s32 element[6];
    u32 reg;
    u32 index;

    switch (id) {
        case GX_ITM_0:
        case GX_ITM_1:
        case GX_ITM_2:
            index = id - GX_ITM_0;
            break;
        case GX_ITM_S0:
        case GX_ITM_S1:
        case GX_ITM_S2:
            index = id - GX_ITM_S0;
            break;
        case GX_ITM_T0:
        case GX_ITM_T1:
        case GX_ITM_T2:
            index = id - GX_ITM_T0;
            break;
        default:
            index = 0;
            break;
    }

    // Each register has a column of the matrix and two bits of the exponent.
    element[0] = MTX_ELEMENT(mtx[0][0]);
    element[1] = MTX_ELEMENT(mtx[1][0]);
    scaleExp += 17;
    reg = 0;
    GX_SET(reg, INDMTX_ROW0, element[0]);
    GX_SET(reg, INDMTX_ROW1, element[1]);
    GX_SET(reg, INDMTX_SCALE, scaleExp & 3);
    GX_SET(reg, BP_ID, BP_IND_MTX_A + index * 3);
    GX_LOAD_BP(reg);

    element[2] = MTX_ELEMENT(mtx[0][1]);
    element[3] = MTX_ELEMENT(mtx[1][1]);
    reg = 0;
    GX_SET(reg, INDMTX_ROW0, element[2]);
    GX_SET(reg, INDMTX_ROW1, element[3]);
    GX_SET(reg, INDMTX_SCALE, (scaleExp >> 2) & 3);
    GX_SET(reg, BP_ID, BP_IND_MTX_B + index * 3);
    GX_LOAD_BP(reg);

    element[4] = MTX_ELEMENT(mtx[0][2]);
    element[5] = MTX_ELEMENT(mtx[1][2]);
    reg = 0;
    GX_SET(reg, INDMTX_ROW0, element[4]);
    GX_SET(reg, INDMTX_ROW1, element[5]);
    GX_SET(reg, INDMTX_SCALE, (scaleExp >> 4) & 3);
    GX_SET(reg, BP_ID, BP_IND_MTX_C + index * 3);
    GX_LOAD_BP(reg);
    GX_SENT_BP();
}

void GXSetIndTexCoordScale(GXIndTexStageID stage, GXIndTexScale scaleS, GXIndTexScale scaleT) {
    switch (stage) {
        case GX_INDTEXSTAGE0:
            GX_SET(gx->indScale01, INDSCALE_S0, scaleS);
            GX_SET(gx->indScale01, INDSCALE_T0, scaleT);
            GX_SET(gx->indScale01, BP_ID, BP_IND_SCALE_01);
            GX_LOAD_BP(gx->indScale01);
            break;
        case GX_INDTEXSTAGE1:
            GX_SET(gx->indScale01, INDSCALE_S1, scaleS);
            GX_SET(gx->indScale01, INDSCALE_T1, scaleT);
            GX_SET(gx->indScale01, BP_ID, BP_IND_SCALE_01);
            GX_LOAD_BP(gx->indScale01);
            break;
        case GX_INDTEXSTAGE2:
            GX_SET(gx->indScale23, INDSCALE_S0, scaleS);
            GX_SET(gx->indScale23, INDSCALE_T0, scaleT);
            GX_SET(gx->indScale23, BP_ID, BP_IND_SCALE_23);
            GX_LOAD_BP(gx->indScale23);
            break;
        case GX_INDTEXSTAGE3:
            GX_SET(gx->indScale23, INDSCALE_S1, scaleS);
            GX_SET(gx->indScale23, INDSCALE_T1, scaleT);
            GX_SET(gx->indScale23, BP_ID, BP_IND_SCALE_23);
            GX_LOAD_BP(gx->indScale23);
            break;
        default:
            break;
    }
    GX_SENT_BP();
}

void GXSetIndTexOrder(GXIndTexStageID stage, GXTexCoordID coord, GXTexMapID map) {
    if (map == GX_TEXMAP_NULL) {
        map = GX_TEXMAP0;
    }
    if (coord == GX_TEXCOORD_NULL) {
        coord = GX_TEXCOORD0;
    }

    switch (stage) {
        case GX_INDTEXSTAGE0:
            GX_SET(gx->indOrder, INDORDER_MAP0, map);
            GX_SET(gx->indOrder, INDORDER_COORD0, coord);
            break;
        case GX_INDTEXSTAGE1:
            GX_SET(gx->indOrder, INDORDER_MAP1, map);
            GX_SET(gx->indOrder, INDORDER_COORD1, coord);
            break;
        case GX_INDTEXSTAGE2:
            GX_SET(gx->indOrder, INDORDER_MAP2, map);
            GX_SET(gx->indOrder, INDORDER_COORD2, coord);
            break;
        case GX_INDTEXSTAGE3:
            GX_SET(gx->indOrder, INDORDER_MAP3, map);
            GX_SET(gx->indOrder, INDORDER_COORD3, coord);
            break;
        default:
            break;
    }
    GX_LOAD_BP(gx->indOrder);
    gx->dirtyState |= GX_DIRTY_TEX_SCALE | GX_DIRTY_IND_MASK;
    GX_SENT_BP();
}

void GXSetNumIndStages(u8 count) {
    GX_SET(gx->genMode, GENMODE_NUM_IND_STAGES, count);
    gx->dirtyState |= GX_DIRTY_GEN_MODE | GX_DIRTY_IND_MASK;
}

void GXSetTevDirect(GXTevStageID stage) {
    GXSetTevIndirect(stage, GX_INDTEXSTAGE0, GX_ITF_8, GX_ITB_NONE, GX_ITM_OFF, GX_ITW_OFF, GX_ITW_OFF, GX_FALSE,
                     GX_FALSE, GX_ITBA_OFF);
}

void __GXUpdateBPMask(void) {}

void __GXSetIndirectMask(u32 mask) {
    GX_SET(gx->indMask, INDMASK_STAGES, mask);
    GX_LOAD_BP(gx->indMask);
    GX_SENT_BP();
}

// Any write to this register makes the texture unit finish what it is doing.
void __GXFlushTextureState(void) {
    GX_LOAD_BP(gx->indMask);
    GX_SENT_BP();
}
