#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

void ResAnmClr::GetAnmResult(ClrAnmResult* result, u32 index, float frame) const {
    const ResAnmClrMatData* material = GetMatAnm(index);
    const ResAnmClrColorData* color = material->colors;
    const ResAnmClrData& data = ref();
    u32 flags = material->flags;
    result->exists = 0;
    if (flags == 0) {
        return;
    }

    float position = detail::ClipFrame(data, frame);
    for (int i = 0; i < ClrAnmResult::COLOR_COUNT; flags >>= ResAnmClrMatData::FLAG_COUNT, i++) {
        if (!(flags & ResAnmClrMatData::FLAG_EXISTS)) {
            continue;
        }
        bool isConstant = flags & ResAnmClrMatData::FLAG_CONSTANT;
        result->exists |= 1 << i;
        result->masks[i] = color->mask;
        result->colors[i] = detail::GetResColorAnmResult(&color->color, position, isConstant);
        color++;
    }
}

} // namespace g3d
} // namespace nw4r
