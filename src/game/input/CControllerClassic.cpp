#include "game/input/CControllerClassic.h"

#include "game/input/Controllers.h"

#define STICK_THRESHOLD 0.5f

IController::Type CControllerClassic::GetType() const {
    return TYPE_CLASSIC;
}

void CControllerClassic::Update() {
    if (!Controllers::AreExtensionsEnabled()) {
        Disconnect();
        return;
    }

    u32 extension;
    int err = Pad::ProbeWiiRemote(GetChannel(), &extension);
    bool found = false;
    if ((err == WPAD_ERR_NONE && extension == WPAD_DEV_CLASSIC) || (err == WPAD_ERR_BUSY && IsConnected())) {
        found = true;
    }

    bool gone = IsGone(found);
    Pad::WiiRemote* remote = Pad::GetWiiRemote(GetChannel());
    if (!gone) {
        Connect(GetClassicHeld(remote));
        if (PAD_HAS_EXTENSION(remote, WPAD_DEV_CLASSIC)) {
            SetStick(*(nw4r::math::VEC2*)&remote->ex_status.cl.lstick);
        }
        if (GetStickLength() == 0.0f) {
            SetStickFromButtons();
        }
    } else {
        Disconnect();
    }
}

const wchar_t* CControllerClassic::GetButtonIcon(u32 button) const {
    switch (button) {
        case BUTTON_UP:
        case BUTTON_RIGHT:
        case BUTTON_DOWN:
        case BUTTON_LEFT:
            return L"\xE041";
        case BUTTON_2:
            return L"\xE04C";
        case BUTTON_1:
            return L"\xE04D";
        case BUTTON_A:
            return L"\xE04E";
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

const wchar_t* GetClassicButtonIcon(u32 button) {
    switch (button) {
        case BUTTON_UP:
        case BUTTON_RIGHT:
        case BUTTON_DOWN:
        case BUTTON_LEFT:
            return L"\xE041";
        case BUTTON_2:
            return L"\xE04C";
        case BUTTON_1:
            return L"\xE04D";
        case BUTTON_A:
            return L"\xE04E";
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

u32 GetClassicHeld(const Pad::WiiRemote* remote) {
    u32 held;
    u32 result = 0;

    if (PAD_HAS_EXTENSION(remote, WPAD_DEV_CLASSIC)) {
        held = remote->ex_status.cl.hold;

        if ((held & WPAD_CL_BUTTON_UP) || STICK_THRESHOLD < remote->ex_status.cl.lstick.y) {
            result |= BUTTON_UP;
        }
        if ((held & WPAD_CL_BUTTON_DOWN) || remote->ex_status.cl.lstick.y < -STICK_THRESHOLD) {
            result |= BUTTON_DOWN;
        }
        if ((held & WPAD_CL_BUTTON_LEFT) || remote->ex_status.cl.lstick.x < -STICK_THRESHOLD) {
            result |= BUTTON_LEFT;
        }
        if ((held & WPAD_CL_BUTTON_RIGHT) || STICK_THRESHOLD < remote->ex_status.cl.lstick.x) {
            result |= BUTTON_RIGHT;
        }
        if (held & WPAD_CL_BUTTON_B) {
            result |= BUTTON_1;
        }
        if (held & WPAD_CL_BUTTON_A) {
            result |= BUTTON_2;
        }
        if (held & (WPAD_CL_BUTTON_X | WPAD_CL_BUTTON_Y)) {
            result |= BUTTON_A;
        }
        if (held & WPAD_CL_BUTTON_PLUS) {
            result |= BUTTON_PLUS;
        }
        if (held & WPAD_CL_BUTTON_MINUS) {
            result |= BUTTON_MINUS;
        }
        if (held & WPAD_CL_BUTTON_HOME) {
            result |= BUTTON_HOME;
        }
    }

    return result;
}
