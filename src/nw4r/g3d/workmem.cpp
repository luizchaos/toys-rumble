#include "nw4r/g3d_draw.h"

namespace nw4r {
namespace g3d {

namespace detail {
namespace workmem {
namespace {

union {
    u8 bytes[SIZE];
    struct {
        math::_VEC3 scales[COUNT];
        u32 matrixIds[COUNT];
    };
    MdlZ parts[COUNT];
    math::_MTX34 skinningMatrices[COUNT];
    math::_MTX34 billboardMatrices[COUNT];
    u8 shapes[SHAPE_COUNT];
} sMemory __attribute__((aligned(128)));

} // namespace

math::VEC3* GetScaleTemporary() {
    return static_cast<math::VEC3*>(sMemory.scales);
}

u32* GetMtxIDTemporary() {
    return sMemory.matrixIds;
}

MdlZ* GetMdlZTemporary() {
    return sMemory.parts;
}

math::MTX34* GetSkinningMtxTemporary() {
    return static_cast<math::MTX34*>(sMemory.skinningMatrices);
}

math::MTX34* GetBillboardMtxTemporary() {
    return static_cast<math::MTX34*>(sMemory.billboardMatrices);
}

ShpAnmResultBuf* GetShpAnmResultBufTemporary() {
    return reinterpret_cast<ShpAnmResultBuf*>(sMemory.shapes);
}

} // namespace workmem
} // namespace detail

} // namespace g3d
} // namespace nw4r
