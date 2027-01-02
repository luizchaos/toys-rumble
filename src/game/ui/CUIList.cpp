#include "game/ui/CUIList.h"

#include "game/core/Math.h"
#include "game/text/Format.h"
#include "game/ui/CUIManager.h"
#include "game/ui/IUIInput.h"

IUIListItem::~IUIListItem() {}

bool IUIListItem::IsSelectable() const {
    return true;
}

void IUIListItem::Update(CUIList* list, CLayout* layout) {}

CUIList::CUIList()
    : orientation_(ORIENTATION_VERTICAL), scrollMode_(SCROLL_LINES), selected_(0), first_(0), scrollBegin_(0),
      scrollEnd_(0), changesPage_(false), hoverNeedsFocus_(false), acceptsWhileHeld_(false), wraps_(true),
      previousObject_(NULL) {}

CUIList::~CUIList() {}

void CUIList::Load(const char* path, const char* name, const std::tr1::shared_ptr<FontMap>& fonts, int background) {
    const char* paths[] = {path, NULL};
    Load(paths, name, fonts, background);
}

void CUIList::Load(const char* const* paths, const char* name, const std::tr1::shared_ptr<FontMap>& fonts,
                   int background) {
    BUILayout::Load(paths, name, fonts, background);

    std::string lineName(name);
    lineName += "_item";
    std::vector<std::tr1::shared_ptr<CLayout> > lines;
    while (true) {
        nw4r::lyt::Pane* pane = GetLayout()->FindPane(FormatString("ITEM%d", lines.size()).c_str());
        if (pane == NULL) {
            break;
        }
        std::tr1::shared_ptr<CLayout> line(new CLayout);
        line->Load(paths, lineName.c_str(), fonts, background);
        lines.push_back(line);
        GetLayout()->AttachLayout(pane, line.get());
    }
    if (lines.empty()) {
        CLayout::OnError(CLayout::CInitializeException(CLayout::LOAD_ERROR_NO_LAYOUT, paths, name, fonts));
        return;
    }

    lines.swap(lines_);
    scrollEnd_ = lines_.size();
    GetFocusCallbacks().Add(std::tr1::bind(&CUIList::OnFocus, this, std::tr1::placeholders::_1));
    Update();
}

u32 CUIList::GetLineCount() const {
    return lines_.size();
}

void CUIList::Select(int index) {
    selected_ = index;
    Update();
}

int CUIList::GetSelectedIndex() {
    if (items_.size() <= selected_) {
        if (items_.empty()) {
            selected_ = 0;
        } else {
            selected_ = items_.size() - 1;
        }
    }
    return selected_;
}

std::tr1::shared_ptr<IUIListItem> CUIList::GetSelectedItem() {
    GetSelectedIndex();
    if (!items_.empty()) {
        return items_[selected_];
    }
    return std::tr1::shared_ptr<IUIListItem>();
}

CLayout* CUIList::GetSelectedLayout() {
    UpdateScroll();
    int line = selected_ - first_;
    if (line >= 0 && line < static_cast<int>(lines_.size())) {
        return lines_[line].get();
    }
    return NULL;
}

void CUIList::SetScrollRange(u32 begin, u32 end) {
    scrollBegin_ = Clamp<u32>(begin, 0, lines_.size() - 1);
    scrollEnd_ = Clamp<u32>(end, scrollBegin_ + 1, lines_.size());
    Update();
}

void CUIList::SetChangesPage(bool value) {
    changesPage_ = value;
}

void CUIList::SetAcceptsWhileHeld(bool value) {
    acceptsWhileHeld_ = value;
}

int CUIList::GetFirstIndex() {
    UpdateScroll();
    return first_;
}

void CUIList::SetScrollMode(int mode) {
    scrollMode_ = mode;
    Update();
}

void CUIList::UpdateScroll() {
    GetSelectedIndex();
    if (items_.size() <= lines_.size()) {
        first_ = 0;
    } else if (scrollMode_ != SCROLL_PAGES) {
        int selected = selected_;
        int first = first_;
        int begin = scrollBegin_;
        int end = scrollEnd_;
        if (selected < first + begin) {
            first = selected - begin;
        } else if (first + end <= selected) {
            first = selected - end + 1;
        }
        int last = items_.size() - lines_.size();
        first_ = Clamp(first, 0, last);
    } else {
        first_ = selected_ / lines_.size() * lines_.size();
    }
}

