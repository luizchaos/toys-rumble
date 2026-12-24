#include "game/input/CControllerComposition.h"

#include "nw4r/math.h"

IController::Type CControllerComposition::GetType() const {
    return TYPE_COMPOSITION;
}

void CControllerComposition::Update() {
    const std::vector<IController*>& controllers = mControllers;
    nw4r::math::VEC2 total(0.0f, 0.0f);
    nw4r::math::VEC2 stick;
    std::vector<IController*>::const_iterator it = controllers.begin();
    u32 held = 0;
    bool connected = false;

    for (; it != controllers.end(); ++it) {
        IController* controller = *it;
        if (!controller->IsConnected()) {
            continue;
        }

        connected = true;
        held |= controller->GetHeld();
        if (0.0f < controller->GetStickLength()) {
            float sin;
            float cos;
            nw4r::math::SinCosDeg(&sin, &cos, controller->GetStickAngle());
            float length = controller->GetStickLength();
            total += nw4r::math::VEC2(cos, sin) * length;
        }
    }

    if (connected) {
        Connect(held);
        stick.x = total.x;
        stick.y = total.y;
        SetStick(stick);
    } else {
        Disconnect();
    }
}

void CControllerComposition::SetControllers(const std::vector<IController*>& controllers) {
    mControllers = controllers;
}

void CControllerComposition::StartRumble(const RumblePattern& pattern) const {
    const std::vector<IController*>& controllers = mControllers;
    std::vector<IController*>::const_iterator it = controllers.begin();
    for (; it != controllers.end(); ++it) {
        (*it)->StartRumble(pattern);
    }
}

void CControllerComposition::StopRumble() const {
    const std::vector<IController*>& controllers = mControllers;
    std::vector<IController*>::const_iterator it = controllers.begin();
    for (; it != controllers.end(); ++it) {
        (*it)->StopRumble();
    }
}

const wchar_t* CControllerComposition::GetButtonIcon(u32 button) const {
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
