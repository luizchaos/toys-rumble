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

void GDSetGenMode2(u8 texGenCount, u8 channelCount, u8 tevCount, u8 indirectCount, GXCullMode cullMode);
void GDSetCullMode(GXCullMode cullMode);
void GDSetTexCoordScale2(GXTexCoordID coord, u16 scaleS, GXBool biasS, GXBool wrapS, u16 scaleT, GXBool biasT,
                         GXBool wrapT);
void GDSetIndTexMtx(u32 id, const math::MTX34& matrix);
void GDResetCurrentMtx();
void GDSetCurrentMtx(const u32* ids); // For the eight texture coordinates
void GDLoadTexMtxImm3x3(const math::MTX33& matrix, u32 id);

} // namespace fifo
} // namespace g3d
} // namespace nw4r

#endif
