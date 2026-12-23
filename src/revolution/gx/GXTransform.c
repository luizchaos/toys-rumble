#include "revolution/gx/GXInternal.h"

#define FIFO ((volatile void*)GX_FIFO_ADDRESS)

#pragma optimizewithasm off

// clang-format off

static void WriteProjPS(const register f32 values[6], register volatile void* fifo) {
    register f32 v01, v23, v45;

    asm {
        psq_l v01, 0x00(values), 0, 0
        psq_l v23, 0x08(values), 0, 0
        psq_l v45, 0x10(values), 0, 0
        psq_st v01, 0(fifo), 0, 0
        psq_st v23, 0(fifo), 0, 0
        psq_st v45, 0(fifo), 0, 0
    }
}

static void Copy6Floats(const register f32 src[6], register f32 dst[6]) {
    register f32 v01, v23, v45;

    asm {
        psq_l v01, 0x00(src), 0, 0
        psq_l v23, 0x08(src), 0, 0
        psq_l v45, 0x10(src), 0, 0
        psq_st v01, 0x00(dst), 0, 0
        psq_st v23, 0x08(dst), 0, 0
        psq_st v45, 0x10(dst), 0, 0
    }
}

// clang-format on

void __GXSetProjection(void) {
    GX_PUT8(FIFO_CMD_LOAD_XF);
    GX_PUT32(GX_XF_HEADER(XF_REG_PROJECTION, 7));
    WriteProjPS(gx->projMtx, FIFO);
    GX_PUT32(gx->projType);
}

// Only the six elements that are not constant are kept.
void GXSetProjection(const f32 mtx[4][4], GXProjectionType type) {
    gx->projType = type;
    gx->projMtx[0] = mtx[0][0];
    gx->projMtx[2] = mtx[1][1];
    gx->projMtx[4] = mtx[2][2];
    gx->projMtx[5] = mtx[2][3];
    if (type == GX_ORTHOGRAPHIC) {
        gx->projMtx[1] = mtx[0][3];
        gx->projMtx[3] = mtx[1][3];
    } else {
        gx->projMtx[1] = mtx[0][2];
        gx->projMtx[3] = mtx[1][2];
    }
    gx->dirtyState |= GX_DIRTY_PROJECTION;
}

void GXSetProjectionv(const f32* values) {
    gx->projType = values[0] == 0.0f ? GX_PERSPECTIVE : GX_ORTHOGRAPHIC;
    Copy6Floats(&values[1], gx->projMtx);
    gx->dirtyState |= GX_DIRTY_PROJECTION;
}

void GXGetProjectionv(f32* values) {
    values[0] = gx->projType ? 1.0f : 0.0f;
    Copy6Floats(gx->projMtx, &values[1]);
}

// clang-format off

static void WriteMTXPS3x3from3x4(register void* mtx, register volatile void* fifo) {
    register f32 row0xy, row0z, row1xy, row1z, row2xy, row2z;

    asm {
        psq_l row0xy, 0x00(mtx), 0, 0
        lfs row0z, 0x08(mtx)
        psq_l row1xy, 0x10(mtx), 0, 0
        lfs row1z, 0x18(mtx)
        psq_l row2xy, 0x20(mtx), 0, 0
        lfs row2z, 0x28(mtx)
        psq_st row0xy, 0(fifo), 0, 0
        stfs row0z, 0(fifo)
        psq_st row1xy, 0(fifo), 0, 0
        stfs row1z, 0(fifo)
        psq_st row2xy, 0(fifo), 0, 0
        stfs row2z, 0(fifo)
    }
}

