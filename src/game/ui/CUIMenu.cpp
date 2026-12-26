#include "game/ui/CUIMenu.h"
#include "game/ui/Callbacks.h"

#include "game/core/CFiber.h"
#include "game/text/Format.h"
#include "game/ui/IUIInput.h"
#include <algorithm>
#include <math.h>

CUIMenuItem::CUIMenuItem(const std::wstring& title, int value, float width)
    : width_(width), title_(title), value_(value) {}

CUIMenuItem::~CUIMenuItem() {}

bool CUIMenuItem::IsSelectable() const {
    return value_ >= 0;
}

void CUIMenuItem::Update(CUIList* list, CLayout* layout) {
    bool selectable = IsSelectable();
    layout->SetVisible("TITLE_c", selectable);
    layout->SetVisible("TITLE_DISABLED_c", !selectable);
    if (selectable) {
        layout->SetText("TITLE", title_.c_str());
    } else {
        layout->SetText("TITLE_DISABLED", title_.c_str());
    }
}

CUIMenu::CUIMenu() : isLoaded_(false), row_(-1) {}

CUIMenu::~CUIMenu() {}

void CUIMenu::Load(int columns, int rows, const char* path, const char* name,
                   const std::tr1::shared_ptr<FontMap>& fonts, int background) {
    const char* paths[] = {path, NULL};
    Load(columns, rows, paths, name, fonts, background);
}

void CUIMenu::Load(int columns, int rows, const char* const* paths, const char* name,
                   const std::tr1::shared_ptr<FontMap>& fonts, int background) {
    CUIList::Load(paths, name, fonts, background);
    CLayout* layout = GetLayout();
    layout->CalculateMtx(true);
    columns_ = columns;
    rows_ = rows;

    int lineCount = GetLineCount();
    PaneRect items;
    float itemWidth;
    for (int i = 0; i < lineCount; i++) {
        nw4r::lyt::Pane* pane = layout->FindPane(FormatString("ITEM%d", i).c_str());
        PaneRect item = GetPaneRect(pane);
        if (i == 0) {
            items = item;
            itemWidth = pane->GetSize().width;
            itemHeight_ = pane->GetSize().height;
        } else {
            items = GetUnion(items, item);
        }
    }
    center_.x = (items.left + items.right) / 2.0f;
    center_.y = (items.bottom + items.top) / 2.0f;
    float width = items.GetWidth();
    float height = items.GetHeight();

    nw4r::lyt::Pane* windowPane = layout->FindPane("BK");
    if (windowPane == NULL) {
        windowPane = layout->FindPane("BK0");
    }
    PaneRect window = GetPaneRect(windowPane);
    window_.left = window.left + width / 2.0f;
    window_.right = window.right - width / 2.0f;
    window_.bottom = window.bottom + height / 2.0f;
    window_.top = window.top - height / 2.0f;

    nw4r::lyt::Pane* title = layout->FindPane("TITLE");
    if (title != NULL) {
        titlePosition_.x = title->GetTranslate().x;
        titlePosition_.y = title->GetTranslate().y;
        switch (title->GetBasePositionH()) {
        case 0:
            titlePosition_.x += width / 2.0f;
            break;
        case 2:
            titlePosition_.x -= width / 2.0f;
            break;
        }
        switch (title->GetBasePositionV()) {
        case 2:
            titlePosition_.y += height / 2.0f;
            break;
        case 0:
            titlePosition_.y -= height / 2.0f;
            break;
        }
        titleWidth_ = 0.0f;
    }

    int fileColumns = static_cast<int>(roundf(width / itemWidth));
    int fileRows = static_cast<int>(roundf(height / itemHeight_));
    fileColumns = std::max(1, fileColumns);
    fileRows = std::max(1, fileRows);
    if (fileColumns * fileRows < lineCount) {
        fileColumns = (lineCount + fileRows - 1) / fileRows;
    }
    if (fileColumns >= 2) {
        columnSpace_ = (width - itemWidth * fileColumns) / (fileColumns - 1);
    } else {
        columnSpace_ = 0.0f;
    }
    if (fileRows >= 2) {
        rowSpace_ = (height - itemHeight_ * fileRows) / (fileRows - 1);
    } else {
        rowSpace_ = 0.0f;
    }
    isLoaded_ = true;
    Update();
}

