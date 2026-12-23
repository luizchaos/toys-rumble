#ifndef REVOLUTION_GX_GXREGS_H
#define REVOLUTION_GX_GXREGS_H

#include "types.h"

// A register field is written as the pair "shift, width", so one name serves the three macros below.

#define GX_INSERT_BITS(reg, value, shift, width)                                                                       \
    ((reg) = (u32)__rlwimi((int)(reg), (int)(value), shift, 32 - (shift) - (width), 31 - (shift)))
#define GX_EXTRACT_BITS(reg, shift, width) (((u32)(reg) & (((1UL << (width)) - 1) << (shift))) >> (shift))
#define GX_SHIFT_BITS(value, shift, width) ((u32)(value) << (shift))

#define GX_SET(reg, field, value) GX_INSERT_BITS(reg, value, field)
#define GX_GET(reg, field) GX_EXTRACT_BITS(reg, field)
#define GX_BITS(field, value) GX_SHIFT_BITS(value, field)

// Commands of the graphics FIFO

#define FIFO_CMD_LOAD_CP 0x08
#define FIFO_CMD_LOAD_XF 0x10
#define FIFO_CMD_LOAD_XF_INDEX_A 0x20
#define FIFO_CMD_LOAD_XF_INDEX_B 0x28
#define FIFO_CMD_CALL_LIST 0x40
#define FIFO_CMD_INVALIDATE_VTX 0x48
#define FIFO_CMD_LOAD_BP 0x61

#define XF_LOAD_ADDR 0, 16
#define XF_LOAD_COUNT 16, 4
#define XF_INDEX_ADDR 0, 12
#define XF_INDEX_COUNT 12, 4
#define XF_INDEX_INDEX 16, 16

// Command processor, memory mapped (index of the 16-bit register)

#define CP_STATUS 0x00
#define CP_CONTROL 0x01
#define CP_CLEAR 0x02
#define CP_MEM_METRIC 0x03
#define CP_FIFO_BASE 0x10
#define CP_FIFO_TOP 0x12
#define CP_FIFO_HI_WATER 0x14
#define CP_FIFO_LO_WATER 0x16
#define CP_FIFO_COUNT 0x18
#define CP_FIFO_WRITE 0x1A
#define CP_FIFO_READ 0x1C

#define CP_STATUS_OVERFLOW 0, 1
#define CP_STATUS_UNDERFLOW 1, 1
#define CP_STATUS_BREAKPOINT 4, 1

#define CP_CONTROL_READ 0, 1
#define CP_CONTROL_BREAKPOINT 1, 1
#define CP_CONTROL_OVERFLOW_INT 2, 1
#define CP_CONTROL_UNDERFLOW_INT 3, 1
#define CP_CONTROL_LINK 4, 1
#define CP_CONTROL_BREAKPOINT_INT 5, 1

#define CP_CLEAR_OVERFLOW 0, 1
#define CP_CLEAR_UNDERFLOW 1, 1
#define CP_CLEAR_METRIC 2, 1

// Command processor, loaded through the FIFO

#define CP_REG_STALL_METRIC 0x20
#define CP_REG_MATRIX_INDEX_A 0x30
#define CP_REG_MATRIX_INDEX_B 0x40
#define CP_REG_VTX_DESC_LO 0x50
#define CP_REG_VTX_DESC_HI 0x60
#define CP_REG_VTX_FMT_A 0x70
#define CP_REG_VTX_FMT_B 0x80
#define CP_REG_VTX_FMT_C 0x90
#define CP_REG_ARRAY_BASE 0xA0
#define CP_REG_ARRAY_STRIDE 0xB0

#define STALL_METRIC_ATTR 0, 4
#define STALL_METRIC_SEL 4, 4

#define MTXIDX_A_POS 0, 6
#define MTXIDX_A_TEX0 6, 6
#define MTXIDX_A_TEX1 12, 6
#define MTXIDX_A_TEX2 18, 6
#define MTXIDX_A_TEX3 24, 6
#define MTXIDX_B_TEX4 0, 6
#define MTXIDX_B_TEX5 6, 6
#define MTXIDX_B_TEX6 12, 6
#define MTXIDX_B_TEX7 18, 6

