#include "revolution/gx/GXInternal.h"

extern double cos(double);
extern double sqrt(double);

#define PI 3.14159265358979323846f

// Distance of a specular light, far enough to have parallel rays
#define SPECULAR_DISTANCE 1.0E+18f

#define LIGHT_XF_WORDS 16

void GXInitLightAttn(GXLightObj* light, f32 a0, f32 a1, f32 a2, f32 k0, f32 k1, f32 k2) {
    GXLightObjData* data = (GXLightObjData*)light;
    data->a[0] = a0;
    data->a[1] = a1;
    data->a[2] = a2;
    data->k[0] = k0;
    data->k[1] = k1;
    data->k[2] = k2;
}

void GXInitLightAttnA(GXLightObj* light, f32 a0, f32 a1, f32 a2) {
    GXLightObjData* data = (GXLightObjData*)light;
    data->a[0] = a0;
    data->a[1] = a1;
    data->a[2] = a2;
}

void GXInitLightAttnK(GXLightObj* light, f32 k0, f32 k1, f32 k2) {
    GXLightObjData* data = (GXLightObjData*)light;
    data->k[0] = k0;
    data->k[1] = k1;
    data->k[2] = k2;
}

// The brightness inside the cone is a0 + a1 * c + a2 * c^2, where c is the cosine of the angle to the axis.
void GXInitLightSpot(GXLightObj* light, f32 cutoff, GXSpotFn func) {
    f32 radians;
    f32 d;
    f32 edge;
    f32 a0;
    f32 a1;
    f32 a2;
    GXLightObjData* data = (GXLightObjData*)light;

    if (cutoff <= 0.0f || cutoff > 90.0f) {
        func = GX_SP_OFF;
    }

    radians = cutoff * PI / 180.0f;
    edge = cos(radians);

    switch (func) {
        case GX_SP_FLAT:
            a0 = -1000.0f * edge;
            a1 = 1000.0f;
            a2 = 0.0f;
            break;
        case GX_SP_COS:
            a1 = 1.0f / (1.0f - edge);
            a0 = -edge * a1;
            a2 = 0.0f;
            break;
        case GX_SP_COS2:
            a2 = 1.0f / (1.0f - edge);
            a0 = 0.0f;
            a1 = -edge * a2;
            break;
        case GX_SP_SHARP:
            d = 1.0f / ((1.0f - edge) * (1.0f - edge));
            a0 = edge * (edge - 2.0f) * d;
            a1 = 2.0f * d;
            a2 = -d;
            break;
        case GX_SP_RING1:
            d = 1.0f / ((1.0f - edge) * (1.0f - edge));
            a2 = -4.0f * d;
            a0 = a2 * edge;
            a1 = 4.0f * (1.0f + edge) * d;
            break;
        case GX_SP_RING2:
            d = 1.0f / ((1.0f - edge) * (1.0f - edge));
            a0 = 1.0f - 2.0f * edge * edge * d;
            a1 = 4.0f * edge * d;
            a2 = -2.0f * d;
            break;
        case GX_SP_OFF:
        default:
            a0 = 1.0f;
            a1 = 0.0f;
            a2 = 0.0f;
            break;
    }

    data->a[0] = a0;
    data->a[1] = a1;
    data->a[2] = a2;
}

// The light is divided by k0 + k1 * d + k2 * d^2 at the distance d.
void GXInitLightDistAttn(GXLightObj* light, f32 refDist, f32 refBrightness, GXDistAttnFn func) {
    f32 k0;
    f32 k1;
    f32 k2;
    GXLightObjData* data = (GXLightObjData*)light;

    if (refDist < 0.0f) {
        func = GX_DA_OFF;
    }
    if (refBrightness <= 0.0f || refBrightness >= 1.0f) {
        func = GX_DA_OFF;
    }

    switch (func) {
        case GX_DA_GENTLE:
            k0 = 1.0f;
            k1 = (1.0f - refBrightness) / (refBrightness * refDist);
            k2 = 0.0f;
            break;
        case GX_DA_MEDIUM:
            k0 = 1.0f;
            k1 = 0.5f * (1.0f - refBrightness) / (refBrightness * refDist);
            k2 = 0.5f * (1.0f - refBrightness) / (refBrightness * refDist * refDist);
            break;
        case GX_DA_STEEP:
            k0 = 1.0f;
            k1 = 0.0f;
            k2 = (1.0f - refBrightness) / (refBrightness * refDist * refDist);
            break;
        case GX_DA_OFF:
        default:
            k0 = 1.0f;
            k1 = 0.0f;
            k2 = 0.0f;
            break;
    }

    data->k[0] = k0;
    data->k[1] = k1;
    data->k[2] = k2;
}

