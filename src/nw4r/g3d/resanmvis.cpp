#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

bool ResAnmVis::GetAnmResult(u32 index, float frame) const {
    const ResAnmVisNodeData* node = GetNodeAnm(index);
    const ResAnmVisData& data = ref();
    if (node->flags & ResAnmVisNodeData::FLAG_CONSTANT) {
        return node->flags & ResAnmVisNodeData::FLAG_VISIBLE;
    }
    float position = detail::ClipFrame(data, frame);
    int positionIndex = static_cast<int>(math::FFloor(position));
    return detail::GetResBoolAnmFramesResult(&node->visibility, positionIndex);
}

} // namespace g3d
} // namespace nw4r
