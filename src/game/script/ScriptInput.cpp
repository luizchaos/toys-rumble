// The functions that the scripts use to read the controllers
#include "game/input/Controllers.h"
#include "game/input/RumblePattern.h"
#include "game/io/CRemoteMemory.h"
#include "game/script/CPpuEngine.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/world/BWorld.h"
#include "game/world/CStageCamera.h"
#include "revolution/wpad.h"

namespace {

// The scripts use this number for the controller of the current menu
const int MENU_PLAYER = 4;

inline IController* GetMenuController() {
    return static_cast<IController*>(Controllers::GetMenuInput());
}

IController* GetConnectedController(int player) {
    if (player == MENU_PLAYER) {
        IController* controller = GetMenuController();
        if (controller && controller->IsConnected()) {
            return controller;
        }
    } else if (player >= 0) {
        IController* controller = IGameSession::GetInstance()->GetPlayer(player)->GetController();
        if (controller && controller->IsConnected()) {
            return controller;
        }
    }
    return NULL;
}

CStageCamera* GetStageCamera(BWorld* world) {
    BWorldCamera* camera = world->GetCamera(0);
    if (camera) {
        CStageCamera* stageCamera = DynamicCast<CStageCamera>(camera);
        if (stageCamera) {
            return stageCamera;
        }
    }
    return NULL;
}

} // namespace

int GetStickLength(NPpu::CEngine* engine) {
    IController* controller = GetConnectedController(engine->PopInt());
    engine->PushFloat(controller ? controller->GetStickLength() : 0.0f);
    return 0;
}

int GetStickWorldAngle(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    IController* controller = GetConnectedController(game->PopInt());
    CStageCamera* camera = GetStageCamera(game->GetWorld());
    if (camera) {
        game->PushFloat(camera->GetWorldAngle(controller));
    } else {
        game->PushFloat(0.0f);
    }
    return 0;
}

int GetPressedButtons(NPpu::CEngine* engine) {
    int player = engine->PopInt();
    u32 buttons = 0;
    if (player == MENU_PLAYER) {
        IController* controller = GetMenuController();
        if (controller && controller->IsConnected()) {
            buttons = controller->GetPressed();
        }
    } else if (player >= 0) {
        CPlayer* object = IGameSession::GetInstance()->GetPlayer(player);
        if (object->CollectsButtons()) {
            buttons = object->GetCollectedButtons() & (object->GetLastButtons() ^ object->GetCollectedButtons());
        } else {
            IController* controller = object->GetController();
            bool isConnected = controller && controller->IsConnected();
            buttons = isConnected ? controller->GetPressed() : 0;
        }
    }
    engine->PushInt(buttons);
    return 0;
}

int GetHeldButtons(NPpu::CEngine* engine) {
    int player = engine->PopInt();
    u32 buttons = 0;
    if (player == MENU_PLAYER) {
        IController* controller = GetMenuController();
        if (controller && controller->IsConnected()) {
            buttons = controller->GetHeld();
        }
    } else if (player >= 0) {
        CPlayer* object = IGameSession::GetInstance()->GetPlayer(player);
        if (object->CollectsButtons()) {
            buttons = object->GetCollectedButtons();
        } else {
            IController* controller = object->GetController();
            bool isConnected = controller && controller->IsConnected();
            buttons = isConnected ? controller->GetHeld() : 0;
        }
    }
    engine->PushInt(buttons);
    return 0;
}

int GetReleasedButtons(NPpu::CEngine* engine) {
    int player = engine->PopInt();
    u32 buttons = 0;
    if (player == MENU_PLAYER) {
        IController* controller = GetMenuController();
        if (controller && controller->IsConnected()) {
            buttons = controller->GetReleased();
        }
    } else if (player >= 0) {
        CPlayer* object = IGameSession::GetInstance()->GetPlayer(player);
        if (object->CollectsButtons()) {
            buttons = object->GetLastButtons() & (object->GetLastButtons() ^ object->GetCollectedButtons());
        } else {
            IController* controller = object->GetController();
            bool isConnected = controller && controller->IsConnected();
            buttons = isConnected ? controller->GetReleased() : 0;
        }
    }
    engine->PushInt(buttons);
    return 0;
}

int UsesNunchuk(NPpu::CEngine* engine) {
    int player = engine->PopInt();
    IController* controller = IGameSession::GetInstance()->GetPlayer(player)->GetController();
    bool usesNunchuk = false;
    if (controller && controller->GetType() == IController::TYPE_NUNCHUK) {
        usesNunchuk = true;
    }
    engine->PushInt(usesNunchuk);
    return 0;
}

