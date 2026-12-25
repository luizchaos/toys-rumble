#ifndef GAME_UI_IUILISTITEM_H
#define GAME_UI_IUILISTITEM_H

class CLayout;
class CUIList;

// What a line of a CUIList shows
class IUIListItem {
public:
    virtual ~IUIListItem() = 0;

    virtual bool IsSelectable() const;
    virtual void Update(CUIList* list, CLayout* layout); // Writes the item in the layout of a line
};

#endif
