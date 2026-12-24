#ifndef GAME_INPUT_CONTROLLERS_H
#define GAME_INPUT_CONTROLLERS_H

#include "game/input/IController.h"

class CControllerComposition;

// All the controllers of the console, by type and channel
namespace Controllers {

enum Problem {
    PROBLEM_NONE,
    PROBLEM_NO_GAMECUBE,
    PROBLEM_NO_NUNCHUK,
    PROBLEM_NO_CLASSIC,
    PROBLEM_NO_WII_REMOTE,
    PROBLEM_WRONG_EXTENSION,
};

void Init();
void Update();
void Shutdown();

IController* Get(IController::Type type, int channel);

// The controllers that the current menu or player uses
CControllerComposition* GetActive();
IUIInput* GetMenuInput();

// The worst problem of the active controllers
int GetProblem();

// The game can take the extensions of the Wii Remote as controllers of their own
void EnableExtensions(bool enabled);
bool AreExtensionsEnabled();

} // namespace Controllers

#endif
