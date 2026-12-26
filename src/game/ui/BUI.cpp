#include "game/ui/BUI.h"
#include "game/ui/Callbacks.h"

#include "game/ui/CUIManager.h"
#include "game/ui/IUIInput.h"

typedef std::list<std::tr1::shared_ptr<BUI> > ChildList;

BUI::BUI() : flags_(FLAG_VISIBLE | FLAG_FOCUSABLE), parent_(NULL) {}

BUI::~BUI() {
    while (!children_.empty()) {
        std::tr1::shared_ptr<BUI> child = children_.front();
        children_.pop_front();
        child->parent_ = NULL;
        child->flags_ &= ~FLAG_ATTACHED;
        child->OnDetached(this);
    }
}

CUIManager* BUI::GetManager() {
    return parent_ != NULL ? parent_->GetManager() : NULL;
}

void BUI::SetVisible(bool visible) {
    if (visible != ((flags_ & FLAG_VISIBLE) != 0)) {
        if (visible) {
            flags_ |= FLAG_VISIBLE;
        } else {
            flags_ &= ~FLAG_VISIBLE;
        }
        CallAll(visibilityCallbacks_, this);
    }
}

bool BUI::IsFocused() {
    CUIManager* manager = GetManager();
    if (manager != NULL) {
        return manager->GetFocus() == this;
    }
    return false;
}

bool BUI::AddChild(std::tr1::shared_ptr<BUI> child) {
    if (!child || (child->flags_ & FLAG_ATTACHED)) {
        return false;
    }

    children_.push_back(child);
    child->parent_ = this;
    child->flags_ |= FLAG_ATTACHED;
    child->OnAttached();
    return true;
}

bool BUI::RemoveChild(std::tr1::shared_ptr<BUI> child) {
    if (!child || child->parent_ != this) {
        return false;
    }

    for (ChildList::iterator it = children_.begin(); it != children_.end(); ++it) {
        if (*it == child) {
            children_.erase(it);
            child->parent_ = NULL;
            child->flags_ &= ~FLAG_ATTACHED;
            child->OnDetached(this);

            CUIManager* manager = GetManager();
            if (manager != NULL) {
                manager->CheckFocus();
            }
            return true;
        }
    }
    return false;
}

void BUI::OnAttached() {}

void BUI::OnDetached(BUI* parent) {}

BUI* BUI::FindNeighbor(int direction) {
    flags_ |= FLAG_SEARCHING;
    BUI* found = NULL;
    BUI* neighbor = GetNeighbor(direction);
    if (neighbor != NULL) {
        found = neighbor->FindFocusable(direction);
    }
    flags_ &= ~FLAG_SEARCHING;
    return found;
}

BUI* BUI::FindFocusable(int direction) {
    if (flags_ & FLAG_SEARCHING) {
        return NULL;
    }
    if (flags_ & FLAG_FOCUSABLE) {
        return this;
    }

    flags_ |= FLAG_SEARCHING;
    BUI* found = NULL;
    for (int i = 0; i < DIRECTION_COUNT; i++) {
        int next = (i + direction) % DIRECTION_COUNT;
        BUI* neighbor = GetNeighbor(next);
        if (neighbor != NULL) {
            found = neighbor->FindFocusable(next);
            if (found != NULL) {
                break;
            }
        }
    }
    flags_ &= ~FLAG_SEARCHING;
    return found;
}

void BUI::OnInput(const IUIInput* input) {
    for (int i = 0; i < DIRECTION_COUNT; i++) {
        if ((input->GetPressed() & (1 << i)) && GetNeighbor(i) != NULL) {
            BUI* neighbor = FindNeighbor(i);
            if (neighbor != NULL) {
                GetManager()->SetFocus(neighbor);
            }
            return;
        }
    }
    if (parent_ != NULL) {
        parent_->OnInput(input);
    }
}

void BUI::Calc() {
    for (ChildList::iterator it = children_.begin(); it != children_.end(); ++it) {
        (*it)->Calc();
    }
}

void BUI::CalcMtx() {
    for (ChildList::iterator it = children_.begin(); it != children_.end(); ++it) {
        (*it)->CalcMtx();
    }
}

void BUI::CalcView() {
    if (IsVisible()) {
        for (ChildList::iterator it = children_.begin(); it != children_.end(); ++it) {
            (*it)->CalcView();
        }
    }
}

void BUI::Draw() {
    if (IsVisible()) {
        for (ChildList::iterator it = children_.begin(); it != children_.end(); ++it) {
            (*it)->Draw();
        }
    }
}
