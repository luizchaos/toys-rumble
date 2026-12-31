#ifndef GAME_UI_CUIMENU_H
#define GAME_UI_CUIMENU_H

#include "game/ui/CUIList.h"
#include "game/ui/CUIManager.h"
#include "game/ui/CUIMenuItem.h"
#include "game/ui/PaneRect.h"

// A list with several columns, whose window has the size of its items. The items go down the first column, and then
// to the next one.
class CUIMenu : public CUIList {
public:
    CUIMenu();
    virtual ~CUIMenu();

    virtual void OnInput(const IUIInput* input);
    virtual void Update();
    virtual void Load(int columns, int rows, const char* path, const char* name,
                      const std::tr1::shared_ptr<FontMap>& fonts, int background);
    virtual void Load(int columns, int rows, const char* const* paths, const char* name,
                      const std::tr1::shared_ptr<FontMap>& fonts, int background);

    void SetTitle(const wchar_t* title);

private:
    bool isLoaded_;
    // The layout of the file has a window for its own number of items. These come from it, without the items.
    PaneRect window_;
    float itemHeight_;
    nw4r::math::_VEC2 center_; // Of the items
    nw4r::math::_VEC2 titlePosition_;
    float titleWidth_;
    int columns_;
    int rows_;
    float columnSpace_;
    float rowSpace_;
    int row_; // Where left and right started, to come back to it after a shorter column. Negative for none.
};

// The functions that RunMenu calls
class MenuCallback {
public:
    BUI::CallbackList select_;
    BUI::CallbackList accept_;
    BUI::CallbackList cancel_;
};

// Plays the sounds of the menu
class CUIMenuSoundCallback : public MenuCallback {
public:
    enum Mode {
        MODE_ALL_SOUNDS = 0,
        MODE_NO_CANCEL_SOUND = 1,
    };

    explicit CUIMenuSoundCallback(int mode);

private:
    void OnAccept(BUI* menu);
    void OnSelect(BUI* menu);
    void OnCancel(BUI* menu);

    int mode_;
    bool isFirstSelect_; // The menu selects an option when it opens, without a sound
};

struct MenuOption {
    const wchar_t* title;
    int value; // Negative for an option that the player cannot select

    operator const wchar_t* const&() const { return title; } // To sort them
};

struct MenuParams {
    const wchar_t* title;
    const MenuOption* options;
    u32 optionCount;
    int columns;
    int rows;
    int selected; // The value of the first selected option. Negative for the first one that can be selected.
    const char* const* paths;
    const char* layoutName;
};

// Shows a menu until the player selects an option, and returns its value, or -1 when the player cancels it.
// Only a fiber can call this.
int RunMenu(const MenuParams& params, const MenuCallback& callbacks, IUIInput* input,
            std::tr1::shared_ptr<CUIManager> manager, std::tr1::shared_ptr<FontMap> fonts, bool background);

#endif
