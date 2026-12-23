#include "revolution/gx/GXInternal.h"

// Register images of the modes of GXSetTevOp. The bit fields go from the top byte, the register number, down.

typedef struct TevColorReg {
    u32 id : 8;
    u32 dest : 2;
    u32 scale : 2;
    u32 clamp : 1;
    u32 subtract : 1;
    u32 bias : 2;
    u32 a : 4;
    u32 b : 4;
    u32 c : 4;
    u32 d : 4;
} TevColorReg;

typedef struct TevAlphaReg {
    u32 id : 8;
    u32 dest : 2;
    u32 scale : 2;
    u32 clamp : 1;
    u32 subtract : 1;
    u32 bias : 2;
    u32 a : 3;
    u32 b : 3;
    u32 c : 3;
    u32 d : 3;
    u32 texSwap : 2;
    u32 rasSwap : 2;
} TevAlphaReg;

#define COLOR_OP(a, b, c, d)                                                                                           \
    { BP_TEV_COLOR, GX_TEVPREV, GX_CS_SCALE_1, GX_TRUE, GX_TEV_ADD, GX_TB_ZERO, a, b, c, d }
#define ALPHA_OP(a, b, c, d)                                                                                           \
    {                                                                                                                  \
        BP_TEV_ALPHA, GX_TEVPREV, GX_CS_SCALE_1, GX_TRUE, GX_TEV_ADD, GX_TB_ZERO, a, b, c, d, GX_TEV_SWAP0,            \
            GX_TEV_SWAP0                                                                                               \
    }

// The first stage works on the rasterized color and the others on the result of the previous stage.

static TevColorReg TEVCOpTableST0[] = {
    COLOR_OP(GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO), // modulate
    COLOR_OP(GX_CC_RASC, GX_CC_TEXC, GX_CC_TEXA, GX_CC_ZERO), // decal
    COLOR_OP(GX_CC_RASC, GX_CC_ONE, GX_CC_TEXC, GX_CC_ZERO),  // blend
    COLOR_OP(GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC), // replace
    COLOR_OP(GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC), // pass color
};

static TevColorReg TEVCOpTableST1[] = {
    COLOR_OP(GX_CC_ZERO, GX_CC_TEXC, GX_CC_CPREV, GX_CC_ZERO), // modulate
    COLOR_OP(GX_CC_CPREV, GX_CC_TEXC, GX_CC_TEXA, GX_CC_ZERO), // decal
    COLOR_OP(GX_CC_CPREV, GX_CC_ONE, GX_CC_TEXC, GX_CC_ZERO),  // blend
    COLOR_OP(GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC),  // replace
    COLOR_OP(GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_CPREV), // pass color
};

static TevAlphaReg TEVAOpTableST0[] = {
    ALPHA_OP(GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO), // modulate
    ALPHA_OP(GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA), // decal
    ALPHA_OP(GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO), // blend
    ALPHA_OP(GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA), // replace
    ALPHA_OP(GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA), // pass color
};

static TevAlphaReg TEVAOpTableST1[] = {
    ALPHA_OP(GX_CA_ZERO, GX_CA_TEXA, GX_CA_APREV, GX_CA_ZERO), // modulate
    ALPHA_OP(GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV), // decal
    ALPHA_OP(GX_CA_ZERO, GX_CA_TEXA, GX_CA_APREV, GX_CA_ZERO), // blend
    ALPHA_OP(GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA),  // replace
    ALPHA_OP(GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV), // pass color
};

void GXSetTevOp(GXTevStageID stage, GXTevMode mode) {
    u32* color;
    u32* alpha;
    u32 reg;

    if (stage == GX_TEVSTAGE0) {
        color = (u32*)&TEVCOpTableST0[mode];
        alpha = (u32*)&TEVAOpTableST0[mode];
    } else {
        color = (u32*)&TEVCOpTableST1[mode];
        alpha = (u32*)&TEVAOpTableST1[mode];
    }

    // The register number stays, and so do the swap tables of the alpha register.
    reg = gx->tevColor[stage];
    reg = (*color & ~0xFF000000) | (reg & 0xFF000000);
    GX_LOAD_BP(reg);
    gx->tevColor[stage] = reg;

    reg = gx->tevAlpha[stage];
    reg = (*alpha & ~0xFF00000F) | (reg & 0xFF00000F);
    GX_LOAD_BP(reg);
    gx->tevAlpha[stage] = reg;
    GX_SENT_BP();
}

