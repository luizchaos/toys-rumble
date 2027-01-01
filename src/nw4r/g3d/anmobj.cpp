#include "nw4r/g3d.h"

namespace nw4r {
namespace g3d {

NW4R_G3D_TYPE_DEF(AnmObj);

float FrameCtrl::smBaseUpdateRate = 1.0f;

// The caller stops at the last frame
float PlayPolicy_Onetime(float start, float end, float frame) {
    return frame;
}

float PlayPolicy_Loop(float start, float end, float frame) {
    float length = end - start;
    if (frame >= 0.0f) {
        return math::FMod(frame, length);
    }
    float offset = math::FMod(frame + length, length);
    return offset + math::FSelect(offset, 0.0f, length);
}

void AnmObj::SetAnmFlag(AnmFlag flag, bool value) {
    if (value) {
        flags_ |= flag;
    } else {
        flags_ &= ~flag;
    }
}

bool AnmObj::TestAnmFlag(AnmFlag flag) const {
    return flags_ & flag;
}

} // namespace g3d
} // namespace nw4r
