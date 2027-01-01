#ifndef NW4R_G3D_DRAW_H
#define NW4R_G3D_DRAW_H

#include "nw4r/g3d_state.h"

// How the library calculates the matrices of a model and draws it

namespace nw4r {
namespace g3d {

// The commands of a model: what to calculate and to draw, in order. The numbers have no alignment.
namespace ResByteCodeData {

enum OpCode {
    NOOP,
    END,
    CALC,
    WEIGHT,
    DRAW,
    EVPMTX,
    MTXDUP,
};

// The position of a node
struct CalcParams {
    u8 code;
    u8 nodeHigh;
    u8 nodeLow;
    u8 parentHigh;
    u8 parentLow;
};

// A matrix for the vertices that follow several nodes. `count` entries go after it.
struct WeightParams {
    u8 code;
    u8 targetHigh;
    u8 targetLow;
    u8 count;
};

struct WeightEntry {
    u8 matrixHigh;
    u8 matrixLow;
    u8 weight[4]; // A float
};

// The matrix of a node for the next weights
struct EvpMtxParams {
    u8 code;
    u8 matrixHigh;
    u8 matrixLow;
    u8 nodeHigh;
    u8 nodeLow;
};

struct MtxDupParams {
    u8 code;
    u8 targetHigh;
    u8 targetLow;
    u8 sourceHigh;
    u8 sourceLow;
};

// A shape to draw
struct DrawParams {
    u8 code;
    u8 materialHigh;
    u8 materialLow;
    u8 shapeHigh;
    u8 shapeLow;
    u8 nodeHigh;
    u8 nodeLow;
    u8 priority;
};

} // namespace ResByteCodeData

// Changes the matrix of a node from a callback
class WorldMtxManip {
public:
    WorldMtxManip(math::MTX34* matrix, math::VEC3* scale, u32* attributes)
        : matrix_(matrix), scale_(scale), attributes_(attributes) {}

    void SetScale(float x, float y, float z);

private:
    math::MTX34* matrix_;
    math::VEC3* scale_;
    u32* attributes_;
};

// Calls the callback of a model for the node that it wants
class FuncObjCalcWorld {
public:
    enum CallbackTiming {
        CALLBACK_TIMING_A = 1 << 0,
        CALLBACK_TIMING_B = 1 << 1,
        CALLBACK_TIMING_C = 1 << 2,
    };

    FuncObjCalcWorld(ICalcWorldCallback* callback, u32 timing, u32 node)
        : callback_(callback), timing_(timing), node_(node) {}
    ~FuncObjCalcWorld() {}

    u16 GetCallbackNodeID() const { return node_; }
    void SetCallbackNodeID(u16 node) { node_ = node; }

    void CheckCallbackA(u32 node, ChrAnmResult* result, ResMdl model) {
        if (node == node_ && (timing_ & CALLBACK_TIMING_A)) {
            callback_->ExecCallbackA(result, model, this);
        }
    }
    void CheckCallbackB(u32 node, math::MTX34* matrix, math::VEC3* scale, u32* attributes, ResMdl model) {
        if (node == node_ && (timing_ & CALLBACK_TIMING_B)) {
            WorldMtxManip manip(matrix, scale, attributes);
            callback_->ExecCallbackB(&manip, model, this);
        }
    }
    void CheckCallbackC(math::MTX34* matrices, ResMdl model) {
        if (timing_ & CALLBACK_TIMING_C) {
            callback_->ExecCallbackC(matrices, model, this);
        }
    }

private:
    ICalcWorldCallback* callback_;
    u8 timing_;
    u16 node_;
};

// The positions of all the nodes, and the WorldMtxAttr of each one
void CalcWorld(math::MTX34* matrices, u32* attributes, const u8* code, const math::MTX34* base, ResMdl model,
               AnmObjChr* animation, FuncObjCalcWorld* function, u32 rootAttributes);
void CalcWorld(math::MTX34* matrices, u32* attributes, const u8* code, const math::MTX34* base, ResMdl model,
               AnmObjChr* animation, FuncObjCalcWorld* function);
// The matrices for the vertices that follow several nodes
void CalcSkinning(math::MTX34* matrices, u32* attributes, const ResMdl model, const u8* code);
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

inline u32 Align32(u32 size) {
    return (size + 31) & ~31;
}

// How the library uses the locked cache. It works in one half while it copies the other.
struct MtxCacheMap {
    enum {
        PART_SIZE = 0x800,
    };

