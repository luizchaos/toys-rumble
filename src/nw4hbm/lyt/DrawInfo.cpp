#include "nw4hbm/lyt.h"

#include <string.h>

namespace nw4hbm {
namespace lyt {

DrawInfo::DrawInfo() : locationAdjustScale_(1.0f, 1.0f), globalAlpha_(1.0f) {
    memset(&flags_, 0, sizeof(flags_));
    math::MTX34Identity(&viewMatrix_);
}

DrawInfo::~DrawInfo() {}

} // namespace lyt
} // namespace nw4hbm
