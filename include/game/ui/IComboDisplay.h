#ifndef GAME_UI_ICOMBODISPLAY_H
#define GAME_UI_ICOMBODISPLAY_H

#include "game/core/ICalcDraw.h"
#include <memory>

// Shows how many enemies the players defeated without a pause
class IComboDisplay : public ICalcDraw {
public:
    virtual ~IComboDisplay() {}

    virtual int GetFramesLeft() const = 0;
    virtual void SetFramesLeft(int frames) = 0; // Until the combo ends
    virtual int GetCount() const = 0;
    virtual void SetCount(int count) = 0;
    virtual void Show() = 0;
};

std::tr1::shared_ptr<IComboDisplay> CreateComboDisplay(bool background);

#endif