    u8 currentNodes[PART_SIZE];
    u8 currentViews[PART_SIZE];
    u8 currentNormals[PART_SIZE];
    u8 currentTextures[PART_SIZE];
    u8 previousNodes[PART_SIZE];
    u8 previousViews[PART_SIZE];
    u8 previousNormals[PART_SIZE];
    u8 previousTextures[PART_SIZE];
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

// What to use in place of the parts of a material or a shape
struct Draw1Mat1ShpSwap {
    ResTexObj textures;
    ResTlutObj palettes;
    ResGenMode generationMode;
    ResTev tev;
    ResMatPix pixels;
    ResMatTevColor colors;
    ResMatIndMtxAndScale indirectMatrices;
    ResMatChan channels;
    ResMatTexCoordGen coordinates;
    ResMatMisc misc;
    ResTexSrt textureMatrices;
    ResVtxPosData** positions;
    ResVtxNrmData** normals;
    ResVtxClrData** vertexColors;

    Draw1Mat1ShpSwap() : positions(NULL), normals(NULL), vertexColors(NULL) {}
};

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

// The matrices of the nodes as the camera sees them. `normals` and `textures` can be NULL.
// The _LC versions work in the locked cache, and the last one also copies the matrices of the model to it.
void CalcView(math::MTX34* positions, math::MTX33* normals, const math::MTX34* nodes, const u32* attributes, u32 count,
              const math::MTX34* camera, const ResMdl model, math::MTX34* textures);
void CalcView_LC(math::MTX34* positions, math::MTX33* normals, const math::MTX34* nodes, const u32* attributes,
                 u32 count, const math::MTX34* camera, const ResMdl model, math::MTX34* textures);
void CalcView_LC_DMA_ModelMtx(math::MTX34* positions, math::MTX33* normals, const math::MTX34* nodes,
                              const u32* attributes, u32 count, const math::MTX34* camera, const ResMdl model,
                              math::MTX34* textures);

// What to use in place of the parts of a model. NULL for the ones of the model.
struct DrawResMdlReplacement {
    enum {
        FLAG_NO_VERTICES = 1 << 0,
    };

    u32 flags;
    u8* visibilities; // Of the nodes
    ResTexObjData* textures;
    ResTlutObjData* palettes;
    ResTexSrtData* textureMatrices;
    ResChanData* channels;
    ResGenModeData* generationModes;
    ResMatMiscData* misc;
    ResPixDL* pixels;
    ResTevColorDL* colors;
    ResIndMtxAndScaleDL* indirectMatrices;
    ResTexCoordGenDL* coordinates;
    ResTevData* tevs;
    ResVtxPosData** positions;
    ResVtxNrmData** normals;
    ResVtxClrData** vertexColors;
};

// Draws the lists of opaque and translucent shapes. `mode` has the flags of ResMdlDrawMode.
void DrawResMdlDirectly(const ResMdl model, const math::MTX34* positions, const math::MTX33* normals,
                        const math::MTX34* textures, const u8* opaqueCode, const u8* translucentCode,
                        DrawResMdlReplacement* replacement, u32 mode);

// Mixes the shapes of the animation in the vertices of the tables
void CalcVtx(ResMdl model, AnmObjShp* animation, ResVtxPosData** positions, ResVtxNrmData** normals,
             ResVtxClrData** colors);

// Puts the animations in the materials of the model, which it changes
void CalcMaterialDirectly(ResMdl model, AnmObjTexPat* patterns, AnmObjTexSrt* transforms, AnmObjMatClr* colors);

} // namespace g3d
} // namespace nw4r

#endif
