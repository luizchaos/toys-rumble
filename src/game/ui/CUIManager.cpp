#include "game/ui/CUIManager.h"

CUIManager::CUIManager() {
    flags_ |= FLAG_ATTACHED;
}

CUIManager::~CUIManager() {}

CUIManager* CUIManager::GetManager() {
    return this;
}

void CUIManager::CheckFocus() {
    std::tr1::shared_ptr<BUI> focus = focus_.lock();
    if (focus && focus->GetManager() == this) {
        return;
    }
    focus_.reset();
}

void CUIManager::SetFocus(BUI* ui) {
    CheckFocus();

    std::tr1::shared_ptr<BUI> current = focus_.lock();
    std::tr1::shared_ptr<BUI> previous;
    if (current) {
        if (current.get() == ui) {
            return;
        }
        previous = current;
        focus_.reset();
        current.reset();
    }

    if (ui != NULL) {
        current = ui->shared_from_this();
        focus_ = current;
    }

    // Both receive the part that had the focus
    BUI* previousUi = previous.get();
    if (previous) {
        previousUi->CallAll(previousUi->focusCallbacks_, previousUi);
    }
    if (current) {
        current->CallAll(current->focusCallbacks_, previous.get());
    }
}

BUI* CUIManager::GetFocus() {
    return focus_.lock().get();
}

void CUIManager::SendInput(const IUIInput* input) {
    CheckFocus();
    std::tr1::shared_ptr<BUI> focus = focus_.lock();
    if (focus && focus->IsFocusable()) {
        focus->OnInput(input);
    }
}

void CUIManager::Calc() {
    BUI::Calc();
}

void CUIManager::CalcMtx() {
    BUI::CalcMtx();
}

void CUIManager::CalcView() {
    BUI::CalcView();
}

void CUIManager::Draw() {
    BUI::Draw();
}
