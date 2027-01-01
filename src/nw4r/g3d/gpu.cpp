#include "nw4r/g3d_gpu.h"

namespace nw4r {
namespace g3d {
namespace fifo {
namespace {

// Each register of the rasterizer has its number in the top byte
const u32 GEN_MODE_MASK = GX_BITS(GENMODE_NUM_TEX_GENS, 0xF) | GX_BITS(GENMODE_NUM_CHANS, 3) |
                          GX_BITS(GENMODE_NUM_TEV_STAGES, 0xF) | GX_BITS(GENMODE_CULL, 3) |
                          GX_BITS(GENMODE_NUM_IND_STAGES, 7);

} // namespace

void GDSetGenMode2(u8 texGenCount, u8 channelCount, u8 tevCount, u8 indirectCount, GXCullMode cullMode) {
    LoadBPCmd(BP_WRITE_MASK << 24 | GEN_MODE_MASK);
    LoadBPCmd(texGenCount << 0 | channelCount << 4 | (tevCount - 1) << 10 | HARDWARE_CULL_MODES[cullMode] << 14 |
              indirectCount << 16 | BP_GEN_MODE << 24);
    LoadXFCmd(XF_REG_NUM_CHANS, channelCount);
    LoadXFCmd(XF_REG_NUM_TEX_GENS, texGenCount);
}

void GDSetCullMode(GXCullMode cullMode) {
    LoadBPCmd(BP_WRITE_MASK << 24 | GX_BITS(GENMODE_CULL, 3));
    LoadBPCmd(HARDWARE_CULL_MODES[cullMode] << 14);
}

void GDSetTexCoordScale2(GXTexCoordID coord, u16 scaleS, GXBool biasS, GXBool wrapS, u16 scaleT, GXBool biasT,
                         GXBool wrapT) {
    LoadBPCmd(BP_WRITE_MASK << 24 | 0xFFFF | 1 << 16 | 1 << 17);
    LoadBPCmd((scaleS - 1) << 0 | biasS << 16 | wrapS << 17 | (BP_COORD_SCALE_S + coord * 2) << 24);
    LoadBPCmd((scaleT - 1) << 0 | biasT << 16 | wrapT << 17 | (BP_COORD_SCALE_T + coord * 2) << 24);
}

// The hardware has 11 bits for each number, and one exponent for all of them
void GDSetIndTexMtx(u32 id, const math::MTX34& matrix) {
    float m00, m01, m02, m10, m11, m12;
    float a00, a01, a02, a10, a11, a12;
    s8 exponent = 0;

    m00 = matrix.m[0][0];
    m01 = matrix.m[0][1];
    m02 = matrix.m[0][2];
    m10 = matrix.m[1][0];
    m11 = matrix.m[1][1];
    m12 = matrix.m[1][2];
    a00 = math::FAbs(m00);
    a01 = math::FAbs(m01);
    a02 = math::FAbs(m02);
    a10 = math::FAbs(m10);
    a11 = math::FAbs(m11);
    a12 = math::FAbs(m12);

    if (a00 >= 1.0f || a01 >= 1.0f || a02 >= 1.0f || a10 >= 1.0f || a11 >= 1.0f || a12 >= 1.0f) {
        do {
            if (exponent >= 46) {
                break;
            }
            exponent++;
            m00 /= 2.0f;
            m01 /= 2.0f;
            m02 /= 2.0f;
            m10 /= 2.0f;
            m11 /= 2.0f;
            m12 /= 2.0f;
            a00 /= 2.0f;
            a01 /= 2.0f;
            a02 /= 2.0f;
            a10 /= 2.0f;
            a11 /= 2.0f;
            a12 /= 2.0f;
        } while (a00 >= 1.0f || a01 >= 1.0f || a02 >= 1.0f || a10 >= 1.0f || a11 >= 1.0f || a12 >= 1.0f);
    } else if (a00 < 0.5f && a01 < 0.5f && a02 < 0.5f && a10 < 0.5f && a11 < 0.5f && a12 < 0.5f) {
        do {
            exponent--;
            m00 *= 2.0f;
            m01 *= 2.0f;
            m02 *= 2.0f;
            m10 *= 2.0f;
            m11 *= 2.0f;
            m12 *= 2.0f;
            a00 *= 2.0f;
            a01 *= 2.0f;
            a02 *= 2.0f;
            a10 *= 2.0f;
            a11 *= 2.0f;
            a12 *= 2.0f;
            if (!(a00 < 0.5f) || !(a01 < 0.5f) || !(a02 < 0.5f) || !(a10 < 0.5f) || !(a11 < 0.5f) || !(a12 < 0.5f)) {
                break;
            }
        } while (exponent > -17);
    }
    exponent += 17;

    LoadBPCmd(static_cast<u32>((static_cast<int>(1024.0f * m00) & 0x7FF) << 0) |
              static_cast<u32>((static_cast<int>(1024.0f * m10) & 0x7FF) << 11) |
              static_cast<u32>((exponent >> 0 & 3) << 22) | static_cast<u32>((id + BP_IND_MTX_A) << 24));
    LoadBPCmd(static_cast<u32>((static_cast<int>(1024.0f * m01) & 0x7FF) << 0) |
              static_cast<u32>((static_cast<int>(1024.0f * m11) & 0x7FF) << 11) |
              static_cast<u32>((exponent >> 2 & 3) << 22) | static_cast<u32>((id + BP_IND_MTX_B) << 24));
    LoadBPCmd(static_cast<u32>((static_cast<int>(1024.0f * m02) & 0x7FF) << 0) |
              static_cast<u32>((static_cast<int>(1024.0f * m12) & 0x7FF) << 11) |
              static_cast<u32>((exponent >> 4 & 3) << 22) | static_cast<u32>((id + BP_IND_MTX_C) << 24));
}

void GDResetCurrentMtx() {
    u32 first = GX_PNMTX0 << 0 | GX_IDENTITY << 6 | GX_IDENTITY << 12 | GX_IDENTITY << 18 | GX_IDENTITY << 24;
    u32 second = GX_IDENTITY << 0 | GX_IDENTITY << 6 | GX_IDENTITY << 12 | GX_IDENTITY << 18;
    LoadCPCmd(CP_REG_MATRIX_INDEX_A, first);
    LoadCPCmd(CP_REG_MATRIX_INDEX_B, second);
    LoadXFCmdHdr(XF_REG_MATRIX_INDEX_A, 2);
    GX_PUT32(first);
    GX_PUT32(second);
}

void GDSetCurrentMtx(const u32* ids) {
    u32 first = ids[0] << 6 | ids[1] << 12 | ids[2] << 18 | ids[3] << 24;
    u32 second = ids[4] << 0 | ids[5] << 6 | ids[6] << 12 | ids[7] << 18;
    LoadXFCmdHdr(XF_REG_MATRIX_INDEX_A, 2);
    GX_PUT32(first);
    GX_PUT32(second);
}

void GDLoadTexMtxImm3x3(const math::MTX33& matrix, u32 id) {
    math::MTX34 complete;
    const math::MTX33* source = &matrix;
    complete.m[0][0] = source->m[0][0];
    complete.m[0][1] = source->m[0][1];
    complete.m[0][2] = source->m[0][2];
    complete.m[0][3] = 0.0f;
    complete.m[1][0] = source->m[1][0];
    complete.m[1][1] = source->m[1][1];
    complete.m[1][2] = source->m[1][2];
    complete.m[1][3] = 0.0f;
    complete.m[2][0] = source->m[2][0];
    complete.m[2][1] = source->m[2][1];
    complete.m[2][2] = source->m[2][2];
    complete.m[2][3] = 0.0f;
    GXLoadTexMtxImm(complete, id, GX_MTX3x4);
}

} // namespace fifo
} // namespace g3d
} // namespace nw4r
