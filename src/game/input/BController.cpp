#include "game/input/BController.h"

#include "game/core/Math.h"

#define MAX_MISSED_READS 10

// In frames
#define REPEAT_DELAY 20
#define REPEAT_INTERVAL 4

BController::BController()
    : mChannel(0), mConnected(false), mMissedReads(0), mStickLength(0.0f), mStickAngle(0.0f), mHeld(0), mPressed(0),
      mReleased(0), mRepeated(0), mRepeatButtons(0), mRepeatFrames(0) {}

bool BController::IsGone(bool found) {
    if (found) {
        mMissedReads = 0;
        return false;
    }

    if (!mConnected) {
        return true;
    }

    mMissedReads++;
    return mMissedReads >= MAX_MISSED_READS;
}

void BController::Connect(u32 held) {
    mConnected = true;
    SetHeld(held);
}

void BController::Disconnect() {
    mConnected = false;
    mMissedReads = 0;
    mStickLength = 0.0f;
    mStickAngle = 0.0f;

    // Never 0, even after the count overflows
    if (++mDisconnectionCount <= 1) {
        mDisconnectionCount = 1;
    }

    SetHeld(0);
}

void BController::SetStickFromButtons() {
    switch (mHeld & BUTTON_DIRECTIONS) {
        case BUTTON_RIGHT:
            mStickLength = 1.0f;
            mStickAngle = 0.0f;
            break;
        case BUTTON_UP | BUTTON_RIGHT:
            mStickLength = 1.0f;
            mStickAngle = 45.0f;
            break;
        case BUTTON_UP:
            mStickLength = 1.0f;
            mStickAngle = 90.0f;
            break;
        case BUTTON_UP | BUTTON_LEFT:
            mStickLength = 1.0f;
            mStickAngle = 135.0f;
            break;
        case BUTTON_LEFT:
            mStickLength = 1.0f;
            mStickAngle = 180.0f;
            break;
        case BUTTON_DOWN | BUTTON_LEFT:
            mStickLength = 1.0f;
            mStickAngle = 225.0f;
            break;
        case BUTTON_DOWN:
            mStickLength = 1.0f;
            mStickAngle = 270.0f;
            break;
        case BUTTON_DOWN | BUTTON_RIGHT:
            mStickLength = 1.0f;
            mStickAngle = 315.0f;
            break;
        default:
            mStickLength = 0.0f;
            mStickAngle = 0.0f;
            break;
    }
}

void BController::SetStick(const nw4r::math::VEC2& stick) {
    mStickAngle = nw4r::math::Atan2Deg(stick.y, stick.x);
    mStickLength = Min(Max(0.0f, nw4r::math::VEC2Len(&stick)), 1.0f);
}

void BController::SetHeld(u32 held) {
    u32 previous = mHeld;
    mHeld = held;
    mPressed = held & (previous ^ held);
    mReleased = previous & (previous ^ held);

    if (mPressed != 0) {
        // Only the last buttons pressed repeat
        mRepeatButtons = mPressed;
        mRepeated = 0;
        mRepeatFrames = REPEAT_DELAY;
    } else if (mRepeatButtons != 0) {
        if (held & mRepeatButtons) {
            if (--mRepeatFrames == 0) {
                mRepeatFrames = REPEAT_INTERVAL;
                mRepeated = mRepeatButtons;
            } else {
                mRepeated = 0;
            }
        } else {
            mRepeatButtons = 0;
            mRepeated = 0;
        }
    }
}
