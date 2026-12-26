// The functions of this file call each other, and the ones of the headers too
#pragma dont_inline on

#include "game/session/CPlayer.h"

#include "game/input/IController.h"
#include "game/toys/CPlayerPii.h"

CPlayer::State::State() : hasJoined(false), box(CPiiBox::TYPE_PLAYER, 1200) {}

CPlayer::CPlayer(int player)
    : flags_(0), player_(player), controller_(NULL), defeatCount_(0), collectedButtons_(0), lastButtons_(0) {}

CPlayer::~CPlayer() {}

bool CPlayer::Join() {
    if (state_.hasJoined) {
        return true;
    }
    state_.hasJoined = true;
    OnStateChange();
    return true;
}

void CPlayer::OnStateChange() {}

void CPlayer::Leave() {
    state_.hasJoined = false;
    state_.toy.reset();
    state_.nextToy.reset();
    OnStateChange();
}

void CPlayer::SaveState() {
    savedState_ = state_;
}

void CPlayer::RestoreState() {
    state_ = savedState_;
}

void CPlayer::SetController(IController* controller) {
    controller_ = controller;
}

void CPlayer::SetToy(CPlayerPii* toy) {
    toy_ = toy->GetShared();
    state_.toy = toy->GetData();
    ClearNextToyData();
}

namespace {

// NULL when the object left the world
template <typename T> std::tr1::shared_ptr<T> LockInWorld(std::tr1::weak_ptr<T> object) {
    std::tr1::shared_ptr<T> locked = object.lock();
    return locked && locked->IsInWorld() ? locked : std::tr1::shared_ptr<T>();
}

} // namespace

CPlayerPii* CPlayer::GetToy() {
    return LockInWorld(toy_).get();
}

void CPlayer::SetNextToyData(const std::tr1::shared_ptr<CPiiPersonalData>& data) {
    state_.nextToy = data;
}

void CPlayer::ClearNextToyData() {
    state_.nextToy.reset();
}

void CPlayer::FinishToyChange() {
    RemoveFlags(FLAG_WANTS_TOY_CHANGE);
}

void CPlayer::StartCollectingButtons() {
    AddFlags(FLAG_COLLECTS_BUTTONS);
    collectedButtons_ = controller_ ? controller_->GetHeld() : 0;
}

void CPlayer::StopCollectingButtons() {
    RemoveFlags(FLAG_COLLECTS_BUTTONS);
}

void CPlayer::Calc() {
    u32 buttons = controller_ ? controller_->GetHeld() : 0;
    if (CollectsButtons()) {
        collectedButtons_ |= buttons;
    } else {
        lastButtons_ = buttons;
    }
}
