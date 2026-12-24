#include "game/input/CControllerGCPad.h"

#include "game/input/RumblePattern.h"

IController::Type CControllerGCPad::GetType() const {
    return TYPE_GAMECUBE;
}

static inline bool IsUsable(const Pad::GameCube* pad) {
    return pad != NULL && pad->IsConnected();
}

void CControllerGCPad::Update() {
    Pad::GameCube* pad = Pad::GetGameCube(GetChannel());
    if (IsUsable(pad)) {
        u32 held = pad->held;
        u32 result = 0;

        if (held & (PAD_STICK_UP | PAD_BUTTON_UP)) {
            result |= BUTTON_UP;
        }
        if (held & (PAD_STICK_DOWN | PAD_BUTTON_DOWN)) {
            result |= BUTTON_DOWN;
        }
        if (held & (PAD_STICK_LEFT | PAD_BUTTON_LEFT)) {
            result |= BUTTON_LEFT;
        }
        if (held & (PAD_STICK_RIGHT | PAD_BUTTON_RIGHT)) {
            result |= BUTTON_RIGHT;
        }
        if (held & PAD_BUTTON_B) {
            result |= BUTTON_1;
        }
        if (held & PAD_BUTTON_A) {
            result |= BUTTON_2;
        }
        if (held & (PAD_BUTTON_X | PAD_BUTTON_Y)) {
            result |= BUTTON_A;
        }
        if (held & PAD_TRIGGER_Z) {
            result |= BUTTON_MINUS;
        }
        if (held & PAD_BUTTON_START) {
            result |= BUTTON_PLUS;
        }

        Connect(result);
        SetStick(*(nw4r::math::VEC2*)&pad->stick);
        if (GetStickLength() == 0.0f) {
            SetStickFromButtons();
        }
    } else {
        Disconnect();
    }
}

void CControllerGCPad::StartRumble(const RumblePattern& pattern) const {
    Pad::StartGameCubeRumble(GetChannel(), pattern.gameCubeSteps);
}

void CControllerGCPad::StopRumble() const {
    Pad::StopGameCubeRumble(GetChannel());
}

// The characters around the icon change the font and restore it
const wchar_t* CControllerGCPad::GetButtonIcon(u32 button) const {
    switch (button) {
        case BUTTON_UP:
        case BUTTON_RIGHT:
        case BUTTON_DOWN:
        case BUTTON_LEFT:
            return L"\x1\x2\xE108\x1\x1";
        case BUTTON_2:
            return L"\x1\x2\xE103\x1\x1";
        case BUTTON_1:
            return L"\x1\x2\xE104\x1\x1";
        case BUTTON_A:
            return L"\x1\x2\xE105\x1\x1";
        case BUTTON_PLUS:
            return L"\x1\x2\xE107\x1\x1";
        case BUTTON_HOME:
            return L"";
        case BUTTON_MINUS:
            return L"\x1\x2\xE10C\x1\x1";
        default:
            return L"";
    }
}
