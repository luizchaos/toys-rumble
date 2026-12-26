#include "game/ui/CDisplayPhaseCtrl.h"

#include "game/world/IGameMap.h"

CDisplayPhaseCtrl::CDisplayPhaseCtrl(CLayout* layout)
    : phase_(PHASE_HIDDEN), isWanted_(false), isForced_(false), layout_(layout), pane_(NULL) {}

CDisplayPhaseCtrl::~CDisplayPhaseCtrl() {}

void CDisplayPhaseCtrl::SetTarget(CLayout* layout, nw4r::lyt::Pane* pane) {
    layout_ = layout;
    pane_ = pane;
}

void CDisplayPhaseCtrl::SetTarget(CLayout* layout, const char* paneName) {
    layout_ = layout;
    pane_ = layout->FindPane(paneName);
}

void CDisplayPhaseCtrl::SetForced(bool isForced) {
    isForced_ = isForced;
}

void CDisplayPhaseCtrl::Show() {
    isWanted_ = true;
}

void CDisplayPhaseCtrl::Hide() {
    isWanted_ = false;
}

bool CDisplayPhaseCtrl::IsVisible() const {
    return phase_ != PHASE_HIDDEN;
}

void CDisplayPhaseCtrl::Begin() {
    switch (phase_) {
        case PHASE_HIDDEN:
            phase_ = PHASE_BEGIN;
            motion_ = layout_->PlayMotion("begin", pane_, 0.0f, 1.0f);
            layout_->PlayMotionNext("loop", pane_, 0.0f, 1.0f);
            break;
        case PHASE_BEGIN_THEN_HIDE:
            phase_ = PHASE_BEGIN;
            break;
        case PHASE_END:
            phase_ = PHASE_END_THEN_SHOW;
            break;
    }
}

void CDisplayPhaseCtrl::End() {
    switch (phase_) {
        case PHASE_BEGIN:
            phase_ = PHASE_BEGIN_THEN_HIDE;
            break;
        case PHASE_VISIBLE:
            phase_ = PHASE_END;
            motion_ = layout_->PlayMotion("end", pane_, 0.0f, 1.0f);
            break;
        case PHASE_END_THEN_SHOW:
            phase_ = PHASE_END;
            break;
    }
}

void CDisplayPhaseCtrl::Calc() {
    if ((!GetGameMap()->IsPaused() && isWanted_) || isForced_) {
        Begin();
    } else {
        End();
    }

    Phase phase = phase_;
    switch (phase) {
        case PHASE_BEGIN:
        case PHASE_BEGIN_THEN_HIDE:
            if (motion_->state_ == CLayout::CMotionProgram::STATE_FINISHED) {
                motion_.reset();
                phase_ = PHASE_VISIBLE;
                if (phase == PHASE_BEGIN_THEN_HIDE) {
                    End();
                }
            }
            break;
        case PHASE_END:
        case PHASE_END_THEN_SHOW:
            if (motion_->state_ == CLayout::CMotionProgram::STATE_FINISHED) {
                motion_.reset();
                phase_ = PHASE_HIDDEN;
                if (phase == PHASE_END_THEN_SHOW) {
                    Begin();
                }
            }
            break;
    }
}
