#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

void ResAnmShp::GetAnmResult(ShpAnmResult* result, u32 index, float frame, const ShpAnmVtxSet* vertices) const {
    const ResAnmShpShapeData* shape = GetShapeAnm(index);
    const u16* vertexIndices = static_cast<const u16*>(detail::AddOffset(shape, shape->verticesOffset));
    u32 flags = shape->flags;
    u32 constantFlags = shape->constantFlags;
    result->flags = flags;
    result->count = shape->count;
    result->baseVertices = vertices[shape->baseVertices];
    result->baseWeight = 1.0f;

    for (int i = 0; i < shape->count; constantFlags >>= 1, i++) {
        BlendVtx& blend = result->shapes[i];
        bool isConstant = (constantFlags & 1) != 0;
        int vertexIndex = vertexIndices[i];
        float weight = detail::GetResAnmResult(&shape->weights[i], frame, isConstant);
        blend.vertices = vertices[vertexIndex];
        blend.weight = weight;
        result->baseWeight -= weight;
    }
}

} // namespace g3d
} // namespace nw4r
