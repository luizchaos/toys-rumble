#ifndef GAME_UI_CUIMENUITEM_H
#define GAME_UI_CUIMENUITEM_H

#include "game/ui/CUIList.h"
#include <string>

// An option of a CUIMenu
class CUIMenuItem : public IUIListItem {
public:
    // With a negative value, the player cannot select the item
    CUIMenuItem(const std::wstring& title, int value, float width);
    virtual ~CUIMenuItem();

    virtual bool IsSelectable() const;
    virtual void Update(CUIList* list, CLayout* layout);

    float GetWidth() const { return width_; }
    int GetValue() const { return value_; }

private:
    float width_;
    std::wstring title_;
    int value_;
};

#endif