static void WriteMTXPS4x3(const register f32 mtx[3][4], register volatile void* fifo) {
    register f32 row0xy, row0zw, row1xy, row1zw, row2xy, row2zw;

    asm {
        psq_l row0xy, 0x00(mtx), 0, 0
        psq_l row0zw, 0x08(mtx), 0, 0
        psq_l row1xy, 0x10(mtx), 0, 0
        psq_l row1zw, 0x18(mtx), 0, 0
        psq_l row2xy, 0x20(mtx), 0, 0
        psq_l row2zw, 0x28(mtx), 0, 0
        psq_st row0xy, 0(fifo), 0, 0
        psq_st row0zw, 0(fifo), 0, 0
        psq_st row1xy, 0(fifo), 0, 0
        psq_st row1zw, 0(fifo), 0, 0
        psq_st row2xy, 0(fifo), 0, 0
        psq_st row2zw, 0(fifo), 0, 0
    }
}

static void WriteMTXPS4x2(const register f32 mtx[3][4], register volatile void* fifo) {
    register f32 row0xy, row0zw, row1xy, row1zw;

    asm {
        psq_l row0xy, 0x00(mtx), 0, 0
        psq_l row0zw, 0x08(mtx), 0, 0
        psq_l row1xy, 0x10(mtx), 0, 0
        psq_l row1zw, 0x18(mtx), 0, 0
        psq_st row0xy, 0(fifo), 0, 0
        psq_st row0zw, 0(fifo), 0, 0
        psq_st row1xy, 0(fifo), 0, 0
        psq_st row1zw, 0(fifo), 0, 0
    }
}

// clang-format on

void GXLoadPosMtxImm(const f32 mtx[3][4], u32 id) {
    u32 header;
    u32 addr;

    addr = id * 4;
    header = GX_XF_HEADER(addr, 12);
    GX_PUT8(FIFO_CMD_LOAD_XF);
    GX_PUT32(header);
    WriteMTXPS4x3(mtx, FIFO);
}

void GXLoadPosMtxIndx(u16 index, u32 id) {
    u32 addr;
    u32 reg;

    addr = id * 4;
    reg = 0;
    GX_SET(reg, XF_INDEX_ADDR, addr);
    GX_SET(reg, XF_INDEX_COUNT, 12 - 1);
    GX_SET(reg, XF_INDEX_INDEX, index);
    GX_PUT8(FIFO_CMD_LOAD_XF_INDEX_A);
    GX_PUT32(reg);
}

void GXLoadNrmMtxImm(const f32 mtx[3][4], u32 id) {
    u32 header;
    u32 addr;

    addr = XF_MEM_NORMALS + id * 3;
    header = GX_XF_HEADER(addr, 9);
    GX_PUT8(FIFO_CMD_LOAD_XF);
    GX_PUT32(header);
    WriteMTXPS3x3from3x4((void*)mtx, FIFO);
}

void GXLoadNrmMtxIndx3x3(u16 index, u32 id) {
    u32 addr;
    u32 reg;

    addr = XF_MEM_NORMALS + id * 3;
    reg = 0;
    GX_SET(reg, XF_INDEX_ADDR, addr);
    GX_SET(reg, XF_INDEX_COUNT, 9 - 1);
    GX_SET(reg, XF_INDEX_INDEX, index);
    GX_PUT8(FIFO_CMD_LOAD_XF_INDEX_B);
    GX_PUT32(reg);
}

void GXSetCurrentMtx(u32 id) {
    GX_SET(gx->matrixIndexA, MTXIDX_A_POS, id);
    gx->dirtyState |= GX_DIRTY_MATRIX_INDEX;
}

void GXLoadTexMtxImm(const f32 mtx[3][4], u32 id, GXTexMtxType type) {
    u32 header;
    u32 addr;
    u32 count;

    if (id >= GX_PTTEXMTX0) {
        addr = XF_MEM_POST_TEX + (id - GX_PTTEXMTX0) * 4;
    } else {
        addr = id * 4;
    }
    count = type == GX_MTX2x4 ? 8 : 12;

    header = GX_XF_HEADER(addr, count);
    GX_PUT8(FIFO_CMD_LOAD_XF);
    GX_PUT32(header);
    if (type == GX_MTX3x4) {
        WriteMTXPS4x3(mtx, FIFO);
    } else {
        WriteMTXPS4x2(mtx, FIFO);
    }
}

