#ifndef GAME_INPUT_CCONTROLLERGCPAD_H
#define GAME_INPUT_CCONTROLLERGCPAD_H

#include "game/input/BController.h"

class CControllerGCPad : public BController {
public:
    virtual Type GetType() const;
    virtual void Update();
    virtual void StartRumble(const RumblePattern& pattern) const;
    virtual void StopRumble() const;
    virtual const wchar_t* GetButtonIcon(u32 button) const;
};

#endif
