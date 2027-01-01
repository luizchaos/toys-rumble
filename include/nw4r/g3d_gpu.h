#ifndef NW4R_G3D_GPU_H
#define NW4R_G3D_GPU_H

#include "nw4r/math.h"
#include "revolution/gx.h"
#include "revolution/gx/GXFifoPort.h"
#include "revolution/gx/GXRegs.h"

// Commands that the 3D library writes in the FIFO without GX

namespace nw4r {
namespace g3d {
namespace fifo {

// The culling as the hardware has it, where the front and the back are the other way around
static const u8 HARDWARE_CULL_MODES[] = {0, 2, 1, 3};

inline void LoadBPCmd(u32 value) {
    GX_PUT8(FIFO_CMD_LOAD_BP);
    GX_PUT32(value);
}

inline void LoadCPCmd(u8 address, u32 value) {
    GX_PUT8(FIFO_CMD_LOAD_CP);
    GX_PUT8(address);
    GX_PUT32(value);
}

inline void LoadXFCmd(u16 address, u32 value) {
    GX_PUT8(FIFO_CMD_LOAD_XF);
    GX_PUT16(0);
    GX_PUT16(address);
    GX_PUT32(value);
}

// `count` values of 32 bits go after this
inline void LoadXFCmdHdr(u16 address, u8 count) {
    GX_PUT8(FIFO_CMD_LOAD_XF);
    GX_PUT16(count - 1);
    GX_PUT16(address);
}

// Only the part of the rasterizer
inline void GDSetGenMode2Ex_BP(u8 texGenCount, u8 channelCount, u8 tevCount, u8 indirectCount, GXCullMode cullMode) {
    LoadBPCmd(BP_WRITE_MASK << 24 | GX_BITS(GENMODE_NUM_TEX_GENS, 0xF) | GX_BITS(GENMODE_NUM_CHANS, 3) |
              GX_BITS(GENMODE_NUM_TEV_STAGES, 0xF) | GX_BITS(GENMODE_CULL, 3) | GX_BITS(GENMODE_NUM_IND_STAGES, 7));
    LoadBPCmd(texGenCount << 0 | channelCount << 4 | (tevCount - 1) << 10 | HARDWARE_CULL_MODES[cullMode] << 14 |
              indirectCount << 16 | BP_GEN_MODE << 24);
}

void GDSetGenMode2(u8 texGenCount, u8 channelCount, u8 tevCount, u8 indirectCount, GXCullMode cullMode);
void GDSetCullMode(GXCullMode cullMode);
void GDSetTexCoordScale2(GXTexCoordID coord, u16 scaleS, GXBool biasS, GXBool wrapS, u16 scaleT, GXBool biasT,
                         GXBool wrapT);
void GDSetIndTexMtx(u32 id, const math::MTX34& matrix);
void GDResetCurrentMtx();
void GDSetCurrentMtx(const u32* ids); // For the eight texture coordinates
void GDLoadTexMtxImm3x3(const math::MTX33& matrix, u32 id);

// The lights of a channel are in two parts of its register
inline void GDSetChanCtrl(GXChannelID channel, u32 control, u32 lights) {
    control &= ~(GX_BITS(CHAN_LIGHTS_LO, 0xF) | GX_BITS(CHAN_LIGHTS_HI, 0xF));
    control |= (lights & 0xF) << 2 | ((lights >> 4) & 0xF) << 11;
    LoadXFCmd(XF_REG_CHAN_CTRL + (channel & 3), control);
}

inline void GDSetChanCtrlLightOff(GXChannelID channel, u32 control, u32 lights) {
    control &= ~(GX_BITS(CHAN_LIGHTS_LO, 0xF) | GX_BITS(CHAN_LIGHTS_HI, 0xF) | GX_BITS(CHAN_ENABLE, 1));
    control |= (lights & 0xF) << 2 | ((lights >> 4) & 0xF) << 11;
    LoadXFCmd(XF_REG_CHAN_CTRL + (channel & 3), control);
}

inline void GDSetChanAmbColor(GXChannelID channel, GXColor color) {
    LoadXFCmd(XF_REG_AMB_COLOR0 + (channel & 1), *reinterpret_cast<u32*>(&color));
}

inline void GDSetChanMatColor(GXChannelID channel, GXColor color) {
    LoadXFCmd(XF_REG_MAT_COLOR0 + (channel & 1), *reinterpret_cast<u32*>(&color));
}

} // namespace fifo
} // namespace g3d
} // namespace nw4r

#endif
