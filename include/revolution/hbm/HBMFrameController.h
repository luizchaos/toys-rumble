#ifndef REVOLUTION_HBM_HBMFRAMECONTROLLER_H
#define REVOLUTION_HBM_HBMFRAMECONTROLLER_H

#include "types.h"

namespace homebutton {

// The current frame of an animation of the HOME menu
class FrameController {
public:
    enum State {
        STATE_STOPPED,
        STATE_PLAYING,
    };

    enum AnimationType {
        ANIMATION_FORWARD,
        ANIMATION_BACKWARD,
        ANIMATION_LOOP,
        ANIMATION_PING_PONG,
    };

    FrameController() {}
    virtual ~FrameController() {}
    virtual void calc();

    void init(int type, f32 maxFrame, f32 minFrame, f32 delta);
    void initFrame();

    void start() {
        initFrame();
        restart();
    }
    void restart() { state_ = STATE_PLAYING; }
    void stop() { state_ = STATE_STOPPED; }

    f32 getMaxFrame() const { return maxFrame_; }
    f32 getCurrentFrame() const { return frame_; }
    f32 getLastFrame() const { return maxFrame_ - 1.0f; }
    bool isPlaying() const { return state_ == STATE_PLAYING; }
    void setAnimationType(int type) { animationType_ = type; }

protected:
    f32 maxFrame_;
    f32 minFrame_;
    f32 frame_;
    f32 delta_;
    int state_;
    int animationType_;
    bool isGoingBack_;
};

} // namespace homebutton

#endif
