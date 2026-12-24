#ifndef GAME_INPUT_BCONTROLLER_H
#define GAME_INPUT_BCONTROLLER_H

#include "game/input/IController.h"
#include "nw4r/math.h"

// The parts that all the types of controller share
class BController : public IController {
public:
    BController();

    void SetChannel(s32 channel) { mChannel = channel; }

    virtual s32 GetChannel() const { return mChannel; }
    virtual bool IsConnected() const { return mConnected; }
    virtual float GetStickLength() const { return mStickLength; }
    virtual float GetStickAngle() const { return mStickAngle; }
    virtual u32 GetHeld() const { return mHeld; }
    virtual u32 GetPressed() const { return mPressed; }
    virtual u32 GetReleased() const { return mReleased; }
    virtual u32 GetRepeated() const { return mRepeated; }
    virtual u32 GetDisconnectionCount() const { return mDisconnectionCount; }
    virtual void StartRumble(const RumblePattern& pattern) const {}
    virtual void StopRumble() const {}
    virtual const wchar_t* GetButtonIcon(u32 button) const { return L""; }

protected:
    // A connected controller can miss some reads before the game takes it as gone
    bool IsGone(bool found);

    void Connect(u32 held);
    void Disconnect();
    void SetStick(const nw4r::math::VEC2& stick);
    void SetStickFromButtons();

private:
    void SetHeld(u32 held);

protected:
    s32 mChannel;
    bool mConnected;
    int mMissedReads;
    float mStickLength;
    float mStickAngle;
    u32 mHeld;
    u32 mPressed;
    u32 mReleased;
    u32 mRepeated;
    u32 mRepeatButtons;
    int mRepeatFrames;
    u32 mDisconnectionCount;
};

#endif
