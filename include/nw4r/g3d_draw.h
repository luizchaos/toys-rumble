#ifndef NW4R_G3D_DRAW_H
#define NW4R_G3D_DRAW_H

#include "nw4r/g3d_resanm.h"

// How the library calculates the matrices of a model and draws it

namespace nw4r {
namespace g3d {
namespace detail {

// These return if the matrix has an inverse
bool CalcViewNrmMtx(math::MTX33* result, const math::MTX34* matrix);  // For the normals
bool CalcViewTexMtx(math::MTX34* result, const math::MTX34* matrix);  // For a texture that depends on the normals
bool CalcInvWorldMtx(math::MTX34* result, const math::MTX34* matrix); // The inverse

// What the library knows of the matrix of a node, to do less work
class WorldMtxAttr {
public:
    enum Attr {
        BILLBOARD_MASK = 0xFF,
        IGNORE_TRANSLATION = 1 << 27,
        SCALE_UNIFORM = 1 << 28, // The same for the three axes
        ALL_SCALE_UNIFORM = 1 << 29, // In the node and in all those above
        SCALE_ONE = 1 << 30,
        ALL_SCALE_ONE = 1 << 31,
    };

    static ResNodeData::Billboard GetBillboard(u32 value) {
        return static_cast<ResNodeData::Billboard>(value & BILLBOARD_MASK);
    }
    static u32 SetBillboard(u32 value, ResNodeData::Billboard billboard) {
        return (value & ~BILLBOARD_MASK) | billboard;
    }
    static bool IsIgnoreTrans(u32 value) { return (value & IGNORE_TRANSLATION) ? true : false; }
    static u32 AnmIgnoreTrans(u32 value) { return value | IGNORE_TRANSLATION; }
    static u32 AnmNotIgnoreTrans(u32 value) { return value & ~IGNORE_TRANSLATION; }
    static bool IsScaleUniform(u32 value) { return (value & SCALE_UNIFORM) ? true : false; }
    static u32 AnmScaleUniform(u32 value) { return value | SCALE_UNIFORM; }
    static u32 AnmNotScaleUniform(u32 value) {
        return value & ~(SCALE_UNIFORM | ALL_SCALE_UNIFORM | SCALE_ONE | ALL_SCALE_ONE);
    }
    static bool IsAllScaleUniform(u32 value) { return (value & ALL_SCALE_UNIFORM) ? true : false; }
    static u32 AnmAllScaleUniform(u32 value) { return value | ALL_SCALE_UNIFORM; }
    static u32 AnmNotAllScaleUniform(u32 value) { return value & ~(ALL_SCALE_UNIFORM | ALL_SCALE_ONE); }
    static bool IsScaleOne(u32 value) { return (value & SCALE_ONE) ? true : false; }
    static u32 AnmScaleOne(u32 value) { return value | SCALE_ONE; }
    static u32 AnmNotScaleOne(u32 value) { return value & ~(SCALE_ONE | ALL_SCALE_ONE); }
    static bool IsAllScaleOne(u32 value) { return (value & ALL_SCALE_ONE) ? true : false; }
    static u32 AnmAllScaleOne(u32 value) { return value | ALL_SCALE_ONE; }
    static u32 AnmNotAllScaleOne(u32 value) { return value & ~ALL_SCALE_ONE; }
    static u32 GetRootMtxAttr() { return SCALE_UNIFORM | ALL_SCALE_UNIFORM | SCALE_ONE | ALL_SCALE_ONE; }
};

// Memory that the functions of the library use in turns
namespace workmem {

// A part of a model, to sort them
struct MdlZ {
    float z;
    u16 priority;
    u16 node;
    u16 material;
    u16 shape;
};

struct ShpAnmResultBuf {
    ShpAnmResult buffer;
    const ShpAnmResult* result;
    float weight;
};

enum {
    SIZE = 0x18000,
    COUNT = 2048,
    SHAPE_COUNT = SIZE / sizeof(ShpAnmResultBuf),
};

math::VEC3* GetScaleTemporary();
u32* GetMtxIDTemporary();
MdlZ* GetMdlZTemporary();
math::MTX34* GetSkinningMtxTemporary();
math::MTX34* GetBillboardMtxTemporary();
ShpAnmResultBuf* GetShpAnmResultBufTemporary();

} // namespace workmem

namespace dcc {

// The position of a node, from the one of its parent. Returns the WorldMtxAttr of the node.
u32 CalcWorldMtx_Basic(math::MTX34* world, math::VEC3* scale, const math::MTX34* parent, const math::VEC3* parentScale,
                       u32 attributes, const ChrAnmResult* result);
u32 CalcWorldMtx_Maya_SSC_Apply(math::MTX34* world, math::VEC3* scale, const math::MTX34* parent,
                                const math::VEC3* parentScale, u32 attributes, const ChrAnmResult* result);
u32 CalcWorldMtx_Xsi(math::MTX34* world, math::VEC3* scale, const math::MTX34* parent, const math::VEC3* parentScale,
                     u32 attributes, const ChrAnmResult* result);

} // namespace dcc

G3DState::IndMtxOp* GetIndMtxOp(ResMat material, ResNode node, ResShp shape);

} // namespace detail

struct Draw1Mat1ShpSwap;

enum Draw1Mat1ShpControl {
    DRAW1MAT1SHP_CTRL_NOPPCSYNC = 1 << 0,
    DRAW1MAT1SHP_CTRL_NOSWAPSHP = 1 << 1,
    DRAW1MAT1SHP_CTRL_CULL_FRONT = 1 << 2,
    DRAW1MAT1SHP_CTRL_FORCE_LIGHTOFF = 1 << 3,
    DRAW1MAT1SHP_CTRL_IGNORE_MATERIAL = 1 << 4,
};

// Draws a part of a model. Without a material, the last one stays.
void Draw1Mat1ShpDirectly(ResMat material, ResShp shape, const math::MTX34* positions, const math::MTX34* normals,
                          u32 control, Draw1Mat1ShpSwap* swap, G3DState::IndMtxOp* indirect);
} // namespace g3d
} // namespace nw4r

#endif
