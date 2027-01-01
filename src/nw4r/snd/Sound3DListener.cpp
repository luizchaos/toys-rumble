#include "nw4r/snd.h"

namespace nw4r {
namespace snd {

Sound3DListener::Sound3DListener()
    : position_(0.0f, 0.0f, 0.0f), velocity_(0.0f, 0.0f, 0.0f), interiorSize_(1.0f), maxVolumeDistance_(1.0f),
      unitDistance_(1.0f), userParam_(0), isMatrixReset_(true), unitBiquadFilterValue_(0.5f),
      unitBiquadFilterMax_(1.0f) {
    math::MTX34Zero(&matrix_);
}

// The matrix goes from the world to the listener, and its inverse gives the position
void Sound3DListener::SetMatrix(const math::MTX34& mtx) {
    math::VEC3 lastPosition = position_;
    position_.x = -(mtx.m[0][0] * mtx.m[0][3] + mtx.m[1][0] * mtx.m[1][3] + mtx.m[2][0] * mtx.m[2][3]);
    position_.y = -(mtx.m[0][1] * mtx.m[0][3] + mtx.m[1][1] * mtx.m[1][3] + mtx.m[2][1] * mtx.m[2][3]);
    position_.z = -(mtx.m[0][2] * mtx.m[0][3] + mtx.m[1][2] * mtx.m[1][3] + mtx.m[2][2] * mtx.m[2][3]);
    if (isMatrixReset_) {
        matrix_ = mtx;
        isMatrixReset_ = false;
    } else {
        matrix_ = mtx;
        math::VEC3Sub(&velocity_, &position_, &lastPosition);
    }
}

void Sound3DListener::SetInteriorSize(float size) {
    interiorSize_ = size;
}

void Sound3DListener::SetMaxVolumeDistance(float distance) {
    maxVolumeDistance_ = distance;
}

void Sound3DListener::SetUnitDistance(float distance) {
    unitDistance_ = distance;
}

} // namespace snd
} // namespace nw4r
