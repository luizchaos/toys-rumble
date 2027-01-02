#ifndef GAME_INPUT_PAD_H
#define GAME_INPUT_PAD_H

#include "revolution/kpad.h"
#include "revolution/pad.h"

struct RumbleStep {
    u16 onTime : 12; // In milliseconds
    u8 stopHard : 1;
    u8 flags : 3;
    u16 offTime : 12;
    u16 endFlags : 4;
};

// The state of the controllers, read once per frame. The structures add fields to the ones of the SDK.
namespace Pad {

struct WiiRemote : public KPADStatus {
    u32 repeat;
    u32 allHeld;
    u32 allPressed;
    u32 allReleased;
    u32 allRepeated;
    u32 repeatButtons;
    u16 repeatFrames;
    u8 readState; // 0 when the last read gave new data
    Vec2 stillPosition;    // The pointer has not moved away from here
    u32 pointerIdleFrames; // Frames without use of each part of the controller
    u32 idleFrames;
    u32 nunchukIdleFrames;
    u32 shake; // SHAKE_* bits
    u32 shakePressed;
    int probeResult;
    u32 extension;

    void Update(const KPADStatus* sample, u32 idleMask);
    void SetHeld(u32 held);

    bool IsRead() const { return readState == 0; }
    bool IsConnected() const { return wpad_err == WPAD_ERR_NONE || wpad_err == WPAD_ERR_CORRUPTED; }
};

#define PAD_HAS_EXTENSION(remote, type) ((remote)->wpad_err == WPAD_ERR_NONE && (remote)->dev_type == (type))

struct GameCube : public PADStatus {
    u32 held;
    u32 pressed;
    u32 released;
    u32 repeated;
    u32 repeatButtons;
    s16 stickChangeX;
    s16 stickChangeY;
    s16 substickChangeX;
    s16 substickChangeY;
    u16 repeatFrames;
    Vec2 stick;
    Vec2 substick;
    float leftTrigger;
    float rightTrigger;

    void Update(const PADStatus* sample);
    void SetHeld(u32 held);

    bool IsConnected() const { return err == PAD_ERR_NONE || err == PAD_ERR_TRANSFER; }
};

// The held buttons have the sticks as buttons too. The stick of the Nunchuk uses the bits of the main one.
#define PAD_STICK_UP 0x00010000
#define PAD_STICK_DOWN 0x00020000
#define PAD_STICK_LEFT 0x00040000
#define PAD_STICK_RIGHT 0x00080000
#define PAD_SUBSTICK_UP 0x00100000
#define PAD_SUBSTICK_DOWN 0x00200000
#define PAD_SUBSTICK_LEFT 0x00400000
#define PAD_SUBSTICK_RIGHT 0x00800000

// The direction of the second half of a fast back and forth movement
#define SHAKE_DOWN 0x1
#define SHAKE_UP 0x2
#define SHAKE_LEFT 0x4
#define SHAKE_RIGHT 0x8

// An alarm samples the controllers, and Update reads the oldest sample that is left
void Init(OSTime sampleInterval, int wiiRemoteCount);
OSTime GetSampleInterval(); // One sample per frame of the TV
void Update();
void SetDelay(int samples); // How far Update stays behind the newest sample
void SetConnectCallback(int channel, WPADCallback callback);

WiiRemote* GetWiiRemote(int channel);
int ProbeWiiRemote(int channel, u32* extension); // Returns an error of WPAD
GameCube* GetGameCube(int channel);

void StartWiiRumble(int channel, const RumbleStep* steps);
void StopWiiRumble(int channel);
void StartGameCubeRumble(int channel, const RumbleStep* steps);
void StopGameCubeRumble(int channel);
void EnableGameCubeRumble(bool enabled);

} // namespace Pad

// No controller rumbles while the object exists
class CDisablePadRumble {
public:
    CDisablePadRumble();
    ~CDisablePadRumble();
};

#endif