void CUIMenu::Update() {
    if (!isLoaded_) {
        return;
    }

    CUIList::Update();
    int first = GetFirstIndex();
    int count = std::min(static_cast<int>(items_.size()) - first, static_cast<int>(GetLineCount()));
    CLayout* layout = GetLayout();
    float itemWidth = 0.0f;
    for (u32 i = 0; i < count; i++) {
        std::tr1::shared_ptr<CUIMenuItem> item = std::tr1::dynamic_pointer_cast<CUIMenuItem>(items_[i]);
        if (item) {
            itemWidth = std::max(itemWidth, item->GetWidth());
        }
    }

    float itemsWidth = columns_ * (itemWidth + columnSpace_) - columnSpace_;
    float width = std::max(itemsWidth, titleWidth_);
    float height = rows_ * (itemHeight_ + rowSpace_) - rowSpace_;
    PaneRect window;
    window.left = window_.left - width / 2.0f;
    window.right = window_.right + width / 2.0f;
    window.bottom = window_.bottom - height / 2.0f;
    window.top = window_.top + height / 2.0f;
    nw4r::lyt::Pane* windowPane = layout->FindPane("BK");
    if (windowPane != NULL) {
        SetPaneRect(windowPane, window);
    } else {
        for (int i = 0;; i++) {
            nw4r::lyt::Pane* pane = layout->FindPane(FormatString("BK%d", i).c_str());
            if (pane == NULL) {
                break;
            }
            SetPaneRect(pane, window);
        }
    }

    nw4r::lyt::Pane* title = layout->FindPane("TITLE");
    if (title != NULL) {
        nw4r::math::VEC3 position;
        position.x = titlePosition_.x;
        position.y = titlePosition_.y;
        position.z = title->GetTranslate().z;
        switch (title->GetBasePositionH()) {
        case 0:
            position.x -= width / 2.0f;
            break;
        case 2:
            position.x += width / 2.0f;
            break;
        }
        switch (title->GetBasePositionV()) {
        case 2:
            position.y -= height / 2.0f;
            break;
        case 0:
            position.y += height / 2.0f;
            break;
        }
        title->SetTranslate(position);
    }

    for (int i = 0; i < count; i++) {
        nw4r::lyt::Pane* pane = layout->FindPane(FormatString("ITEM%d", i).c_str());
        int column = i / rows_;
        int row = i % rows_;
        PaneRect item;
        item.left = center_.x - itemsWidth / 2.0f + column * (itemWidth + columnSpace_);
        item.right = item.left + itemWidth;
        item.top = center_.y + height / 2.0f - row * (itemHeight_ + rowSpace_);
        item.bottom = item.top - itemHeight_;
        SetPaneRect(pane, item);
    }
    layout->SetMoved();
}

void CUIMenu::SetTitle(const wchar_t* title) {
    if (title != NULL) {
        nw4r::lyt::TextBox* pane = GetLayout()->SetText("TITLE", title);
        if (pane != NULL) {
            titleWidth_ = pane->GetTextDrawRect().GetWidth();
        }
    }
}

void CUIMenu::OnInput(const IUIInput* input) {
    if (columns_ >= 1) {
        int direction = 0;
        u32 pressed = input->GetPressed();
        u32 active = pressed | input->GetRepeated();
        if (active & BUTTON_RIGHT) {
            direction = 1;
        } else if (active & BUTTON_LEFT) {
            direction = -1;
        } else if (active & (BUTTON_UP | BUTTON_DOWN)) {
            row_ = -1;
        }

        if (direction != 0) {
            const int count = items_.size();
            int placeCount = (rows_ + count - 1) / rows_ * rows_;
            const int selected = GetSelectedIndex();
            int place = selected;
            if (row_ < 0) {
                row_ = place % rows_;
            } else if (row_ < rows_) {
                place = row_ + selected / rows_ * rows_;
            }

            while (true) {
                place += rows_ * direction;
                if (wraps_ && ((direction > 0 && (pressed & BUTTON_RIGHT)) ||
                               (direction < 0 && (pressed & BUTTON_LEFT)))) {
                    place = (place + placeCount) % placeCount;
                }
                if (place < 0 || place >= placeCount || selected == place) {
                    break;
                }

                // The nearest item of the column that can be selected
                int begin = place / rows_ * rows_;
                int end = std::min(begin + rows_, count);
                if (begin <= place && place < end) {
                    std::tr1::shared_ptr<IUIListItem> item = GetItem(place);
                    if (item && item->IsSelectable()) {
                        Select(place);
                        goto done;
                    }
                }
                for (int distance = 1; distance < rows_; distance++) {
                    int below = place + distance;
                    int above = place - distance;
                    if (begin <= below && below < end) {
                        std::tr1::shared_ptr<IUIListItem> item = GetItem(below);
                        if (item && item->IsSelectable()) {
                            Select(below);
                            goto done;
                        }
                    }
                    if (begin <= above && above < end) {
                        std::tr1::shared_ptr<IUIListItem> item = GetItem(above);
                        if (item && item->IsSelectable()) {
                            Select(above);
                            goto done;
                        }
                    }
                }
            }
            return;
        }
    }
    CUIList::OnInput(input);
done:
    return;
}

namespace {

typedef std::vector<std::tr1::shared_ptr<IUIListItem> > ItemList;

std::tr1::shared_ptr<IUIListItem> RunMenu(const wchar_t* title, ItemList& items, int columns, int rows, int value,
                                          const MenuCallback* callbacks, IUIInput* input,
                                          std::tr1::shared_ptr<CUIManager> manager, const char* const* paths,
                                          const char* name, const std::tr1::shared_ptr<FontMap>& fonts,
                                          int background);

} // namespace