void __GXSetViewport(void) {
    f32 scaleX;
    f32 scaleY;
    f32 scaleZ;
    f32 originX;
    f32 originY;
    f32 originZ;
    f32 nearZ;
    f32 farZ;
    u32 header;

    scaleX = gx->vpWidth / 2.0f;
    scaleY = -gx->vpHeight / 2.0f;
    originX = gx->vpLeft + gx->vpWidth / 2.0f + GX_SCREEN_OFFSET;
    originY = gx->vpTop + gx->vpHeight / 2.0f + GX_SCREEN_OFFSET;
    nearZ = gx->vpNearZ * gx->zScale;
    farZ = gx->vpFarZ * gx->zScale;
    scaleZ = farZ - nearZ;
    originZ = farZ + gx->zOffset;

    header = GX_XF_HEADER(XF_REG_VIEWPORT, 6);
    GX_PUT8(FIFO_CMD_LOAD_XF);
    GX_PUT32(header);
    GX_PUTF(scaleX);
    GX_PUTF(scaleY);
    GX_PUTF(scaleZ);
    GX_PUTF(originX);
    GX_PUTF(originY);
    GX_PUTF(originZ);
}

void GXSetViewportJitter(f32 left, f32 top, f32 width, f32 height, f32 nearZ, f32 farZ, u32 field) {
    if (field == 0) {
        top -= 0.5f;
    }
    gx->vpLeft = left;
    gx->vpTop = top;
    gx->vpWidth = width;
    gx->vpHeight = height;
    gx->vpNearZ = nearZ;
    gx->vpFarZ = farZ;
    gx->dirtyState |= GX_DIRTY_VIEWPORT;
}

void GXSetViewport(f32 left, f32 top, f32 width, f32 height, f32 nearZ, f32 farZ) {
    GXSetViewportJitter(left, top, width, height, nearZ, farZ, 1);
}

void GXSetScissor(u32 left, u32 top, u32 width, u32 height) {
    u32 minY;
    u32 minX;
    u32 maxY;
    u32 maxX;

    minY = top + (u32)GX_SCREEN_OFFSET;
    minX = left + (u32)GX_SCREEN_OFFSET;
    maxY = minY + height - 1;
    maxX = minX + width - 1;
    GX_SET(gx->scissorTL, SCISSOR_Y, minY);
    GX_SET(gx->scissorTL, SCISSOR_X, minX);
    GX_SET(gx->scissorBR, SCISSOR_Y, maxY);
    GX_SET(gx->scissorBR, SCISSOR_X, maxX);
    GX_LOAD_BP(gx->scissorTL);
    GX_LOAD_BP(gx->scissorBR);
    GX_SENT_BP();
}

void GXSetScissorBoxOffset(s32 x, s32 y) {
    u32 reg = 0;
    u32 halfX = (u32)(x + (u32)GX_SCREEN_OFFSET) >> 1;
    u32 halfY = (u32)(y + (u32)GX_SCREEN_OFFSET) >> 1;

    GX_SET(reg, SCISSOR_OFFSET_X, halfX);
    GX_SET(reg, SCISSOR_OFFSET_Y, halfY);
    GX_SET(reg, BP_ID, BP_SCISSOR_OFFSET);
    GX_LOAD_BP(reg);
    GX_SENT_BP();
}

void GXSetClipMode(GXClipMode mode) {
    GX_LOAD_XF(XF_REG_CLIP_DISABLE, mode);
    GX_SENT_XF();
}

void __GXSetMatrixIndex(GXAttr attr) {
    if (attr < GX_VA_TEX4MTXIDX) {
        GX_LOAD_CP(CP_REG_MATRIX_INDEX_A, gx->matrixIndexA);
        GX_LOAD_XF(XF_REG_MATRIX_INDEX_A, gx->matrixIndexA);
    } else {
        GX_LOAD_CP(CP_REG_MATRIX_INDEX_B, gx->matrixIndexB);
        GX_LOAD_XF(XF_REG_MATRIX_INDEX_B, gx->matrixIndexB);
    }
    GX_SENT_XF();
}

#pragma optimizewithasm reset