void CUIList::Update() {
    UpdateScroll();
    GetLayout()->SetVisible("BACKWARD", first_ != 0);
    GetLayout()->SetVisible("FORWARD", first_ + lines_.size() < items_.size());

    bool fits = items_.size() <= lines_.size();
    GetLayout()->SetVisible("VSCROLL", fits);
    GetLayout()->SetVisible("HSCROLL", fits);
    float position = items_.empty() ? 0.0f : static_cast<float>(first_) / items_.size();
    float length = items_.size() <= lines_.size() ? 1.0f : static_cast<float>(lines_.size()) / items_.size();
    if (1.0f - position < length) {
        length = 1.0f - position;
    }
    nw4r::lyt::Pane* thumb = GetLayout()->FindPane("VSCROLL_THUMB");
    if (thumb != NULL) {
        nw4r::lyt::Pane* track = GetLayout()->FindPane("VSCROLL_BK");
        if (track != NULL) {
            nw4r::lyt::Size size = track->GetSize();
            thumb->SetSize(nw4r::lyt::Size(size.width, size.height * length));
            thumb->SetTranslate(nw4r::math::VEC3(0.0f, -size.height * position, 0.0f));
        }
    }
    thumb = GetLayout()->FindPane("HSCROLL_THUMB");
    if (thumb != NULL) {
        nw4r::lyt::Pane* track = GetLayout()->FindPane("HSCROLL_BK");
        if (track != NULL) {
            nw4r::lyt::Size size = track->GetSize();
            thumb->SetSize(nw4r::lyt::Size(size.width * length, size.height));
            thumb->SetTranslate(nw4r::math::VEC3(size.width * position, 0.0f, 0.0f));
        }
    }

    GetLayout()->SetVisible("PAGE_NUM", scrollMode_ == SCROLL_PAGES);
    GetLayout()->SetText("PAGE_NUM_CUR", FormatString(L"%d", first_ / lines_.size() + 1).c_str());
    GetLayout()->SetText("PAGE_NUM_MAX",
                         FormatString(L"%d", (items_.size() + lines_.size() - 1) / lines_.size()).c_str());

    for (u32 i = 0; i < lines_.size(); i++) {
        u32 index = first_ + i;
        bool exists = index < items_.size();
        lines_[i]->SetVisible(exists);
        if (exists) {
            bool hover = index == selected_;
            if (hover && hoverNeedsFocus_ && !IsFocused()) {
                hover = false;
            }
            lines_[i]->SetVisible("HOVER", hover);
            if (index == selected_) {
                lines_[i]->PlayMotion("hover", "HOVER", 0.0f, 1.0f);
            }
            items_[index]->Update(this, lines_[i].get());
        }
    }

    std::tr1::shared_ptr<IUIListItem> previous = previous_.lock();
    std::tr1::shared_ptr<IUIListItem> current = GetSelectedItem();
    bool changed = previous.get() != previousObject_ || previous.get() != current.get();
    previous_ = current;
    previousObject_ = current.get();
    if (changed) {
        CallAll(selectCallbacks_, this);
    }
}

namespace {

// For each orientation: the previous and the next item, the previous and the next page
const int directions[][4] = {
    {BUI::DIRECTION_UP, BUI::DIRECTION_DOWN, BUI::DIRECTION_LEFT, BUI::DIRECTION_RIGHT},
    {BUI::DIRECTION_LEFT, BUI::DIRECTION_RIGHT, BUI::DIRECTION_UP, BUI::DIRECTION_DOWN},
};
const u32 buttons[][4] = {
    {BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT},
    {BUTTON_LEFT, BUTTON_RIGHT, BUTTON_UP, BUTTON_DOWN},
};

} // namespace

