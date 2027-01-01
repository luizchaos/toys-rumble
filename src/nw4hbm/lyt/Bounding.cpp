#include "nw4hbm/lyt.h"

namespace nw4hbm {
namespace lyt {

ut::detail::RuntimeTypeInfo Bounding::typeInfo(&Pane::typeInfo);

Bounding::Bounding(const res::Bounding* file, const ResBlockSet&) : Pane(file) {}

Bounding::~Bounding() {}

void Bounding::DrawSelf(const DrawInfo& info) {
    if (info.IsDebugDrawMode()) {
        LoadMtx(info);
        detail::DrawLine(GetVtxPos(), size_, 0x00FF00FF);
    }
}

} // namespace lyt
} // namespace nw4hbm