void GXSetTevColorIn(GXTevStageID stage, GXTevColorArg a, GXTevColorArg b, GXTevColorArg c, GXTevColorArg d) {
    u32 reg = gx->tevColor[stage];
    GX_SET(reg, TEVCOLOR_A, a);
    GX_SET(reg, TEVCOLOR_B, b);
    GX_SET(reg, TEVCOLOR_C, c);
    GX_SET(reg, TEVCOLOR_D, d);
    GX_LOAD_BP(reg);
    gx->tevColor[stage] = reg;
    GX_SENT_BP();
}

void GXSetTevAlphaIn(GXTevStageID stage, GXTevAlphaArg a, GXTevAlphaArg b, GXTevAlphaArg c, GXTevAlphaArg d) {
    u32 reg = gx->tevAlpha[stage];
    GX_SET(reg, TEVALPHA_A, a);
    GX_SET(reg, TEVALPHA_B, b);
    GX_SET(reg, TEVALPHA_C, c);
    GX_SET(reg, TEVALPHA_D, d);
    GX_LOAD_BP(reg);
    gx->tevAlpha[stage] = reg;
    GX_SENT_BP();
}

// The comparisons use the bias that no sum can have, and the scale tells how many channels are compared.

void GXSetTevColorOp(GXTevStageID stage, GXTevOp op, GXTevBias bias, GXTevScale scale, GXBool clamp, GXTevRegID out) {
    u32 reg = gx->tevColor[stage];
    GX_SET(reg, TEVOP_SUBTRACT, op & 1);
    if (op <= GX_TEV_SUB) {
        GX_SET(reg, TEVOP_SCALE, scale);
        GX_SET(reg, TEVOP_BIAS, bias);
    } else {
        GX_SET(reg, TEVOP_SCALE, (op >> 1) & 3);
        GX_SET(reg, TEVOP_BIAS, GX_MAX_TEVBIAS);
    }
    GX_SET(reg, TEVOP_CLAMP, clamp);
    GX_SET(reg, TEVOP_DEST, out);
    GX_LOAD_BP(reg);
    gx->tevColor[stage] = reg;
    GX_SENT_BP();
}

void GXSetTevAlphaOp(GXTevStageID stage, GXTevOp op, GXTevBias bias, GXTevScale scale, GXBool clamp, GXTevRegID out) {
    u32 reg = gx->tevAlpha[stage];
    GX_SET(reg, TEVOP_SUBTRACT, op & 1);
    if (op <= GX_TEV_SUB) {
        GX_SET(reg, TEVOP_SCALE, scale);
        GX_SET(reg, TEVOP_BIAS, bias);
    } else {
        GX_SET(reg, TEVOP_SCALE, (op >> 1) & 3);
        GX_SET(reg, TEVOP_BIAS, GX_MAX_TEVBIAS);
    }
    GX_SET(reg, TEVOP_CLAMP, clamp);
    GX_SET(reg, TEVOP_DEST, out);
    GX_LOAD_BP(reg);
    gx->tevAlpha[stage] = reg;
    GX_SENT_BP();
}

// The hardware needs the second register of a color three times.

void GXSetTevColor(GXTevRegID id, GXColor color) {
    u32 rgba;
    u32 regRA;
    u32 regBG;

    rgba = *(u32*)&color;
    regRA = GX_BITS(BP_ID, BP_TEV_REG_RA + id * 2);
    GX_SET(regRA, TEVREG_LO, (rgba >> 24) & 0xFF);
    GX_SET(regRA, TEVREG_HI, rgba & 0xFF);
    regBG = GX_BITS(BP_ID, BP_TEV_REG_BG + id * 2);
    GX_SET(regBG, TEVREG_LO, (rgba >> 8) & 0xFF);
    GX_SET(regBG, TEVREG_HI, (rgba >> 16) & 0xFF);
    GX_LOAD_BP(regRA);
    GX_LOAD_BP(regBG);
    GX_LOAD_BP(regBG);
    GX_LOAD_BP(regBG);
    GX_SENT_BP();
}