#define VTXDESC_LO_PNMTX 0, 1
#define VTXDESC_LO_TEX0MTX 1, 1
#define VTXDESC_LO_TEX1MTX 2, 1
#define VTXDESC_LO_TEX2MTX 3, 1
#define VTXDESC_LO_TEX3MTX 4, 1
#define VTXDESC_LO_TEX4MTX 5, 1
#define VTXDESC_LO_TEX5MTX 6, 1
#define VTXDESC_LO_TEX6MTX 7, 1
#define VTXDESC_LO_TEX7MTX 8, 1
#define VTXDESC_LO_POS 9, 2
#define VTXDESC_LO_NRM 11, 2
#define VTXDESC_LO_CLR0 13, 2
#define VTXDESC_LO_CLR1 15, 2
#define VTXDESC_LO_CLR_ALL 13, 4
#define VTXDESC_HI_TEX0 0, 2
#define VTXDESC_HI_TEX1 2, 2
#define VTXDESC_HI_TEX2 4, 2
#define VTXDESC_HI_TEX3 6, 2
#define VTXDESC_HI_TEX4 8, 2
#define VTXDESC_HI_TEX5 10, 2
#define VTXDESC_HI_TEX6 12, 2
#define VTXDESC_HI_TEX7 14, 2
#define VTXDESC_HI_TEX_ALL 0, 16

#define VTXFMT_A_POS_COUNT 0, 1
#define VTXFMT_A_POS_TYPE 1, 3
#define VTXFMT_A_POS_FRAC 4, 5
#define VTXFMT_A_NRM_COUNT 9, 1
#define VTXFMT_A_NRM_TYPE 10, 3
#define VTXFMT_A_CLR0_COUNT 13, 1
#define VTXFMT_A_CLR0_TYPE 14, 3
#define VTXFMT_A_CLR1_COUNT 17, 1
#define VTXFMT_A_CLR1_TYPE 18, 3
#define VTXFMT_A_TEX0_COUNT 21, 1
#define VTXFMT_A_TEX0_TYPE 22, 3
#define VTXFMT_A_TEX0_FRAC 25, 5
#define VTXFMT_A_BYTE_DEQUANT 30, 1
#define VTXFMT_A_NRM_INDEX3 31, 1
#define VTXFMT_B_TEX1_COUNT 0, 1
#define VTXFMT_B_TEX1_TYPE 1, 3
#define VTXFMT_B_TEX1_FRAC 4, 5
#define VTXFMT_B_TEX2_COUNT 9, 1
#define VTXFMT_B_TEX2_TYPE 10, 3
#define VTXFMT_B_TEX2_FRAC 13, 5
#define VTXFMT_B_TEX3_COUNT 18, 1
#define VTXFMT_B_TEX3_TYPE 19, 3
#define VTXFMT_B_TEX3_FRAC 22, 5
#define VTXFMT_B_TEX4_COUNT 27, 1
#define VTXFMT_B_TEX4_TYPE 28, 3
#define VTXFMT_B_CACHE_ENHANCE 31, 1
#define VTXFMT_C_TEX4_FRAC 0, 5
#define VTXFMT_C_TEX5_COUNT 5, 1
#define VTXFMT_C_TEX5_TYPE 6, 3
#define VTXFMT_C_TEX5_FRAC 9, 5
#define VTXFMT_C_TEX6_COUNT 14, 1
#define VTXFMT_C_TEX6_TYPE 15, 3
#define VTXFMT_C_TEX6_FRAC 18, 5
#define VTXFMT_C_TEX7_COUNT 23, 1
#define VTXFMT_C_TEX7_TYPE 24, 3
#define VTXFMT_C_TEX7_FRAC 27, 5

// Transform unit

#define XF_MEM_NORMALS 0x0400
#define XF_MEM_POST_TEX 0x0500
#define XF_MEM_LIGHTS 0x0600