void GXInitLightPos(GXLightObj* light, f32 x, f32 y, f32 z) {
    GXLightObjData* data = (GXLightObjData*)light;
    data->pos[0] = x;
    data->pos[1] = y;
    data->pos[2] = z;
}

void GXGetLightPos(const GXLightObj* light, f32* x, f32* y, f32* z) {
    const GXLightObjData* data = (const GXLightObjData*)light;
    *x = data->pos[0];
    *y = data->pos[1];
    *z = data->pos[2];
}

// The hardware wants the direction towards the light.
void GXInitLightDir(GXLightObj* light, f32 x, f32 y, f32 z) {
    GXLightObjData* data = (GXLightObjData*)light;
    data->dir[0] = -x;
    data->dir[1] = -y;
    data->dir[2] = -z;
}

void GXGetLightDir(const GXLightObj* light, f32* x, f32* y, f32* z) {
    const GXLightObjData* data = (const GXLightObjData*)light;
    *x = -data->dir[0];
    *y = -data->dir[1];
    *z = -data->dir[2];
}

// A specular light keeps in its direction the half-way vector between the light and the viewer, who is on the z axis.
void GXInitSpecularDir(GXLightObj* light, f32 x, f32 y, f32 z) {
    f32 scale;
    f32 halfX;
    f32 halfY;
    f32 halfZ;
    GXLightObjData* data = (GXLightObjData*)light;

    halfX = -x;
    halfY = -y;
    halfZ = -z + 1.0f;
    scale = halfX * halfX + halfY * halfY + halfZ * halfZ;
    if (scale != 0.0f) {
        scale = 1.0f / (f32)sqrt(scale);
    }

    data->dir[0] = halfX * scale;
    data->dir[1] = halfY * scale;
    data->dir[2] = halfZ * scale;
    data->pos[0] = x * -SPECULAR_DISTANCE;
    data->pos[1] = y * -SPECULAR_DISTANCE;
    data->pos[2] = z * -SPECULAR_DISTANCE;
}

void GXInitLightColor(GXLightObj* light, GXColor color) {
    GXLightObjData* data = (GXLightObjData*)light;
    data->color = *(u32*)&color;
}

static inline u32 LightIndex(GXLightID id) {
    u32 zeros = __cntlzw(id);
    return 31 - zeros;
}

#pragma optimizewithasm off

static inline void WriteLight(const register GXLightObjData* data, register void* fifo) {
    register u32 zero;
    register u32 color;
    register f32 a01;
    register f32 a2k0;
    register f32 k12;
    register f32 pos01;
    register f32 pos2dir0;
    register f32 dir12;

    // clang-format off
    asm {
        lwz color, GXLightObjData.color(data)
        xor zero, zero, zero
        psq_l a01, 0x10(data), 0, 0
        psq_l a2k0, 0x18(data), 0, 0
        psq_l k12, 0x20(data), 0, 0
        psq_l pos01, 0x28(data), 0, 0
        psq_l pos2dir0, 0x30(data), 0, 0
        psq_l dir12, 0x38(data), 0, 0
        stw zero, 0(fifo)
        stw zero, 0(fifo)
        stw zero, 0(fifo)
        stw color, 0(fifo)
        psq_st a01, 0(fifo), 0, 0
        psq_st a2k0, 0(fifo), 0, 0
        psq_st k12, 0(fifo), 0, 0
        psq_st pos01, 0(fifo), 0, 0
        psq_st pos2dir0, 0(fifo), 0, 0
        psq_st dir12, 0(fifo), 0, 0
    }
    // clang-format on
}

void GXLoadLightObjImm(const GXLightObj* light, GXLightID id) {
    u32 addr;
    u32 index;
    const GXLightObjData* data = (const GXLightObjData*)light;

    index = LightIndex(id);
    index &= 7;
    addr = XF_MEM_LIGHTS + index * LIGHT_XF_WORDS;
    GX_PUT8(FIFO_CMD_LOAD_XF);
    GX_PUT32(GX_XF_HEADER(addr, LIGHT_XF_WORDS));
    WriteLight(data, (void*)GX_FIFO_ADDRESS);
    GX_SENT_XF();
}

#pragma optimizewithasm reset

