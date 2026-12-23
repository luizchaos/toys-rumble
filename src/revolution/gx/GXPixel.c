#include "revolution/gx/GXInternal.h"

extern double sqrt(double);

#define FOG_IS_ORTHOGRAPHIC(type) (((type) >> 3) & 1)
#define FOG_CURVE(type) ((type) & 7)

// Parts of a float that the fog registers keep
#define FLOAT_BITS(value) (*(u32*)&(value))
#define FLOAT_SIGN(bits) ((bits) >> 31)
#define FLOAT_EXPONENT(bits) (((bits) >> 23) & 0xFF)
#define FLOAT_MANTISSA(bits) (((bits) >> 12) & 0x7FF)

void GXSetFog(GXFogType type, f32 startZ, f32 endZ, f32 nearZ, f32 farZ, GXColor color) {
    u32 regColor;
    u32 regA;
    u32 regBMantissa;
    u32 regBShift;
    u32 regC;
    f32 fullA;
    f32 fullB;
    f32 mantissa;
    f32 fullC;
    f32 a;
    f32 c;
    u32 shift;
    u32 bits;
    u32 aBits;
    u32 cBits;
    u32 curve;
    u32 orthographic;
    u32 rgba;

    curve = FOG_CURVE(type);
    orthographic = FOG_IS_ORTHOGRAPHIC(type);

    if (orthographic) {
        if (farZ == nearZ || endZ == startZ) {
            a = 0.0f;
            c = 0.0f;
        } else {
            fullA = 1.0f / (endZ - startZ);
            a = (farZ - nearZ) * fullA;
            c = (startZ - nearZ) * fullA;
        }
    } else {
        if (farZ == nearZ || endZ == startZ) {
            fullA = 0.0f;
            fullB = 0.5f;
            fullC = 0.0f;
        } else {
            fullA = (farZ * nearZ) / ((farZ - nearZ) * (endZ - startZ));
            fullB = farZ / (farZ - nearZ);
            fullC = startZ / (endZ - startZ);
        }

        // B goes to the hardware as a mantissa between a half and one, and a power of two
        mantissa = fullB;
        shift = 0;
        while (mantissa > 1.0) {
            mantissa /= 2;
            shift++;
        }
        while (mantissa > 0 && mantissa < 0.5) {
            mantissa *= 2;
            shift--;
        }
        a = fullA / (1 << (shift + 1));
        bits = mantissa * 8388638;
        c = fullC;

        regBMantissa = 0;
        GX_SET(regBMantissa, FOG_B_MAGNITUDE, bits);
        GX_SET(regBMantissa, BP_ID, BP_FOG_B_MANTISSA);
        regBShift = 0;
        GX_SET(regBShift, FOG_B_SHIFT, shift + 1);
        GX_SET(regBShift, BP_ID, BP_FOG_B_SHIFT);
        GX_LOAD_BP(regBMantissa);
        GX_LOAD_BP(regBShift);
    }

    aBits = FLOAT_BITS(a);
    cBits = FLOAT_BITS(c);

    regA = 0;
    GX_SET(regA, FOG_MANTISSA, FLOAT_MANTISSA(aBits));
    GX_SET(regA, FOG_EXPONENT, FLOAT_EXPONENT(aBits));
    GX_SET(regA, FOG_SIGN, FLOAT_SIGN(aBits));
    GX_SET(regA, BP_ID, BP_FOG_A);
    regC = 0;
    GX_SET(regC, FOG_MANTISSA, FLOAT_MANTISSA(cBits));
    GX_SET(regC, FOG_EXPONENT, FLOAT_EXPONENT(cBits));
    GX_SET(regC, FOG_SIGN, FLOAT_SIGN(cBits));
    GX_SET(regC, FOG_ORTHOGRAPHIC, orthographic);
    GX_SET(regC, FOG_FUNC, curve);
    GX_SET(regC, BP_ID, BP_FOG_C);
    rgba = *(u32*)&color;
    regColor = 0;
    GX_SET(regColor, FOG_RGB, rgba >> 8);
    GX_SET(regColor, BP_ID, BP_FOG_COLOR);

    GX_LOAD_BP(regA);
    GX_LOAD_BP(regC);
    GX_LOAD_BP(regColor);
    GX_SENT_BP();
}

// Fog depends on the depth alone. The table corrects it for the real distance of the pixels away from the center, one
// factor for each 32 pixels.
void GXInitFogAdjTable(GXFogAdjTable* table, u16 width, const f32 proj[4][4]) {
    f32 scale;
    f32 side;
    f32 nearZ;
    f32 x;
    f32 factor;
    u32 i;

    if (proj[3][3] == 0.0) {
        nearZ = proj[2][3] / (proj[2][2] - 1.0f);
        side = nearZ / proj[0][0];
    } else {
        side = 1.0f / proj[0][0];
        nearZ = 1.73205f * side;
    }

    scale = 2.0f / width;
    for (i = 0; i < 10; i++) {
        x = (i + 1) * 32;
        x *= scale;
        x *= side;
        factor = sqrt(1.0f + (x * x) / (nearZ * nearZ));
        table->r[i] = (u32)(256.0f * factor) & 0xFFF;
    }
}

