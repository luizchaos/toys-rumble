#include "game/input/CControllerWiiRemote.h"

#include "game/input/CControllerClassic.h"
#include "game/input/CControllerComposition.h"
#include "game/input/Controllers.h"
#include "game/input/RumblePattern.h"
#include <algorithm>

CControllerWiiRemote::CControllerWiiRemote() : mUsesClassic(false) {}

IController::Type CControllerWiiRemote::GetType() const {
    return TYPE_WII_REMOTE;
}

static inline bool IsRead(const Pad::WiiRemote* remote) {
    return remote != NULL && remote->IsRead();
}

static inline bool IsUsable(const Pad::WiiRemote* remote) {
    return remote != NULL && remote->IsConnected();
}

static inline bool HasButtons(const Pad::WiiRemote* remote) {
    return IsRead(remote) && IsUsable(remote);
}

void CControllerWiiRemote::Update() {
    u32 extension;
    int err = Pad::ProbeWiiRemote(GetChannel(), &extension);
    bool found = false;
    if (err == WPAD_ERR_NONE || (err == WPAD_ERR_BUSY && IsConnected())) {
        found = true;
    }

    bool gone = IsGone(found);
    Pad::WiiRemote* remote = Pad::GetWiiRemote(GetChannel());

    if (!Controllers::AreExtensionsEnabled() && !gone && PAD_HAS_EXTENSION(remote, WPAD_DEV_CLASSIC)) {
        Connect(GetClassicHeld(remote));
        if (PAD_HAS_EXTENSION(remote, WPAD_DEV_CLASSIC)) {
            SetStick(*(nw4r::math::VEC2*)&remote->ex_status.cl.lstick);
        }
        if (GetStickLength() == 0.0f) {
            SetStickFromButtons();
        }
        mUsesClassic = true;
        return;
    }

    mUsesClassic = false;
    if (!gone) {
        u32 result = 0;

        if (HasButtons(remote)) {
            // The directions turn with the remote
            u32 held = remote->hold;
            if (held & WPAD_BUTTON_RIGHT) {
                result |= BUTTON_UP;
            }
            if (held & WPAD_BUTTON_LEFT) {
                result |= BUTTON_DOWN;
            }
            if (held & WPAD_BUTTON_UP) {
                result |= BUTTON_LEFT;
            }
            if (held & WPAD_BUTTON_DOWN) {
                result |= BUTTON_RIGHT;
            }
            if (held & WPAD_BUTTON_1) {
                result |= BUTTON_1;
            }
            if (held & WPAD_BUTTON_2) {
                result |= BUTTON_2;
            }
            if (held & WPAD_BUTTON_A) {
                result |= BUTTON_A;
            }
            if (held & WPAD_BUTTON_PLUS) {
                result |= BUTTON_PLUS;
            }
            if (held & WPAD_BUTTON_MINUS) {
                result |= BUTTON_MINUS;
            }
            if (held & WPAD_BUTTON_HOME) {
                result |= BUTTON_HOME;
            }
        } else {
            result = GetHeld();
        }

        Connect(result);
        SetStickFromButtons();
    } else {
        Disconnect();
    }
}

void CControllerWiiRemote::StartRumble(const RumblePattern& pattern) const {
    if (!mUsesClassic) {
        Pad::StartWiiRumble(GetChannel(), pattern.wiiSteps);
    }
}

void CControllerWiiRemote::StopRumble() const {
    Pad::StopWiiRumble(GetChannel());
}

const wchar_t* CControllerWiiRemote::GetButtonIcon(u32 button) const {
    if (mUsesClassic) {
        return GetClassicButtonIcon(button);
    }

    switch (button) {
        case BUTTON_UP:
        case BUTTON_RIGHT:
        case BUTTON_DOWN:
        case BUTTON_LEFT:
            return L"\xE041";
        case BUTTON_2:
            return L"\xE048";
        case BUTTON_1:
            return L"\xE047";
        case BUTTON_A:
            return L"\xE042";
        case BUTTON_PLUS:
            return L"\xE045";
        case BUTTON_HOME:
            return L"\xE044";
        case BUTTON_MINUS:
            return L"\xE046";
        default:
            return L"";
    }
}

namespace Controllers {

int GetProblem() {
    std::vector<IController*>::const_iterator it;
    int worst = PROBLEM_NONE;

    CControllerComposition* active = GetActive();
    for (it = active->GetControllers().begin(); it != active->GetControllers().end(); ++it) {
        IController* controller = *it;
        if (controller == NULL) {
            continue;
        }

        int problem = PROBLEM_NONE;
        if (controller->IsConnected()) {
            if (controller->GetType() == IController::TYPE_WII_REMOTE && !AreExtensionsEnabled()) {
                u32 extension;
                if (Pad::ProbeWiiRemote(controller->GetChannel(), &extension) == WPAD_ERR_NONE &&
                    extension != WPAD_DEV_CORE && extension != WPAD_DEV_CLASSIC) {
                    problem = PROBLEM_WRONG_EXTENSION;
                }
            }
        } else {
            IController::Type type = controller->GetType();
            switch (type) {
                case IController::TYPE_GAMECUBE:
                    problem = PROBLEM_NO_GAMECUBE;
                    break;
                case IController::TYPE_NUNCHUK:
                    if (Get(IController::TYPE_WII_REMOTE, controller->GetChannel())->IsConnected()) {
                        problem = PROBLEM_NO_NUNCHUK;
                    } else {
                        problem = PROBLEM_NO_WII_REMOTE;
                    }
                    break;
                case IController::TYPE_CLASSIC:
                    if (Get(IController::TYPE_WII_REMOTE, controller->GetChannel())->IsConnected()) {
                        problem = PROBLEM_NO_CLASSIC;
                    } else {
                        problem = PROBLEM_NO_WII_REMOTE;
                    }
                    break;
                case IController::TYPE_WII_REMOTE:
                    problem = PROBLEM_NO_WII_REMOTE;
                    break;
            }
        }

        worst = std::max(int(worst), int(problem));
    }

    return worst;
}

} // namespace Controllers
