#ifndef GAME_UI_CDISPLAYPHASECTRL_H
#define GAME_UI_CDISPLAYPHASECTRL_H

#include "game/core/ICalcDraw.h"
#include "game/ui/CLayout.h"
#include <memory>

// Shows and hides a part of the screen with the motions "begin", "loop" and "end" of its layout. A change waits for
// the end of the current motion. While the game is paused, only the forced parts are visible.
class CDisplayPhaseCtrl : public ICalc {
public:
    explicit CDisplayPhaseCtrl(CLayout* layout);
    virtual ~CDisplayPhaseCtrl();

    virtual void Calc();

    void SetTarget(CLayout* layout, nw4r::lyt::Pane* pane);
    void SetTarget(CLayout* layout, const char* paneName);

    void SetForced(bool isForced);
    void Show();
    void Hide();
    bool IsVisible() const;
    bool IsActive() const { return phase_ != PHASE_HIDDEN; } // The same, but always expanded

private:
    enum Phase {
        PHASE_HIDDEN,
        PHASE_BEGIN,
        PHASE_BEGIN_THEN_HIDE,
        PHASE_VISIBLE,
        PHASE_END,
        PHASE_END_THEN_SHOW,
    };

    void Begin();
    void End();

    Phase phase_;
    bool isWanted_;
    bool isForced_;
    CLayout* layout_;
    nw4r::lyt::Pane* pane_;
    CLayout::MotionPtr motion_;
};

#endif
