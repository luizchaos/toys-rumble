#ifndef GAME_UI_CUILIST_H
#define GAME_UI_CUILIST_H

#include "game/ui/BUILayout.h"
#include "game/ui/IUIListItem.h"
#include <vector>

// A list where the player selects an item. Its layout has the panes ITEM0, ITEM1... for the lines, and each line has
// its own layout, with the same name and "_item" at the end. When there are more items than lines, the list scrolls.
class CUIList : public BUILayout {
public:
    enum Orientation {
        ORIENTATION_VERTICAL, // Up and down change the item, left and right the page
        ORIENTATION_HORIZONTAL,
    };

    enum ScrollMode {
        SCROLL_LINES,
        SCROLL_PAGES,
    };

    CUIList();
    virtual ~CUIList();

    virtual void Calc();
    virtual void Draw();
    virtual void OnInput(const IUIInput* input);
    virtual void Load(const char* path, const char* name, const std::tr1::shared_ptr<FontMap>& fonts, int background);
    virtual void Load(const char* const* paths, const char* name, const std::tr1::shared_ptr<FontMap>& fonts,
                      int background);
    virtual void Update(); // Call this after a change in the items

    u32 GetLineCount() const;
    std::vector<std::tr1::shared_ptr<IUIListItem> >& GetItems() { return items_; }

    void Select(int index);
    int GetSelectedIndex();
    std::tr1::shared_ptr<IUIListItem> GetSelectedItem(); // Empty when the list is empty
    CLayout* GetSelectedLayout();                        // Of the line

    // The list scrolls to keep the selected item between these lines
    void SetScrollRange(u32 begin, u32 end);
    void SetScrollMode(int mode);
    void SetChangesPage(bool value);
    void SetAcceptsWhileHeld(bool value);
    int GetFirstIndex(); // Of the item in the first line

    CallbackList& GetSelectCallbacks() { return selectCallbacks_; }
    CallbackList& GetAcceptCallbacks() { return acceptCallbacks_; }
    CallbackList& GetScrollCallbacks() { return scrollCallbacks_; }

protected:
    std::tr1::shared_ptr<IUIListItem> GetItem(int index) { return GetItem(static_cast<u32>(index)); }
    std::tr1::shared_ptr<IUIListItem> GetItem(u32 index) {
        return index < items_.size() ? items_[index] : NULL;
    }

private:
    friend class CUIMenu;

    void UpdateScroll();
    void OnFocus(BUI* previous);

    int orientation_;
    int scrollMode_;
    std::vector<std::tr1::shared_ptr<CLayout> > lines_;
    std::vector<std::tr1::shared_ptr<IUIListItem> > items_;
    u32 selected_;
    u32 first_;
    int scrollBegin_;
    int scrollEnd_;
    bool changesPage_;      // With SCROLL_PAGES, the buttons for the next item can also go to the next page
    bool hoverNeedsFocus_;  // Without the focus, no line appears as selected
    bool acceptsWhileHeld_; // With the button held, each new item is accepted
    bool wraps_;            // From the last item to the first one
    // To know when the selected item is another one. The pointer to the object is never used to access it.
    std::tr1::weak_ptr<IUIListItem> previous_;
    IUIListItem* previousObject_;
    CallbackList selectCallbacks_;
    CallbackList acceptCallbacks_;
    CallbackList scrollCallbacks_;
};

#endif
