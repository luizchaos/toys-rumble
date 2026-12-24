#ifndef GAME_INPUT_CCONTROLLERCOMPOSITION_H
#define GAME_INPUT_CCONTROLLERCOMPOSITION_H

#include "game/input/BController.h"
#include <vector>

// Several controllers that act as one
class CControllerComposition : public BController {
public:
    virtual Type GetType() const;
    virtual void Update();
    virtual void StartRumble(const RumblePattern& pattern) const;
    virtual void StopRumble() const;
    virtual const wchar_t* GetButtonIcon(u32 button) const;

    void SetControllers(const std::vector<IController*>& controllers);
    const std::vector<IController*>& GetControllers() const { return mControllers; }

private:
    std::vector<IController*> mControllers;
};

#endif
