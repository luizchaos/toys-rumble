#ifndef GAME_INPUT_ICONTROLLER_H
#define GAME_INPUT_ICONTROLLER_H

#include "game/ui/IUIInput.h"

struct RumblePattern;

class IController : public IUIInput {
public:
    enum Type {
        TYPE_GAMECUBE,
        TYPE_WII_REMOTE,
        TYPE_CLASSIC,
        TYPE_NUNCHUK,
        TYPE_COMPOSITION, // Several controllers that act as one
    };

    virtual Type GetType() const = 0;
    virtual s32 GetChannel() const = 0;
    virtual void StartRumble(const RumblePattern& pattern) const = 0;
    virtual void StopRumble() const = 0;
    virtual const wchar_t* GetButtonIcon(u32 button) const = 0; // Characters of the game's font
    virtual u32 GetDisconnectionCount() const = 0;
    virtual void Update() = 0;
};

#endif