void GXSetFogRangeAdj(GXBool enable, u16 center, const GXFogAdjTable* table) {
    u32 i;
    u32 range;
    u32 control;

    if (enable) {
        for (i = 0; i < 10; i += 2) {
            range = 0;
            GX_SET(range, FOGRANGE_0, table->r[i]);
            GX_SET(range, FOGRANGE_1, table->r[i + 1]);
            GX_SET(range, BP_ID, BP_FOG_RANGE + i / 2);
            GX_LOAD_BP(range);
        }
    }

    control = 0;
    GX_SET(control, FOGRANGE_CENTER, center + (u16)GX_SCREEN_OFFSET);
    GX_SET(control, FOGRANGE_ENABLE, enable);
    GX_SET(control, BP_ID, BP_FOG_RANGE_CTRL);
    GX_LOAD_BP(control);
    GX_SENT_BP();
}

void GXSetBlendMode(GXBlendMode type, GXBlendFactor src, GXBlendFactor dst, GXLogicOp op) {
    u32 reg;
    u32 enable;

    reg = gx->blend;
    enable = type & 1; // blend and subtract are the odd modes
    GX_SET(reg, BLEND_SUBTRACT, type == GX_BM_SUBTRACT);
    GX_SET(reg, BLEND_ENABLE, enable);
    GX_SET(reg, BLEND_LOGIC_ENABLE, type == GX_BM_LOGIC);
    GX_SET(reg, BLEND_LOGIC_OP, op);
    GX_SET(reg, BLEND_SRC_FACTOR, src);
    GX_SET(reg, BLEND_DST_FACTOR, dst);
    GX_LOAD_BP(reg);
    gx->blend = reg;
    GX_SENT_BP();
}

void GXSetColorUpdate(GXBool enable) {
    u32 reg = gx->blend;
    GX_SET(reg, BLEND_COLOR_UPDATE, enable);
    GX_LOAD_BP(reg);
    gx->blend = reg;
    GX_SENT_BP();
}

void GXSetAlphaUpdate(GXBool enable) {
    u32 reg = gx->blend;
    GX_SET(reg, BLEND_ALPHA_UPDATE, enable);
    GX_LOAD_BP(reg);
    gx->blend = reg;
    GX_SENT_BP();
}

void GXSetZMode(GXBool compare, GXCompare func, GXBool update) {
    u32 reg = gx->zmode;
    GX_SET(reg, ZMODE_COMPARE, compare);
    GX_SET(reg, ZMODE_FUNC, func);
    GX_SET(reg, ZMODE_UPDATE, update);
    GX_LOAD_BP(reg);
    gx->zmode = reg;
    GX_SENT_BP();
}

void GXSetZCompLoc(GXBool beforeTexture) {
    GX_SET(gx->pixelCtrl, PIXELCTRL_Z_BEFORE_TEX, beforeTexture);
    GX_LOAD_BP(gx->pixelCtrl);
    GX_SENT_BP();
}

void GXSetPixelFmt(GXPixelFmt pixelFmt, GXZFmt16 depthFmt) {
    static u32 p2f[] = {0, 1, 2, 3, 4, 4, 4, 5};
    u32 previous;
    GXBool antialias;

    previous = gx->pixelCtrl;
    GX_SET(gx->pixelCtrl, PIXELCTRL_FORMAT, p2f[pixelFmt]);
    GX_SET(gx->pixelCtrl, PIXELCTRL_DEPTH_FORMAT, depthFmt);

    if (previous != gx->pixelCtrl) {
        GX_LOAD_BP(gx->pixelCtrl);
        antialias = pixelFmt == GX_PF_RGB565_Z16 ? GX_TRUE : GX_FALSE;
        GX_SET(gx->genMode, GENMODE_ANTIALIAS, antialias);
        gx->dirtyState |= GX_DIRTY_GEN_MODE;
    }

    if (p2f[pixelFmt] == PIXELCTRL_FORMAT_YUV) {
        GX_SET(gx->dstAlpha, DSTALPHA_YUV_PLANE, (pixelFmt - GX_PF_Y8) & 3);
        GX_SET(gx->dstAlpha, BP_ID, BP_DST_ALPHA);
        GX_LOAD_BP(gx->dstAlpha);
    }
    GX_SENT_BP();
}

void GXSetDither(GXBool enable) {
    u32 reg = gx->blend;
    GX_SET(reg, BLEND_DITHER, enable);
    GX_LOAD_BP(reg);
    gx->blend = reg;
    GX_SENT_BP();
}

void GXSetDstAlpha(GXBool enable, u8 alpha) {
    u32 reg = gx->dstAlpha;
    GX_SET(reg, DSTALPHA_VALUE, alpha);
    GX_SET(reg, DSTALPHA_ENABLE, enable);
    GX_LOAD_BP(reg);
    gx->dstAlpha = reg;
    GX_SENT_BP();
}

void GXSetFieldMask(GXBool odd, GXBool even) {
    u32 reg = 0;
    GX_SET(reg, FIELDMASK_EVEN, even);
    GX_SET(reg, FIELDMASK_ODD, odd);
    GX_SET(reg, BP_ID, BP_FIELD_MASK);
    GX_LOAD_BP(reg);
    GX_SENT_BP();
}

void GXSetFieldMode(GXBool fieldMode, GXBool halfAspect) {
    u32 reg;

    GX_SET(gx->linePoint, LINEPOINT_HALF_ASPECT, halfAspect);
    GX_LOAD_BP(gx->linePoint);

    __GXFlushTextureState();
    reg = GX_BITS(TEXFIELD_LOD, fieldMode) | GX_BITS(BP_ID, BP_TEX_FIELD_MODE);
    GX_LOAD_BP(reg);
    __GXFlushTextureState();
}
