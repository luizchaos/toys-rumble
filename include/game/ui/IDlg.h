#ifndef GAME_UI_IDLG_H
#define GAME_UI_IDLG_H

#include "game/core/ICalcDraw.h"

// A window over the game
class IDlg : public ICalcDraw {
public:
    virtual ~IDlg() {}
    virtual bool CanClose() { return true; }
    virtual bool Close() = 0;
};

#endif
