#include "game/ui/CUIPlayerID.h"

#include "game/input/IController.h"
#include "game/io/CRemoteMemory.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/text/Format.h"
#include "game/text/Message.h"
#include "game/ui/IIconCollection.h"

namespace {

// As IUIInput gives them
const u32 BUTTON_CANCEL = 0x10;
const u32 BUTTON_OK = 0x20;

} // namespace

CUIPlayerID::CUIPlayerID() : mode_(MODE_NUMBER), player_(-1) {}

CUIPlayerID::~CUIPlayerID() {}

void CUIPlayerID::Setup(int player, int mode, const char* const* paths, const char* name,
                        const std::tr1::shared_ptr<FontMap>& fonts, bool background) {
    Load(paths, name, fonts, background);
    for (int i = 0; i < 4; ++i) {
        std::string paneName = FormatString("BK_P%d", i);
        GetLayout()->SetVisible(paneName.c_str(), i == player);
    }
    GetLayout()->SetText("PLAYER", GetMessageOrEmpty(0x10042 + player));
    GetLayout()->SetText("LOADING", GetMessageOrEmpty(0x60079));
    player_ = player;
    mode_ = mode;
}

void CUIPlayerID::Update() {
    if (player_ < 0) {
        return;
    }
    CPlayer* player = IGameSession::GetInstance()->GetPlayer(player_);
    IController* controller = player->GetController();
    if (!controller) {
        return;
    }

    CLayout* layout = GetLayout();
    layout->SetVisible("ENTRY", false);
    layout->SetVisible("PLAYER", false);
    layout->SetVisible("LOADING", false);
    layout->SetTexture("CT_ICON", GetIconCollection()->GetControllerIcon(controller), -1);
    if (controller->GetType() == IController::TYPE_WII_REMOTE &&
        IGameSession::GetInstance()->GetRemoteMemory(controller->GetChannel())->IsBusy()) {
        layout->SetVisible("LOADING", true);
    } else if (player->HasJoined()) {
        if (mode_ == MODE_NUMBER) {
            layout->SetVisible("PLAYER", true);
        } else if (mode_ == MODE_READY) {
            layout->SetTexture("ENTRY_BUTTON", GetIconCollection()->GetButtonIcon(controller, BUTTON_OK), -1);
            layout->SetText("ENTRY", GetMessageOrEmpty(0x60078));
            layout->SetVisible("ENTRY", true);
        } else {
            layout->SetTexture("ENTRY_BUTTON", GetIconCollection()->GetButtonIcon(controller, BUTTON_CANCEL), -1);
            layout->SetText("ENTRY", GetMessageOrEmpty(0x60077));
            layout->SetVisible("ENTRY", true);
        }
    } else {
        layout->SetTexture("ENTRY_BUTTON", GetIconCollection()->GetButtonIcon(controller, BUTTON_OK), -1);
        layout->SetText("ENTRY", GetMessageOrEmpty(0x60076));
        layout->SetVisible("ENTRY", true);
    }
}