void CUIList::OnInput(const IUIInput* input) {
    const int* direction = directions[orientation_];
    const u32* button = buttons[orientation_];
    u32 previousSelected = selected_;
    u32 previousFirst = first_;
    bool accepted = false;
    u32 pressed = input->GetPressed();
    u32 active = pressed | input->GetRepeated();
    u32 lineCount = lines_.size();

    if (button[2] & active) {
        GetSelectedIndex();
        if (lineCount <= selected_) {
            selected_ -= lineCount;
        } else if ((pressed & button[2]) && wraps_ && !items_.empty()) {
            selected_ += items_.size() / lineCount * lineCount;
            selected_ = std::min(selected_, items_.size() - 1);
        } else {
            selected_ = 0;
        }
    } else if (button[3] & active) {
        GetSelectedIndex();
        if (selected_ + lineCount < items_.size()) {
            selected_ += lineCount;
        } else if (!items_.empty()) {
            if (selected_ / lineCount < (items_.size() + lineCount - 1) / lineCount - 1) {
                selected_ = items_.size() - 1;
            } else if ((pressed & button[3]) && wraps_) {
                selected_ %= lineCount;
            } else {
                selected_ = items_.size() - 1;
            }
        } else {
            selected_ = 0;
        }
    } else if (pressed & BUTTON_2) {
        GetSelectedIndex();
        if (!items_.empty()) {
            CallAll(acceptCallbacks_, this);
            accepted = true;
        }
    } else {
        int moved = DIRECTION_COUNT;
        if (button[0] & active) {
            moved = direction[0];
            GetSelectedIndex();
            if (!items_.empty()) {
                while (true) {
                    if (selected_ == 0) {
                        if (!wraps_ || !(pressed & button[0])) {
                            selected_ = previousSelected;
                            break;
                        }
                        selected_ = items_.size();
                    }
                    selected_--;
                    if (selected_ == previousSelected) {
                        break;
                    }
                    if (items_[selected_]->IsSelectable()) {
                        break;
                    }
                }
            }
        } else if (button[1] & active) {
            moved = direction[1];
            GetSelectedIndex();
            if (!items_.empty()) {
                while (true) {
                    if (selected_ == items_.size() - 1) {
                        if (!wraps_ || !(pressed & button[1])) {
                            selected_ = previousSelected;
                            break;
                        }
                        selected_ = 0;
                        selected_--;
                    }
                    selected_++;
                    if (selected_ == previousSelected) {
                        break;
                    }
                    if (items_[selected_]->IsSelectable()) {
                        break;
                    }
                }
            }
        }

        // Before the next page, the focus can go to the neighbor in that direction
        if (selected_ != previousSelected && scrollMode_ == SCROLL_PAGES) {
            UpdateScroll();
            if (first_ != previousFirst) {
                if (GetNeighbor(moved) != NULL) {
                    BUI* neighbor = FindNeighbor(moved);
                    if (neighbor != NULL) {
                        selected_ = previousSelected;
                        first_ = previousFirst;
                        GetManager()->SetFocus(neighbor);
                        return;
                    }
                }
                if (!changesPage_) {
                    selected_ = previousSelected;
                    first_ = previousFirst;
                    return;
                }
            }
        }
    }

    if (selected_ != previousSelected) {
        if (acceptsWhileHeld_ && !accepted && (input->GetHeld() & BUTTON_2) && !items_.empty()) {
            CallAll(acceptCallbacks_, this);
        }
        Update();
        if (previousFirst != first_) {
            CallAll(scrollCallbacks_, this);
        }
    } else {
        BUI::OnInput(input);
    }
}

void CUIList::Calc() {
    BUILayout::Calc();
    for (std::vector<std::tr1::shared_ptr<CLayout> >::iterator it = lines_.begin(); it != lines_.end(); ++it) {
        (*it)->Calc();
    }
}

void CUIList::Draw() {
    BUILayout::Draw();
    for (std::vector<std::tr1::shared_ptr<CLayout> >::iterator it = lines_.begin(); it != lines_.end(); ++it) {
        (*it)->Draw();
    }
}

void CUIList::OnFocus(BUI* previous) {
    if (IsFocused()) {
        GetLayout()->PlayMotion("normal_hover");
        GetLayout()->PlayMotionNext("hover");
    } else {
        GetLayout()->PlayMotion("hover_normal");
        GetLayout()->PlayMotionNext("normal");
    }
    Update();
}

// At the end, for the order of the data
#include "game/ui/Callbacks.h"
