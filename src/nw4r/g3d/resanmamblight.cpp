#include "nw4r/g3d_resanm.h"

namespace nw4r {
namespace g3d {

void ResAnmAmbLight::GetAnmResult(AmbLightAnmResult* result, float frame) const {
    const ResAnmAmbLightData& data = ref();
    u32 flags = data.flags;
    bool isConstant = (flags & ResAnmAmbLightData::FLAG_CONSTANT) != 0;
    const ResAnmScnData& scene = *GetPointer<ResAnmScnData>(data.sceneOffset);
    float position = detail::ClipFrame(scene, frame);
    result->flags = flags & (AmbLightAnmResult::FLAG_COLOR | AmbLightAnmResult::FLAG_ALPHA);
    result->color = detail::GetResColorAnmResult(&data.color, position, isConstant);
}

} // namespace g3d
} // namespace nw4r
