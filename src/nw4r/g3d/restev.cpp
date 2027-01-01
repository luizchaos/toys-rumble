#include "nw4r/g3d_res.h"
#include "revolution/base/PPCArch.h"
#include "revolution/gx/GXRegs.h"

namespace nw4r {
namespace g3d {

namespace {

const int STAGES_PER_PART = 2;

enum {
    CHANNEL_COUNT = 8,

    // The bits of a register that each function writes, with the number of the register
    BP_ID_MASK = 0xFF000000,
    COLOR_IN_MASK = BP_ID_MASK | 0xFFFF,
    SWAP_MASK = BP_ID_MASK | 0xF,
    ALPHA_IN_MASK = BP_ID_MASK | 0xFFF0,
    OP_MASK = BP_ID_MASK | 0xFF0000,
    ORDER_STAGE_MASK = 0x3FF,
    ORDER_ODD_SHIFT = 12,
    KONST_COLOR_MASK = 0x1F,
};

} // namespace

void ResTev::GXSetTevSwapMode(GXTevStageID stage, GXTevSwapSel rasterTable, GXTevSwapSel textureTable) {
    u8* command = ref().list.stages[stage / STAGES_PER_PART].alphaCombiners[stage % STAGES_PER_PART];
    detail::ResWriteBPCmd(command,
                          GX_BITS(TEVALPHA_RAS_SWAP, rasterTable) | GX_BITS(TEVALPHA_TEX_SWAP, textureTable) |
                              GX_BITS(BP_ID, BP_TEV_ALPHA + stage * 2),
                          SWAP_MASK);
}

void ResTev::GXSetTevAlphaIn(GXTevStageID stage, GXTevAlphaArg a, GXTevAlphaArg b, GXTevAlphaArg c, GXTevAlphaArg d) {
    u8* command = ref().list.stages[stage / STAGES_PER_PART].alphaCombiners[stage % STAGES_PER_PART];
    detail::ResWriteBPCmd(command,
                          (d << 4) | (c << 7) | (b << 10) | (a << 13) | ((BP_TEV_ALPHA + stage * 2) << 24),
                          ALPHA_IN_MASK);
}

void ResTev::GXSetTevAlphaOp(GXTevStageID stage, GXTevOp op, GXTevBias bias, GXTevScale scale, GXBool clamp,
                             GXTevRegID result) {
    u8* command = ref().list.stages[stage / STAGES_PER_PART].alphaCombiners[stage % STAGES_PER_PART];
    if (op <= GX_TEV_SUB) {
        detail::ResWriteBPCmd(command,
                              GX_BITS(TEVOP_BIAS, bias) | GX_BITS(TEVOP_SUBTRACT, op & 1) |
                                  GX_BITS(TEVOP_CLAMP, clamp) | GX_BITS(TEVOP_SCALE, scale) |
                                  GX_BITS(TEVOP_DEST, result) | GX_BITS(BP_ID, BP_TEV_ALPHA + stage * 2),
                              OP_MASK);
    } else {
        // The comparisons take the bits of the scale
        detail::ResWriteBPCmd(command,
                              GX_BITS(TEVOP_BIAS, 3) | GX_BITS(TEVOP_SUBTRACT, op & 1) |
                                  GX_BITS(TEVOP_CLAMP, clamp) | ((op & 6) << 19) | GX_BITS(TEVOP_DEST, result) |
                                  GX_BITS(BP_ID, BP_TEV_ALPHA + stage * 2),
                              OP_MASK);
    }
}

void ResTev::GXSetTevKColorSel(GXTevStageID stage, GXTevKColorSel color) {
    u8* command = ref().list.stages[stage / STAGES_PER_PART].constantColors[0];
    u32 shift = (stage & 1) ? 14 : 4;
    u32 mask = KONST_COLOR_MASK << shift;
    detail::ResWriteSSMask(command, mask);
    detail::ResWriteBPCmd(&command[RES_BP_COMMAND_SIZE],
                          GX_BITS(BP_ID, BP_TEV_KSEL + stage / STAGES_PER_PART) | (color << shift),
                          BP_ID_MASK | mask);
}

bool ResTev::GXGetTevOrder(GXTevStageID stage, GXTexCoordID* coordinate, GXTexMapID* map,
                           GXChannelID* channel) const {
    static const GXChannelID CHANNELS[CHANNEL_COUNT] = {
        GX_COLOR0A0,   GX_COLOR1A1,   GX_COLOR_NULL,  GX_COLOR_NULL,
        GX_COLOR_NULL, GX_ALPHA_BUMP, GX_ALPHA_BUMPN, GX_COLOR_ZERO,
    };
    const u8* command = ref().list.stages[stage / STAGES_PER_PART].order;
    if (command[0] == 0) {
        return false;
    }
    u32 value;
    detail::ResReadBPCmd(command, &value);
    bool hasTexture;
    GXTexCoordID stageCoordinate;
    GXTexMapID stageMap;
    GXChannelID stageChannel;
    if (stage & 1) {
        stageChannel = CHANNELS[RES_GET(value, TEVORDER_COLOR1)];
        stageCoordinate = static_cast<GXTexCoordID>(RES_GET(value, TEVORDER_COORD1));
        hasTexture = RES_GET(value, TEVORDER_ENABLE1);
        stageMap = static_cast<GXTexMapID>(RES_GET(value, TEVORDER_MAP1));
    } else {
        stageChannel = CHANNELS[RES_GET(value, TEVORDER_COLOR0)];
        stageCoordinate = static_cast<GXTexCoordID>(RES_GET(value, TEVORDER_COORD0));
        hasTexture = RES_GET(value, TEVORDER_ENABLE0);
        stageMap = static_cast<GXTexMapID>(RES_GET(value, TEVORDER_MAP0));
    }
    if (coordinate != NULL) {
        *coordinate = stageCoordinate;
    }
    if (channel != NULL) {
        *channel = stageChannel;
    }
    if (!hasTexture) {
        stageMap = GX_TEXMAP_NULL;
    }
    if (map != NULL) {
        *map = stageMap;
    }
    return true;
}

void ResTev::GXSetTevOrder(GXTevStageID stage, GXTexCoordID coordinate, GXTexMapID map, GXChannelID channel) {
    static u8 CHANNEL_COLORS[] = {0, 1, 0, 1, 0, 1, 7, 5, 6, 0, 0, 0, 0, 0, 0, 7};
    (void)0;
    (void)0;
    GXTexCoordID oldCoordinate;
    GXTexMapID oldMap;
    if (GXGetTevOrder(stage, &oldCoordinate, &oldMap, NULL)) {
        if (oldCoordinate != GX_TEXCOORD_NULL && oldMap != GX_TEXMAP_NULL) {
            ref().maps[oldCoordinate] = GX_TEXMAP_NULL;
        }
    }
    if (coordinate != GX_TEXCOORD_NULL) {
        ref().maps[coordinate] = map;
    }
    u8* command = ref().list.stages[stage / STAGES_PER_PART].order;
    u32 shift = (stage & 1) ? ORDER_ODD_SHIFT : 0;
    u32 mask = BP_ID_MASK | (ORDER_STAGE_MASK << shift);
    u32 value = GX_BITS(TEVORDER_MAP0, map & 7) | GX_BITS(TEVORDER_COORD0, coordinate & 7) |
                GX_BITS(TEVORDER_ENABLE0, map != GX_TEXMAP_NULL && !(map & GX_TEX_DISABLE)) |
                GX_BITS(TEVORDER_COLOR0, CHANNEL_COLORS[channel & 0xF]);
    value <<= shift;
    value |= GX_BITS(BP_ID, BP_TEV_ORDER + stage / STAGES_PER_PART);
    detail::ResWriteBPCmd(command, value, mask);
}

void ResTev::GXSetTevColorIn(GXTevStageID stage, GXTevColorArg a, GXTevColorArg b, GXTevColorArg c, GXTevColorArg d) {
    u8* command = ref().list.stages[stage / STAGES_PER_PART].colorCombiners[stage % STAGES_PER_PART];
    detail::ResWriteBPCmd(command,
                          GX_BITS(TEVCOLOR_D, d) | GX_BITS(TEVCOLOR_C, c) | GX_BITS(TEVCOLOR_B, b) |
                              GX_BITS(TEVCOLOR_A, a) | GX_BITS(BP_ID, BP_TEV_COLOR + stage * 2),
                          COLOR_IN_MASK);
}

void ResTev::GXSetTevColorOp(GXTevStageID stage, GXTevOp op, GXTevBias bias, GXTevScale scale, GXBool clamp,
                             GXTevRegID result) {
    u8* command = ref().list.stages[stage / STAGES_PER_PART].colorCombiners[stage % STAGES_PER_PART];
    if (op <= GX_TEV_SUB) {
        detail::ResWriteBPCmd(command,
                              GX_BITS(TEVOP_BIAS, bias) | GX_BITS(TEVOP_SUBTRACT, op & 1) |
                                  GX_BITS(TEVOP_CLAMP, clamp) | GX_BITS(TEVOP_SCALE, scale) |
                                  GX_BITS(TEVOP_DEST, result) | GX_BITS(BP_ID, BP_TEV_COLOR + stage * 2),
                              OP_MASK);
    } else {
        detail::ResWriteBPCmd(command,
                              GX_BITS(TEVOP_BIAS, 3) | GX_BITS(TEVOP_SUBTRACT, op & 1) |
                                  GX_BITS(TEVOP_CLAMP, clamp) | ((op & 6) << 19) | GX_BITS(TEVOP_DEST, result) |
                                  GX_BITS(BP_ID, BP_TEV_COLOR + stage * 2),
                              OP_MASK);
    }
}

void ResTev::SetNumTevStages(u8 count) {
    if (count < 1 || count > GX_MAX_TEVSTAGE) {
        return;
    }
    ResTevData& data = ref();
    if (data.stageCount > count) {
        u32 i;
        for (i = count; i < data.stageCount; i++) {
            GXSetTevOrder(static_cast<GXTevStageID>(i), GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
        }
        for (i = (count + 1) / STAGES_PER_PART; i < static_cast<u32>(data.stageCount + 1) / STAGES_PER_PART; i++) {
            ResTevVariableDL* part = &data.list.stages[i];
            detail::ZeroMemory16ByteBlocks(part, sizeof(ResTevVariableDL));
            DCStoreRangeNoSync(part, sizeof(ResTevVariableDL));
        }
    }
    data.stageCount = count;
}

void ResTev::CallDisplayList(bool isSync) const {
    // By number of stages, in blocks of 32 bytes
    static const u32 SIZES[GX_MAX_TEVSTAGE] = {
        0xA0, 0xA0, 0xC0, 0xC0, 0x100, 0x100, 0x120, 0x120, 0x160, 0x160, 0x180, 0x180, 0x1C0, 0x1C0, 0x1E0, 0x1E0,
    };
    if (isSync) {
        PPCSync();
    }
    GXCallDisplayList(const_cast<ResTevDL*>(&ref().list), SIZES[GetNumTevStages() - 1]);
}

ResTev ResTev::CopyTo(void* target) {
    const ResTevData* source = &ref();
    detail::Copy32ByteBlocks(target, source, sizeof(ResTevData));
    ResTev tev(target);
    tev.ref().modelOffset -= reinterpret_cast<u32>(target) - reinterpret_cast<u32>(source);
    tev.DCStore(false);
    return tev;
}

void ResTev::DCStore(bool isSync) {
    void* base = &ref();
    u32 size = ref().size;
    if (isSync) {
        DC::StoreRange(base, size);
    } else {
        DC::StoreRangeNoSync(base, size);
    }
}

} // namespace g3d
} // namespace nw4r
