#ifndef GAME_INPUT_CCONTROLLERCLASSIC_H
#define GAME_INPUT_CCONTROLLERCLASSIC_H

#include "game/input/BController.h"
#include "game/input/Pad.h"

class CControllerClassic : public BController {
public:
    virtual Type GetType() const;
    virtual void Update();
    virtual const wchar_t* GetButtonIcon(u32 button) const;
};

// For the Wii Remote, which can take the place of a Classic Controller connected to it
const wchar_t* GetClassicButtonIcon(u32 button);
u32 GetClassicHeld(const Pad::WiiRemote* remote);

#endif