#define XF_REG_ERROR 0x1000
#define XF_REG_CLIP_DISABLE 0x1005
#define XF_REG_METRIC 0x1006
#define XF_REG_VTX_SPEC 0x1008
#define XF_REG_NUM_CHANS 0x1009
#define XF_REG_AMB_COLOR0 0x100A
#define XF_REG_AMB_COLOR1 0x100B
#define XF_REG_MAT_COLOR0 0x100C
#define XF_REG_MAT_COLOR1 0x100D
#define XF_REG_CHAN_CTRL 0x100E
#define XF_REG_DUAL_TEX_ENABLE 0x1012
#define XF_REG_MATRIX_INDEX_A 0x1018
#define XF_REG_MATRIX_INDEX_B 0x1019
#define XF_REG_VIEWPORT 0x101A
#define XF_REG_PROJECTION 0x1020
#define XF_REG_NUM_TEX_GENS 0x103F
#define XF_REG_TEX_GEN 0x1040
#define XF_REG_POST_TEX_GEN 0x1050

#define XF_ERROR_COLOR_TEX_FIX 0, 1
#define XF_ERROR_FAN4_FIX 1, 1
#define XF_ERROR_FAN16_FIX 2, 1
#define XF_ERROR_DUAL_TEX_REG 3, 1
#define XF_ERROR_BYPASS_FIX 4, 1
#define XF_ERROR_FAST_MATRIX 5, 1
#define XF_DUAL_TEX_ENABLE 0, 1

#define VTXSPEC_COLORS 0, 2
#define VTXSPEC_NORMALS 2, 2
#define VTXSPEC_TEXTURES 4, 4

#define XF_COLOR_ALPHA 0, 8
#define XF_COLOR_RGB 8, 24

#define CHAN_MAT_SRC 0, 1
#define CHAN_ENABLE 1, 1
#define CHAN_LIGHTS_LO 2, 4
#define CHAN_AMB_SRC 6, 1
#define CHAN_DIFFUSE 7, 2
#define CHAN_ATTN_ENABLE 9, 1
#define CHAN_ATTN_SPOT 10, 1
#define CHAN_LIGHTS_HI 11, 4

#define TEXGEN_PROJECTION 1, 1
#define TEXGEN_THREE_COMP 2, 1
#define TEXGEN_TYPE 4, 3
#define TEXGEN_SOURCE_ROW 7, 5
#define TEXGEN_BUMP_COORD 12, 3
#define TEXGEN_BUMP_LIGHT 15, 3

#define TEXGEN_TYPE_REGULAR 0
#define TEXGEN_TYPE_BUMP 1
#define TEXGEN_TYPE_COLOR0 2
#define TEXGEN_TYPE_COLOR1 3

#define POSTTEX_MTX 0, 6
#define POSTTEX_NORMALIZE 8, 1

// Rasterizer, texture and pixel units, the "BP" registers. The top byte is the register number.

#define BP_ID 24, 8

