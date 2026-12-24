#ifndef GAME_INPUT_CCONTROLLERNUNCHAKU_H
#define GAME_INPUT_CCONTROLLERNUNCHAKU_H

#include "game/input/BController.h"

// The Nunchuk, used without the buttons of the Wii Remote
class CControllerNunchaku : public BController {
public:
    virtual Type GetType() const;
    virtual void Update();
    virtual const wchar_t* GetButtonIcon(u32 button) const;
};

#endif
