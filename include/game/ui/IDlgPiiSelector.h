#ifndef GAME_UI_IDLGPIISELECTOR_H
#define GAME_UI_IDLGPIISELECTOR_H

#include <memory>

#include "game/ui/IDlg.h"

class CPiiPersonalData;
class IController;

// Where each player takes a toy from the box
class IDlgPiiSelector : public IDlg {
public:
    virtual ~IDlgPiiSelector() {}
    virtual bool IsShown(int player) = 0;
    virtual void Show(int player, bool isShown) = 0;
    virtual bool IsEntranceShown() = 0;
    virtual void ShowEntrance() = 0; // For the players that can join
    virtual void SetEntranceToy(IController* controller, const std::tr1::shared_ptr<CPiiPersonalData>& toy) = 0;

    static std::tr1::shared_ptr<IDlgPiiSelector> Create(bool background);
};

#endif