#define BP_GEN_MODE 0x00
#define BP_SAMPLE_POS 0x01
#define BP_IND_MTX_A 0x06
#define BP_IND_MTX_B 0x07
#define BP_IND_MTX_C 0x08
#define BP_IND_MASK 0x0F
#define BP_IND_STAGE 0x10
#define BP_SCISSOR_TL 0x20
#define BP_SCISSOR_BR 0x21
#define BP_LINE_POINT 0x22
#define BP_METRIC_SETUP 0x23
#define BP_METRIC_RASTER 0x24
#define BP_IND_SCALE_01 0x25
#define BP_IND_SCALE_23 0x26
#define BP_IND_ORDER 0x27
#define BP_TEV_ORDER 0x28
#define BP_COORD_SCALE_S 0x30
#define BP_COORD_SCALE_T 0x31
#define BP_ZMODE 0x40
#define BP_BLEND 0x41
#define BP_DST_ALPHA 0x42
#define BP_PIXEL_CTRL 0x43
#define BP_FIELD_MASK 0x44
#define BP_DRAW_DONE 0x45
#define BP_PIXEL_REFRESH 0x46
#define BP_COPY_SRC_POS 0x49
#define BP_COPY_SRC_SIZE 0x4A
#define BP_COPY_DST 0x4B
#define BP_COPY_STRIDE 0x4D
#define BP_COPY_SCALE 0x4E
#define BP_CLEAR_AR 0x4F
#define BP_CLEAR_GB 0x50
#define BP_CLEAR_Z 0x51
#define BP_COPY_CMD 0x52
#define BP_COPY_FILTER_LO 0x53
#define BP_COPY_FILTER_HI 0x54
#define BP_BOUNDS_X 0x55
#define BP_BOUNDS_Y 0x56
#define BP_PIXEL_REVISION 0x58
#define BP_SCISSOR_OFFSET 0x59
#define BP_TLUT_SRC 0x64
#define BP_TLUT_DST 0x65
#define BP_TEX_INVALIDATE 0x66
#define BP_METRIC_TEXTURE 0x67
#define BP_TEX_FIELD_MODE 0x68
#define BP_TEX_REFRESH 0x69
#define BP_TEV_COLOR 0xC0
#define BP_TEV_ALPHA 0xC1
#define BP_TEV_REG_RA 0xE0
#define BP_TEV_REG_BG 0xE1
#define BP_FOG_RANGE_CTRL 0xE8
#define BP_FOG_RANGE 0xE9
#define BP_FOG_A 0xEE
#define BP_FOG_B_MANTISSA 0xEF
#define BP_FOG_B_SHIFT 0xF0
#define BP_FOG_C 0xF1
#define BP_FOG_COLOR 0xF2
#define BP_ALPHA_COMPARE 0xF3
#define BP_ZTEX_BIAS 0xF4
#define BP_ZTEX_MODE 0xF5
#define BP_TEV_KSEL 0xF6
#define BP_WRITE_MASK 0xFE

#define GENMODE_NUM_TEX_GENS 0, 4
#define GENMODE_NUM_CHANS 4, 3
#define GENMODE_ANTIALIAS 9, 1
#define GENMODE_NUM_TEV_STAGES 10, 4
#define GENMODE_CULL 14, 2
#define GENMODE_NUM_IND_STAGES 16, 3
#define GENMODE_COPLANAR 19, 1

#define SAMPLE_X0 0, 4
#define SAMPLE_Y0 4, 4
#define SAMPLE_X1 8, 4
#define SAMPLE_Y1 12, 4
#define SAMPLE_X2 16, 4
#define SAMPLE_Y2 20, 4

#define INDMTX_ROW0 0, 11
#define INDMTX_ROW1 11, 11
#define INDMTX_SCALE 22, 2

#define INDMASK_STAGES 0, 8

#define INDSTAGE_STAGE 0, 2
#define INDSTAGE_FMT 2, 2
#define INDSTAGE_BIAS 4, 3
#define INDSTAGE_ALPHA 7, 2
#define INDSTAGE_MTX 9, 4
#define INDSTAGE_WRAP_S 13, 3
#define INDSTAGE_WRAP_T 16, 3
#define INDSTAGE_UNMODIFIED_LOD 19, 1
#define INDSTAGE_ADD_PREV 20, 1

#define INDSCALE_S0 0, 4
#define INDSCALE_T0 4, 4
#define INDSCALE_S1 8, 4
#define INDSCALE_T1 12, 4

#define INDORDER_MAP0 0, 3
#define INDORDER_COORD0 3, 3
#define INDORDER_MAP1 6, 3
#define INDORDER_COORD1 9, 3
#define INDORDER_MAP2 12, 3
#define INDORDER_COORD2 15, 3
#define INDORDER_MAP3 18, 3
#define INDORDER_COORD3 21, 3

#define SCISSOR_Y 0, 11
#define SCISSOR_X 12, 11
#define SCISSOR_OFFSET_X 0, 10
#define SCISSOR_OFFSET_Y 10, 10

#define LINEPOINT_LINE_SIZE 0, 8
#define LINEPOINT_POINT_SIZE 8, 8
#define LINEPOINT_LINE_OFFSET 16, 3
#define LINEPOINT_POINT_OFFSET 19, 3
#define LINEPOINT_HALF_ASPECT 22, 1

