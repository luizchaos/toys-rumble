#ifndef GAME_UI_BUILAYOUT_H
#define GAME_UI_BUILAYOUT_H

#include "game/ui/BUI.h"
#include "game/ui/CLayout.h"

// A part of a screen with its own layout
class BUILayout : public BUI {
public:
    BUILayout();
    virtual ~BUILayout();

    virtual void Calc();
    virtual void Draw();

    // See CLayout::Load
    virtual void Load(const char* path, const char* name, const std::tr1::shared_ptr<FontMap>& fonts, int background);
    virtual void Load(const char* const* paths, const char* name, const std::tr1::shared_ptr<FontMap>& fonts,
                      int background);
    virtual void Load(const char* path, const char* name, const std::tr1::shared_ptr<FontMap>& fonts) {
        Load(path, name, fonts, false);
    }
    virtual void Load(const char* const* paths, const char* name, const std::tr1::shared_ptr<FontMap>& fonts) {
        Load(paths, name, fonts, false);
    }

    // The child appears in the place of a pane of this layout
    bool AttachChild(const char* paneName, std::tr1::shared_ptr<BUILayout> child);

    nw4r::lyt::TextBox* SetText(const char* paneName, const wchar_t* text) { return layout_.SetText(paneName, text); }
    CLayout* GetLayout() { return &layout_; }

private:
    CLayout layout_;
};

#endif
