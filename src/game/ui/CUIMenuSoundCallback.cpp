#include <functional> // Before the others, for the order of the data

#include "game/audio/Sound.h"
#include "game/ui/CUIMenu.h"

namespace {

// Of the value of an item
enum {
    FLAG_DISABLED = 1 << 29,
    FLAG_SILENT = 1 << 30,
};

enum {
    SOUND_ACCEPT = 9,
    SOUND_SELECT = 84,
    SOUND_CANCEL = 90,
};

} // namespace

CUIMenuSoundCallback::CUIMenuSoundCallback(int mode) : mode_(mode), isFirstSelect_(true) {
    accept_.Add(std::tr1::bind(&CUIMenuSoundCallback::OnAccept, this, std::tr1::placeholders::_1));
    select_.Add(std::tr1::bind(&CUIMenuSoundCallback::OnSelect, this, std::tr1::placeholders::_1));
    cancel_.Add(std::tr1::bind(&CUIMenuSoundCallback::OnCancel, this, std::tr1::placeholders::_1));
}

void CUIMenuSoundCallback::OnAccept(BUI* ui) {
    CUIMenu* menu = dynamic_cast<CUIMenu*>(ui);
    if (menu != NULL) {
        std::tr1::shared_ptr<IUIListItem> selected = menu->GetSelectedItem();
        if (selected) {
            std::tr1::shared_ptr<CUIMenuItem> item = std::tr1::dynamic_pointer_cast<CUIMenuItem>(selected);
            if (item && !(item->GetValue() & FLAG_SILENT)) {
                if (item->GetValue() & FLAG_DISABLED) {
                    PlaySE(SOUND_CANCEL);
                } else {
                    PlaySE(SOUND_ACCEPT);
                }
            }
        }
    }
}

void CUIMenuSoundCallback::OnSelect(BUI*) {
    if (isFirstSelect_) {
        isFirstSelect_ = false;
    } else {
        PlaySE(SOUND_SELECT);
    }
}

void CUIMenuSoundCallback::OnCancel(BUI*) {
    if (mode_ != MODE_NO_CANCEL_SOUND) {
        PlaySE(SOUND_CANCEL);
    }
}

#include "game/ui/Callbacks.h" // After the constructor, for the order of the data
