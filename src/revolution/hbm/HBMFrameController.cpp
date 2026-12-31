#include "revolution/hbm/HBMFrameController.h"

namespace homebutton {

void FrameController::init(int type, f32 maxFrame, f32 minFrame, f32 delta) {
    animationType_ = type;
    maxFrame_ = maxFrame;
    minFrame_ = minFrame;
    delta_ = delta;
    state_ = STATE_STOPPED;
    isGoingBack_ = false;
    initFrame();
}

void FrameController::initFrame() {
    frame_ = animationType_ == ANIMATION_BACKWARD ? maxFrame_ : minFrame_;
}

void FrameController::calc() {
    if (state_ != STATE_PLAYING) {
        return;
    }
    switch (animationType_) {
    case ANIMATION_FORWARD:
        if ((frame_ += delta_) >= getLastFrame()) {
            frame_ = getLastFrame();
            stop();
        }
        break;
    case ANIMATION_BACKWARD:
        if ((frame_ -= delta_) <= minFrame_) {
            frame_ = minFrame_;
            stop();
        }
        break;
    case ANIMATION_LOOP:
        if ((frame_ += delta_) >= maxFrame_) {
            frame_ -= maxFrame_ - minFrame_;
        }
        break;
    case ANIMATION_PING_PONG:
        if (!isGoingBack_) {
            if ((frame_ += delta_) >= getLastFrame()) {
                frame_ = getLastFrame();
                isGoingBack_ = true;
            }
        } else {
            if ((frame_ -= delta_) <= minFrame_) {
                frame_ = minFrame_;
                isGoingBack_ = false;
            }
        }
        break;
    }
}

} // namespace homebutton
