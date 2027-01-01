#include "nw4r/lyt.h"

namespace nw4r {
namespace lyt {

ut::detail::RuntimeTypeInfo Bounding::typeInfo(&Pane::typeInfo);

Bounding::Bounding(const res::Bounding* file, const ResBlockSet&) : Pane(file) {}

Bounding::~Bounding() {}

void Bounding::DrawSelf(const DrawInfo&) {}

} // namespace lyt
} // namespace nw4r