// The original calls every inline function in the functions that run the menu
#pragma dont_inline on

int RunMenu(const MenuParams& params, const MenuCallback& callbacks, IUIInput* input,
            std::tr1::shared_ptr<CUIManager> manager, std::tr1::shared_ptr<FontMap> fonts, bool background) {
    // Another copy of the layout of an item, to know the size of each title
    std::tr1::shared_ptr<CLayout> layout(new CLayout);
    layout->Load(params.paths, (std::string(params.layoutName) + "_item").c_str(), fonts, background);
    PaneRect title = GetPaneRect(layout->FindPane("TITLE_SIZE"));
    PaneRect whole = GetPaneRect(layout->FindPane("SIZE"));
    float space = whole.GetWidth() - title.GetWidth();

    ItemList items;
    items.reserve(params.optionCount);
    for (u32 i = 0; i < params.optionCount; i++) {
        const MenuOption& option = params.options[i];
        float width = space + layout->SetText("TITLE", option.title)->GetTextDrawRect().GetWidth();
        std::tr1::shared_ptr<CUIMenuItem> item(new CUIMenuItem(std::wstring(option.title), option.value, width));
        items.push_back(item);
    }

    std::tr1::shared_ptr<IUIListItem> result =
        RunMenu(params.title, items, params.columns, params.rows, params.selected, &callbacks, input, manager,
                params.paths, params.layoutName, fonts, background);
    std::tr1::shared_ptr<CUIMenuItem> item = std::tr1::dynamic_pointer_cast<CUIMenuItem>(result);
    if (!item) {
        return -1;
    }
    return item->GetValue();
}

#pragma dont_inline reset

namespace {

void OnAccept(BUI* menu, bool* accepted, const MenuCallback* callbacks) {
    *accepted = true;
    if (callbacks != NULL) {
        callbacks->accept_.Call(menu);
    }
}

void OnSelect(BUI* menu, const MenuCallback* callbacks) {
    if (callbacks != NULL) {
        callbacks->select_.Call(menu);
    }
}

#pragma dont_inline on

std::tr1::shared_ptr<IUIListItem> RunMenu(const wchar_t* title, ItemList& items, int columns, int rows, int value,
                                          const MenuCallback* callbacks, IUIInput* input,
                                          std::tr1::shared_ptr<CUIManager> manager, const char* const* paths,
                                          const char* name, const std::tr1::shared_ptr<FontMap>& fonts,
                                          int background) {
    std::tr1::shared_ptr<BUILayout> root(new BUILayout);
    root->Load(paths, (std::string(name) + "_root").c_str(), fonts, background);
    std::tr1::shared_ptr<CUIMenu> menu(new CUIMenu);
    menu->Load(columns, rows, paths, name, fonts, background);
    manager->AddChild(root);
    root->AttachChild("MENU", menu);

    bool accepted = false;
    menu->GetAcceptCallbacks().Add(std::tr1::bind(OnAccept, std::tr1::placeholders::_1, &accepted, callbacks));
    menu->GetSelectCallbacks().Add(std::tr1::bind(OnSelect, std::tr1::placeholders::_1, callbacks));
    menu->GetItems() = items;
    menu->SetTitle(title);

    if (value >= 0) {
        int index = 0;
        for (ItemList::iterator it = items.begin(); it != items.end(); ++it) {
            std::tr1::shared_ptr<CUIMenuItem> item = std::tr1::dynamic_pointer_cast<CUIMenuItem>(*it);
            if (item && value == item->GetValue()) {
                if (item->IsSelectable()) {
                    menu->Select(index);
                } else {
                    value = -1;
                }
                break;
            }
            index++;
        }
    }
    if (value < 0) {
        int index = 0;
        for (ItemList::iterator it = items.begin(); it != items.end(); ++it) {
            if (*it && (*it)->IsSelectable()) {
                menu->Select(index);
                break;
            }
            index++;
        }
    }
    menu->Update();

    BUI* previousFocus = manager->GetFocus();
    manager->SetFocus(menu.get());
    root->GetLayout()->PlayMotion("begin")->Wait();

    std::tr1::shared_ptr<IUIListItem> result;
    bool isMissing = input == NULL;
    while (true) {
        if (isMissing || !input->IsConnected()) {
            break;
        }
        if (input->GetPressed() & BUTTON_1) {
            if (callbacks != NULL) {
                callbacks->cancel_.Call(menu.get());
            }
            break;
        }
        manager->SendInput(input);
        if (accepted) {
            menu->GetSelectedLayout()->PlayMotion("selected", "HOVER", 0.0f, 1.0f)->Wait();
            result = menu->GetSelectedItem();
            break;
        }
        CFiber::Yield();
    }

    root->GetLayout()->PlayMotion("end")->Wait();
    manager->RemoveChild(root);
    manager->SetFocus(previousFocus);
    return result;
}

#pragma dont_inline reset

} // namespace
