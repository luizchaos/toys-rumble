#ifndef GAME_UI_ISTRAPREMINDER_H
#define GAME_UI_ISTRAPREMINDER_H

#include "game/core/ICalcDraw.h"
#include <memory>

// The screen that asks the player to use the wrist strap of the controller
class IStrapReminder : public ICalcDraw {
public:
    virtual ~IStrapReminder() {}

    // Yields the fiber until the end of the screen. The second time, until the end of the "loading" motion.
    virtual void Finish() = 0;
};

std::tr1::shared_ptr<IStrapReminder> CreateStrapReminder(bool background);

#endif