#define TEVORDER_MAP0 0, 3
#define TEVORDER_COORD0 3, 3
#define TEVORDER_ENABLE0 6, 1
#define TEVORDER_COLOR0 7, 3
#define TEVORDER_MAP1 12, 3
#define TEVORDER_COORD1 15, 3
#define TEVORDER_ENABLE1 18, 1
#define TEVORDER_COLOR1 19, 3

#define COORDSCALE_SIZE 0, 16
#define COORDSCALE_REPEAT 16, 1
#define COORDSCALE_LINE_OFFSET 18, 1
#define COORDSCALE_POINT_OFFSET 19, 1

#define ZMODE_COMPARE 0, 1
#define ZMODE_FUNC 1, 3
#define ZMODE_UPDATE 4, 1

#define BLEND_ENABLE 0, 1
#define BLEND_LOGIC_ENABLE 1, 1
#define BLEND_DITHER 2, 1
#define BLEND_COLOR_UPDATE 3, 1
#define BLEND_ALPHA_UPDATE 4, 1
#define BLEND_DST_FACTOR 5, 3
#define BLEND_SRC_FACTOR 8, 3
#define BLEND_SUBTRACT 11, 1
#define BLEND_LOGIC_OP 12, 4

#define DSTALPHA_VALUE 0, 8
#define DSTALPHA_ENABLE 8, 1
#define DSTALPHA_YUV_PLANE 9, 2

#define PIXELCTRL_FORMAT 0, 3
#define PIXELCTRL_DEPTH_FORMAT 3, 3
#define PIXELCTRL_Z_BEFORE_TEX 6, 1

#define PIXELCTRL_FORMAT_Z24 3
#define PIXELCTRL_FORMAT_YUV 4

#define FIELDMASK_EVEN 0, 1
#define FIELDMASK_ODD 1, 1

#define PIXELREFRESH_INTERVAL 0, 9
#define PIXELREFRESH_ENABLE 9, 1

#define COPYSRC_X 0, 10
#define COPYSRC_Y 10, 10
#define COPYDST_BASE 0, 24
#define COPYDST_STRIDE 0, 10
#define COPYDST_SCALE 0, 9

#define CLEAR_LO 0, 8
#define CLEAR_HI 8, 8
#define CLEAR_DEPTH 0, 24

#define COPY_CLAMP_TOP 0, 1
#define COPY_CLAMP_BOTTOM 1, 1
#define COPY_FORMAT_HI 3, 1
#define COPY_FORMAT_LO 4, 3
#define COPY_GAMMA 7, 2
#define COPY_MIPMAP 9, 1
#define COPY_SCALE_Y 10, 1
#define COPY_CLEAR 11, 1
#define COPY_INTERLACE 12, 2
#define COPY_TO_XFB 14, 1
#define COPY_CONVERT 15, 2

#define COPYFILTER_0 0, 6
#define COPYFILTER_1 6, 6
#define COPYFILTER_2 12, 6
#define COPYFILTER_3 18, 6

#define BOUNDS_MIN 0, 10
#define BOUNDS_MAX 10, 10

#define PIXELREV_CPU_WRITE 0, 1
#define PIXELREV_COPY_FORMAT 1, 1
#define PIXELREV_COPY_CONVERT 2, 1
#define PIXELREV_BLEND_OP 3, 1

#define TLUTSRC_BASE 0, 24
#define TLUTDST_TMEM 0, 10
#define TLUTDST_COUNT 10, 11

#define TEXINVAL_TMEM 0, 9
#define TEXINVAL_COUNT 9, 4

#define TEXFIELD_LOD 0, 1

#define TEXREFRESH_INTERVAL 0, 10
#define TEXREFRESH_ENABLE 10, 1

