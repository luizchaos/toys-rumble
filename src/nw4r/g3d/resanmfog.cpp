#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

void ResAnmFog::GetAnmResult(FogAnmResult* result, float frame) const {
    const ResAnmFogData& data = ref();
    u32 flags = data.flags;
    const ResAnmScnData& scene = *GetPointer<ResAnmScnData>(data.sceneOffset);
    float position = detail::ClipFrame(scene, frame);
    bool isConstantStart = (flags & ResAnmFogData::FLAG_CONSTANT_START) != 0;
    bool isConstantEnd = (flags & ResAnmFogData::FLAG_CONSTANT_END) != 0;
    bool isConstantColor = (flags & ResAnmFogData::FLAG_CONSTANT_COLOR) != 0;
    result->type = data.type;
    result->start = detail::GetResAnmResult(&data.start, frame, isConstantStart);
    result->end = detail::GetResAnmResult(&data.end, frame, isConstantEnd);
    result->color = detail::GetResColorAnmResult(&data.color, position, isConstantColor);
}

} // namespace g3d
} // namespace nw4r
