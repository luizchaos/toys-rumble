#include "game/input/CControllerNunchaku.h"

#include "game/input/Controllers.h"
#include "game/input/Pad.h"

#define STICK_THRESHOLD 0.5f

IController::Type CControllerNunchaku::GetType() const {
    return TYPE_NUNCHUK;
}

void CControllerNunchaku::Update() {
    if (!Controllers::AreExtensionsEnabled()) {
        Disconnect();
        return;
    }

    u32 extension;
    int err = Pad::ProbeWiiRemote(GetChannel(), &extension);
    bool found = false;
    if ((err == WPAD_ERR_NONE && extension == WPAD_DEV_FREESTYLE) || (err == WPAD_ERR_BUSY && IsConnected())) {
        found = true;
    }

    bool gone = IsGone(found);
    Pad::WiiRemote* remote = Pad::GetWiiRemote(GetChannel());
    if (!gone) {
        u32 result = 0;

        if (PAD_HAS_EXTENSION(remote, WPAD_DEV_FREESTYLE)) {
            if (STICK_THRESHOLD < remote->ex_status.fs.stick.y) {
                result |= BUTTON_UP;
            }
            if (remote->ex_status.fs.stick.y < -STICK_THRESHOLD) {
                result |= BUTTON_DOWN;
            }
            if (remote->ex_status.fs.stick.x < -STICK_THRESHOLD) {
                result |= BUTTON_LEFT;
            }
            if (STICK_THRESHOLD < remote->ex_status.fs.stick.x) {
                result |= BUTTON_RIGHT;
            }

            u32 held = remote->hold;
            if (held & WPAD_BUTTON_C) {
                result |= BUTTON_1;
            }
            if (held & WPAD_BUTTON_Z) {
                result |= BUTTON_2;
            }
            if (held & WPAD_BUTTON_HOME) {
                result |= BUTTON_HOME;
            }
        }

        Connect(result);
        if (PAD_HAS_EXTENSION(remote, WPAD_DEV_FREESTYLE)) {
            SetStick(*(nw4r::math::VEC2*)&remote->ex_status.fs.stick);
        }
    } else {
        Disconnect();
    }
}

const wchar_t* CControllerNunchaku::GetButtonIcon(u32 button) const {
    switch (button) {
        case BUTTON_UP:
        case BUTTON_RIGHT:
        case BUTTON_DOWN:
        case BUTTON_LEFT:
            return L"\xE049";
        case BUTTON_2:
            return L"\xE04B";
        case BUTTON_1:
            return L"\xE04A";
        case BUTTON_A:
            return L"\xE04B+\xE04A";
        case BUTTON_PLUS:
            return L"";
        case BUTTON_HOME:
            return L"";
        case BUTTON_MINUS:
            return L"";
        default:
            return L"";
    }
}