#define TEXMODE0_WRAP_S 0, 2
#define TEXMODE0_WRAP_T 2, 2
#define TEXMODE0_MAG_FILTER 4, 1
#define TEXMODE0_MIN_FILTER 5, 3
#define TEXMODE0_NO_EDGE_LOD 8, 1
#define TEXMODE0_LOD_BIAS 9, 8
#define TEXMODE0_ROUND 17, 1
#define TEXMODE0_FIELD_PREDICT 18, 1
#define TEXMODE0_ANISOTROPY 19, 2
#define TEXMODE0_BIAS_CLAMP 21, 1
#define TEXMODE1_MIN_LOD 0, 8
#define TEXMODE1_MAX_LOD 8, 8
#define TEXIMAGE0_WIDTH 0, 10
#define TEXIMAGE0_HEIGHT 10, 10
#define TEXIMAGE0_FORMAT 20, 4
#define TEXCACHE_TMEM 0, 15
#define TEXCACHE_WIDTH 15, 3
#define TEXCACHE_HEIGHT 18, 3
#define TEXCACHE_PRELOADED 21, 1
#define TEXIMAGE3_BASE 0, 24
#define TEXTLUT_TMEM 0, 10
#define TEXTLUT_FORMAT 10, 2

#define TEVCOLOR_D 0, 4
#define TEVCOLOR_C 4, 4
#define TEVCOLOR_B 8, 4
#define TEVCOLOR_A 12, 4
#define TEVALPHA_RAS_SWAP 0, 2
#define TEVALPHA_TEX_SWAP 2, 2
#define TEVALPHA_D 4, 3
#define TEVALPHA_C 7, 3
#define TEVALPHA_B 10, 3
#define TEVALPHA_A 13, 3
#define TEVOP_BIAS 16, 2
#define TEVOP_SUBTRACT 18, 1
#define TEVOP_CLAMP 19, 1
#define TEVOP_SCALE 20, 2
#define TEVOP_DEST 22, 2

#define TEVREG_LO_S10 0, 11
#define TEVREG_HI_S10 12, 11
#define TEVREG_LO 0, 8
#define TEVREG_HI 12, 8
#define TEVREG_KONST 20, 4

#define TEVKSEL_SWAP_RB 0, 2
#define TEVKSEL_SWAP_GA 2, 2
#define TEVKSEL_COLOR0 4, 5
#define TEVKSEL_ALPHA0 9, 5
#define TEVKSEL_COLOR1 14, 5
#define TEVKSEL_ALPHA1 19, 5

#define FOGRANGE_0 0, 12
#define FOGRANGE_1 12, 12
#define FOGRANGE_CENTER 0, 10
#define FOGRANGE_ENABLE 10, 1
#define FOG_MANTISSA 0, 11
#define FOG_EXPONENT 11, 8
#define FOG_SIGN 19, 1
#define FOG_ORTHOGRAPHIC 20, 1
#define FOG_FUNC 21, 3
#define FOG_B_MAGNITUDE 0, 24
#define FOG_B_SHIFT 0, 5
#define FOG_RGB 0, 24

#define ALPHACMP_REF0 0, 8
#define ALPHACMP_REF1 8, 8
#define ALPHACMP_FUNC0 16, 3
#define ALPHACMP_FUNC1 19, 3
#define ALPHACMP_OP 22, 2

#define ZTEX_BIAS 0, 24
#define ZTEX_FORMAT 0, 2
#define ZTEX_OP 2, 2

// Pixel engine, memory mapped (index of the 16-bit register)

#define PE_ZMODE 0
#define PE_BLEND 1
#define PE_DST_ALPHA 2
#define PE_ALPHA_MODE 3
#define PE_READ_MODE 4
#define PE_INTERRUPT 5
#define PE_TOKEN 7

#define PEREAD_ALPHA 0, 2
#define PEREAD_Z24 2, 1

#define PEINT_TOKEN_ENABLE 0, 1
#define PEINT_DONE_ENABLE 1, 1
#define PEINT_TOKEN_CLEAR 2, 1
#define PEINT_DONE_CLEAR 3, 1

// Processor interface (index of the 32-bit register)

#define PI_FIFO_BASE 3
#define PI_FIFO_TOP 4
#define PI_FIFO_WRITE 5
#define PI_FIFO_RESET 6

#define PIFIFO_WRITE_ADDR 5, 24
#define PIFIFO_WRITE_WRAP 29, 1

// Memory controller (index of the 16-bit register)

#define MEM_PE_REQUESTS_HI 0x27
#define MEM_PE_REQUESTS_LO 0x28

#endif
