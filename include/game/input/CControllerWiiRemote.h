#ifndef GAME_INPUT_CCONTROLLERWIIREMOTE_H
#define GAME_INPUT_CCONTROLLERWIIREMOTE_H

#include "game/input/BController.h"

// The Wii Remote, held sideways
class CControllerWiiRemote : public BController {
public:
    CControllerWiiRemote();

    bool UsesClassic() const { return mUsesClassic; }

    virtual Type GetType() const;
    virtual void Update();
    virtual void StartRumble(const RumblePattern& pattern) const;
    virtual void StopRumble() const;
    virtual const wchar_t* GetButtonIcon(u32 button) const;

private:
    bool mUsesClassic; // The player uses the Classic Controller connected to it
};

#endif