void GXSetTevColorS10(GXTevRegID id, GXColorS10 color) {
    u32 rg;
    u32 ba;
    u32 regRA;
    u32 regBG;

    rg = *(u32*)&color;
    ba = *((u32*)&color + 1);
    regRA = GX_BITS(BP_ID, BP_TEV_REG_RA + id * 2);
    GX_SET(regRA, TEVREG_LO_S10, (rg >> 16) & 0x7FF);
    GX_SET(regRA, TEVREG_HI_S10, ba & 0x7FF);
    regBG = GX_BITS(BP_ID, BP_TEV_REG_BG + id * 2);
    GX_SET(regBG, TEVREG_LO_S10, (ba >> 16) & 0x7FF);
    GX_SET(regBG, TEVREG_HI_S10, rg & 0x7FF);
    GX_LOAD_BP(regRA);
    GX_LOAD_BP(regBG);
    GX_LOAD_BP(regBG);
    GX_LOAD_BP(regBG);
    GX_SENT_BP();
}

void GXSetTevKColor(GXTevKColorID id, GXColor color) {
    u32 rgba;
    u32 regRA;
    u32 regBG;

    rgba = *(u32*)&color;
    regRA = GX_BITS(BP_ID, BP_TEV_REG_RA + id * 2);
    GX_SET(regRA, TEVREG_LO, (rgba >> 24) & 0xFF);
    GX_SET(regRA, TEVREG_HI, rgba & 0xFF);
    GX_SET(regRA, TEVREG_KONST, 8);
    regBG = GX_BITS(BP_ID, BP_TEV_REG_BG + id * 2);
    GX_SET(regBG, TEVREG_LO, (rgba >> 8) & 0xFF);
    GX_SET(regBG, TEVREG_HI, (rgba >> 16) & 0xFF);
    GX_SET(regBG, TEVREG_KONST, 8);
    GX_LOAD_BP(regRA);
    GX_LOAD_BP(regBG);
    GX_SENT_BP();
}

void GXSetTevKColorSel(GXTevStageID stage, GXTevKColorSel sel) {
    u32* reg = &gx->tevKSel[stage >> 1];
    if (stage & 1) {
        GX_SET(*reg, TEVKSEL_COLOR1, sel);
    } else {
        GX_SET(*reg, TEVKSEL_COLOR0, sel);
    }
    GX_LOAD_BP(*reg);
    GX_SENT_BP();
}

void GXSetTevKAlphaSel(GXTevStageID stage, GXTevKAlphaSel sel) {
    u32* reg = &gx->tevKSel[stage >> 1];
    if (stage & 1) {
        GX_SET(*reg, TEVKSEL_ALPHA1, sel);
    } else {
        GX_SET(*reg, TEVKSEL_ALPHA0, sel);
    }
    GX_LOAD_BP(*reg);
    GX_SENT_BP();
}

void GXSetTevSwapMode(GXTevStageID stage, GXTevSwapSel rasSel, GXTevSwapSel texSel) {
    u32* reg = &gx->tevAlpha[stage];
    GX_SET(*reg, TEVALPHA_RAS_SWAP, rasSel);
    GX_SET(*reg, TEVALPHA_TEX_SWAP, texSel);
    GX_LOAD_BP(*reg);
    GX_SENT_BP();
}

void GXSetTevSwapModeTable(GXTevSwapSel table, GXTevColorChan red, GXTevColorChan green, GXTevColorChan blue,
                           GXTevColorChan alpha) {
    u32* reg = &gx->tevKSel[table << 1];
    GX_SET(*reg, TEVKSEL_SWAP_RB, red);
    GX_SET(*reg, TEVKSEL_SWAP_GA, green);
    GX_LOAD_BP(*reg);

    reg = &gx->tevKSel[(table << 1) + 1];
    GX_SET(*reg, TEVKSEL_SWAP_RB, blue);
    GX_SET(*reg, TEVKSEL_SWAP_GA, alpha);
    GX_LOAD_BP(*reg);
    GX_SENT_BP();
}

