#ifndef GAME_INPUT_PAD_H
#define GAME_INPUT_PAD_H

#include "revolution/kpad.h"
#include "revolution/pad.h"

struct RumbleStep {
    u16 onTime : 12; // In milliseconds
    u16 stopHard : 1;
    u16 flags : 3;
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

    bool IsConnected() const { return err == PAD_ERR_NONE || err == PAD_ERR_TRANSFER; }
};

// `held` of GameCube has the sticks as buttons too
#define PAD_STICK_UP 0x00010000
#define PAD_STICK_DOWN 0x00020000
#define PAD_STICK_LEFT 0x00040000
#define PAD_STICK_RIGHT 0x00080000

WiiRemote* GetWiiRemote(int channel);
int ProbeWiiRemote(int channel, u32* extension); // Returns an error of WPAD
GameCube* GetGameCube(int channel);

void StartWiiRumble(int channel, const RumbleStep* steps);
void StopWiiRumble(int channel);
void StartGameCubeRumble(int channel, const RumbleStep* steps);
void StopGameCubeRumble(int channel);

} // namespace Pad

#endif
