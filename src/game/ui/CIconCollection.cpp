#include "game/ui/IIconCollection.h"

#include <memory>

#include "game/input/CControllerWiiRemote.h"
#include "game/input/Controllers.h"
#include "game/io/l10n_files.h"
#include "game/text/Font.h"
#include "game/ui/CLayout.h"

namespace {

// The button to accept and the one to cancel
const char* sButtonPanes[][2] = {
    {"BTN_GCPAD_A", "BTN_GCPAD_B"},
    {"BTN_WIIREMOTE_2", "BTN_WIIREMOTE_1"},
    {"BTN_CLASSIC_a", "BTN_CLASSIC_b"},
    {"BTN_NUNCHAKU_Z", "BTN_NUNCHAKU_C"},
    {"BTN_WIIREMOTE_2", "BTN_WIIREMOTE_1"},
};

const char* sControllerPanes[][4] = {
    {"CT_GCPAD1", "CT_GCPAD2", "CT_GCPAD3", "CT_GCPAD4"},
    {"CT_WIIREMOTE1", "CT_WIIREMOTE2", "CT_WIIREMOTE3", "CT_WIIREMOTE4"},
    {"CT_CLASSIC1", "CT_CLASSIC2", "CT_CLASSIC3", "CT_CLASSIC4"},
    {"CT_NUNCHAKU1", "CT_NUNCHAKU2", "CT_NUNCHAKU3", "CT_NUNCHAKU4"},
    {"CT_WIIREMOTE1", "CT_WIIREMOTE2", "CT_WIIREMOTE3", "CT_WIIREMOTE4"},
};

class CIconCollection : public IIconCollection {
public:
    virtual nw4r::lyt::TexMap GetControllerIcon(const IController* controller);
    virtual nw4r::lyt::TexMap GetControllerIcon(IController::Type type, int channel);
    virtual nw4r::lyt::TexMap GetButtonIcon(const IController* controller, u32 button);
    virtual nw4r::lyt::TexMap GetButtonIcon(IController::Type type, u32 button);

    void Load(bool background);

private:
    CLayout controllers_;
    CLayout buttons_;
};

inline nw4r::lyt::TexMap CIconCollection::GetControllerIcon(IController::Type type, int channel) {
    if (const char* name = sControllerPanes[type][channel]) {
        if (nw4r::lyt::Pane* pane = controllers_.FindPane(name)) {
            const nw4r::lyt::Material* material = pane->GetMaterial();
            return material->GetTexMapAry()[0];
        }
    }
    return nw4r::lyt::TexMap();
}

inline nw4r::lyt::TexMap CIconCollection::GetControllerIcon(const IController* controller) {
    IController::Type type = controller->GetType();
    if (!Controllers::AreExtensionsEnabled() && type == IController::TYPE_WII_REMOTE) {
        if (const CControllerWiiRemote* remote = dynamic_cast<const CControllerWiiRemote*>(controller)) {
            if (remote->UsesClassic()) {
                type = IController::TYPE_CLASSIC;
            }
        }
    }
    return GetControllerIcon(type, controller->GetChannel());
}

inline nw4r::lyt::TexMap CIconCollection::GetButtonIcon(IController::Type type, u32 button) {
    const char* name = sButtonPanes[type][button == BUTTON_2 ? 0 : 1];
    if (name != NULL) {
        if (nw4r::lyt::Pane* pane = buttons_.FindPane(name)) {
            const nw4r::lyt::Material* material = pane->GetMaterial();
            return material->GetTexMapAry()[0];
        }
    }
    return nw4r::lyt::TexMap();
}

inline nw4r::lyt::TexMap CIconCollection::GetButtonIcon(const IController* controller, u32 button) {
    IController::Type type = controller->GetType();
    if (!Controllers::AreExtensionsEnabled() && type == IController::TYPE_WII_REMOTE) {
        if (const CControllerWiiRemote* remote = dynamic_cast<const CControllerWiiRemote*>(controller)) {
            if (remote->UsesClassic()) {
                type = IController::TYPE_CLASSIC;
            }
        }
    }
    return GetButtonIcon(type, button);
}

inline void CIconCollection::Load(bool background) {
    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    controllers_.Load(gCommonLayoutPaths, "icons_ct", fonts, background);
    buttons_.Load(gCommonLayoutPaths, "icons_button", fonts, background);
}

std::tr1::shared_ptr<CIconCollection> spInstance;

} // namespace

void CreateIconCollection(bool background) {
    spInstance.reset(new CIconCollection);
    spInstance->Load(background);
}

IIconCollection* GetIconCollection() {
    return spInstance.get();
}

void FreeIconCollection() {
    spInstance.reset();
}