void GXSetAlphaCompare(GXCompare comp0, u8 ref0, GXAlphaOp op, GXCompare comp1, u8 ref1) {
    u32 reg = GX_BITS(BP_ID, BP_ALPHA_COMPARE);
    GX_SET(reg, ALPHACMP_REF0, ref0);
    GX_SET(reg, ALPHACMP_REF1, ref1);
    GX_SET(reg, ALPHACMP_FUNC0, comp0);
    GX_SET(reg, ALPHACMP_FUNC1, comp1);
    GX_SET(reg, ALPHACMP_OP, op);
    GX_LOAD_BP(reg);
    GX_SENT_BP();
}

void GXSetZTexture(GXZTexOp op, GXTexFmt fmt, u32 bias) {
    u32 regBias;
    u32 regMode;
    u32 depthFmt;

    regBias = 0;
    GX_SET(regBias, ZTEX_BIAS, bias);
    GX_SET(regBias, BP_ID, BP_ZTEX_BIAS);

    regMode = 0;
    switch (fmt) {
        case GX_TF_Z8:
            depthFmt = 0;
            break;
        case GX_TF_Z16:
            depthFmt = 1;
            break;
        case GX_TF_Z24X8:
            depthFmt = 2;
            break;
        default:
            depthFmt = 2;
            break;
    }
    GX_SET(regMode, ZTEX_FORMAT, depthFmt);
    GX_SET(regMode, ZTEX_OP, op);
    GX_SET(regMode, BP_ID, BP_ZTEX_MODE);

    GX_LOAD_BP(regBias);
    GX_LOAD_BP(regMode);
    GX_SENT_BP();
}

void GXSetTevOrder(GXTevStageID stage, GXTexCoordID coord, GXTexMapID map, GXChannelID color) {
    static u32 c2r[] = {0, 1, 0, 1, 0, 1, 7, 5, 6};
    u32* reg;
    u32 usedMap;
    u32 usedCoord;

    // Each register has the order of two stages.
    reg = &gx->tevOrder[stage / 2];
    gx->texMap[stage] = map;
    usedMap = map & ~GX_TEX_DISABLE;
    usedMap = usedMap >= GX_MAX_TEXMAP ? GX_TEXMAP0 : usedMap;

    if (coord >= GX_MAX_TEXCOORD) {
        usedCoord = GX_TEXCOORD0;
        gx->tevCoordEnable &= ~(1 << stage);
    } else {
        usedCoord = coord;
        gx->tevCoordEnable |= 1 << stage;
    }

    if (stage & 1) {
        GX_SET(*reg, TEVORDER_MAP1, usedMap);
        GX_SET(*reg, TEVORDER_COORD1, usedCoord);
        GX_SET(*reg, TEVORDER_COLOR1, color == GX_COLOR_NULL ? 7 : c2r[color]);
        GX_SET(*reg, TEVORDER_ENABLE1, map != GX_TEXMAP_NULL && !(map & GX_TEX_DISABLE));
    } else {
        GX_SET(*reg, TEVORDER_MAP0, usedMap);
        GX_SET(*reg, TEVORDER_COORD0, usedCoord);
        GX_SET(*reg, TEVORDER_COLOR0, color == GX_COLOR_NULL ? 7 : c2r[color]);
        GX_SET(*reg, TEVORDER_ENABLE0, map != GX_TEXMAP_NULL && !(map & GX_TEX_DISABLE));
    }
    GX_LOAD_BP(*reg);
    GX_SENT_BP();
    gx->dirtyState |= GX_DIRTY_TEX_SCALE;
}

void GXSetNumTevStages(u8 count) {
    GX_SET(gx->genMode, GENMODE_NUM_TEV_STAGES, count - 1);
    gx->dirtyState |= GX_DIRTY_GEN_MODE;
}