// Directly from the controller, without what the player collects
int GetRawPressedButtons(NPpu::CEngine* engine) {
    IController* controller = GetConnectedController(engine->PopInt());
    engine->PushInt(controller ? controller->GetPressed() : 0);
    return 0;
}

int GetRawHeldButtons(NPpu::CEngine* engine) {
    IController* controller = GetConnectedController(engine->PopInt());
    engine->PushInt(controller ? controller->GetHeld() : 0);
    return 0;
}

int GetRawReleasedButtons(NPpu::CEngine* engine) {
    IController* controller = GetConnectedController(engine->PopInt());
    engine->PushInt(controller ? controller->GetReleased() : 0);
    return 0;
}

int GetRawRepeatedButtons(NPpu::CEngine* engine) {
    IController* controller = GetConnectedController(engine->PopInt());
    engine->PushInt(controller ? controller->GetRepeated() : 0);
    return 0;
}

int StartControllerRumble(NPpu::CEngine* engine) {
    int id = engine->PopInt();
    IController* controller = GetConnectedController(engine->PopInt());
    if (controller) {
        controller->StartRumble(gRumblePatterns[id]);
    }
    engine->PushNull();
    return 0;
}

int StopControllerRumble(NPpu::CEngine* engine) {
    IController* controller = GetConnectedController(engine->PopInt());
    if (controller) {
        controller->StopRumble();
    }
    engine->PushNull();
    return 0;
}

int IsControllerBatteryLow(NPpu::CEngine* engine) {
    int player = engine->PopInt();
    bool isLow = false;
    if (player == MENU_PLAYER) {
        for (int i = 0; i < 4; ++i) {
            IController* controller = IGameSession::GetInstance()->GetPlayer(i)->GetController();
            u32 device;
            WPADInfo info;
            if (controller &&
                (controller->GetType() == IController::TYPE_WII_REMOTE ||
                 controller->GetType() == IController::TYPE_CLASSIC ||
                 controller->GetType() == IController::TYPE_NUNCHUK) &&
                WPADProbe(controller->GetChannel(), &device) == WPAD_ERR_NONE &&
                device <= WPAD_DEV_CLASSIC && WPADGetInfo(controller->GetChannel(), &info) == WPAD_ERR_NONE &&
                info.battery <= 1) {
                isLow = true;
                break;
            }
        }
    } else {
        IController* controller = IGameSession::GetInstance()->GetPlayer(player)->GetController();
        u32 device;
        WPADInfo info;
        if (controller &&
            (controller->GetType() == IController::TYPE_WII_REMOTE ||
             controller->GetType() == IController::TYPE_CLASSIC ||
             controller->GetType() == IController::TYPE_NUNCHUK) &&
            WPADProbe(controller->GetChannel(), &device) == WPAD_ERR_NONE &&
            device <= WPAD_DEV_CLASSIC && WPADGetInfo(controller->GetChannel(), &info) == WPAD_ERR_NONE &&
            info.battery <= 1) {
            isLow = true;
        }
    }
    engine->PushInt(isLow);
    return 0;
}

int TakeRemoteMemoryError(NPpu::CEngine* engine) {
    int player = engine->PopInt();
    bool hasError = false;
    IController* controller = IGameSession::GetInstance()->GetPlayer(player)->GetController();
    // The memory is in the Wii Remote, also when it has an extension
    if (controller && (controller->GetType() == IController::TYPE_NUNCHUK ||
                       controller->GetType() == IController::TYPE_CLASSIC)) {
        controller = Controllers::Get(IController::TYPE_WII_REMOTE, controller->GetChannel());
        if (IGameSession::GetInstance()->IsControllerInUse(controller)) {
            controller = NULL;
        }
    }
    if (controller && controller->GetType() == IController::TYPE_WII_REMOTE) {
        hasError = IGameSession::GetInstance()->GetRemoteMemory(controller->GetChannel())->TakeFatalError();
    }
    engine->PushInt(hasError);
    return 0;
}

int GetScriptButtonIcon(NPpu::CEngine* engine) {
    u32 button = engine->PopInt();
    int player = engine->PopInt();
    IController* controller = GetConnectedController(player);
    engine->PushWString(controller ? controller->GetButtonIcon(button) : L"");
    return 0;
}
