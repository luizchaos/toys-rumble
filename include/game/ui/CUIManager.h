#ifndef GAME_UI_CUIMANAGER_H
#define GAME_UI_CUIMANAGER_H

#include "game/ui/BUI.h"

// The root of the parts of a screen. It knows which one has the focus.
class CUIManager : public BUI {
public:
    CUIManager();
    virtual ~CUIManager();

    virtual void Calc();
    virtual void CalcMtx();
    virtual void CalcView();
    virtual void Draw();
    virtual CUIManager* GetManager();

    void SetFocus(BUI* ui); // NULL for none
    BUI* GetFocus();
    void CheckFocus(); // Takes the focus from a part that left the screen
    void SendInput(const IUIInput* input);

private:
    std::tr1::weak_ptr<BUI> focus_;
};

#endif