void GXSetChanAmbColor(GXChannelID chan, GXColor color) {
    u32 reg = 0;
    u32 rgb;
    u32 index;

    switch (chan) {
        case GX_COLOR0:
            reg = gx->ambColor[0];
            rgb = *(u32*)&color >> 8;
            GX_SET(reg, XF_COLOR_RGB, rgb);
            index = 0;
            break;
        case GX_COLOR1:
            reg = gx->ambColor[1];
            rgb = *(u32*)&color >> 8;
            GX_SET(reg, XF_COLOR_RGB, rgb);
            index = 1;
            break;
        case GX_ALPHA0:
            reg = gx->ambColor[0];
            GX_SET(reg, XF_COLOR_ALPHA, color.a);
            index = 0;
            break;
        case GX_ALPHA1:
            reg = gx->ambColor[1];
            GX_SET(reg, XF_COLOR_ALPHA, color.a);
            index = 1;
            break;
        case GX_COLOR0A0:
            reg = *(u32*)&color;
            index = 0;
            break;
        case GX_COLOR1A1:
            reg = *(u32*)&color;
            index = 1;
            break;
        default:
            return;
    }

    gx->dirtyState |= GX_DIRTY_AMB_COLOR0 << index;
    gx->ambColor[index] = reg;
}

void GXSetChanMatColor(GXChannelID chan, GXColor color) {
    u32 reg = 0;
    u32 rgb;
    u32 index;

    switch (chan) {
        case GX_COLOR0:
            reg = gx->matColor[0];
            rgb = *(u32*)&color >> 8;
            GX_SET(reg, XF_COLOR_RGB, rgb);
            index = 0;
            break;
        case GX_COLOR1:
            reg = gx->matColor[1];
            rgb = *(u32*)&color >> 8;
            GX_SET(reg, XF_COLOR_RGB, rgb);
            index = 1;
            break;
        case GX_ALPHA0:
            reg = gx->matColor[0];
            GX_SET(reg, XF_COLOR_ALPHA, color.a);
            index = 0;
            break;
        case GX_ALPHA1:
            reg = gx->matColor[1];
            GX_SET(reg, XF_COLOR_ALPHA, color.a);
            index = 1;
            break;
        case GX_COLOR0A0:
            reg = *(u32*)&color;
            index = 0;
            break;
        case GX_COLOR1A1:
            reg = *(u32*)&color;
            index = 1;
            break;
        default:
            return;
    }

    gx->dirtyState |= GX_DIRTY_MAT_COLOR0 << index;
    gx->matColor[index] = reg;
}

void GXSetNumChans(u8 count) {
    GX_SET(gx->genMode, GENMODE_NUM_CHANS, count);
    gx->dirtyState |= GX_DIRTY_NUM_CHANS | GX_DIRTY_GEN_MODE;
}

void GXSetChanCtrl(GXChannelID chan, GXBool enable, GXColorSrc ambSrc, GXColorSrc matSrc, u32 lights,
                   GXDiffuseFn diffuse, GXAttnFn attenuation) {
    u32 reg;
    u32 index;

    index = chan & 3;
    reg = 0;
    GX_SET(reg, CHAN_ENABLE, enable);
    GX_SET(reg, CHAN_MAT_SRC, matSrc);
    GX_SET(reg, CHAN_AMB_SRC, ambSrc);
    GX_SET(reg, CHAN_DIFFUSE, attenuation == GX_AF_SPEC ? GX_DF_NONE : diffuse);
    GX_SET(reg, CHAN_ATTN_ENABLE, attenuation != GX_AF_NONE);
    GX_SET(reg, CHAN_ATTN_SPOT, attenuation != GX_AF_SPEC);
    GX_SET(reg, CHAN_LIGHTS_LO, lights & 0x0F);
    GX_SET(reg, CHAN_LIGHTS_HI, (lights & 0xF0) >> 4);
    gx->chanCtrl[index] = reg;
    gx->dirtyState |= GX_DIRTY_CHAN_CTRL0 << index;

    if (chan == GX_COLOR0A0) {
        gx->chanCtrl[GX_ALPHA0] = reg;
        gx->dirtyState |= GX_DIRTY_CHAN_CTRL0 | GX_DIRTY_CHAN_CTRL2;
    } else if (chan == GX_COLOR1A1) {
        gx->chanCtrl[GX_ALPHA1] = reg;
        gx->dirtyState |= GX_DIRTY_CHAN_CTRL1 | GX_DIRTY_CHAN_CTRL3;
    }
}
