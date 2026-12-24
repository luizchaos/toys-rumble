#include "game/input/Controllers.h"

#include "game/input/CControllerClassic.h"
#include "game/input/CControllerComposition.h"
#include "game/input/CControllerGCPad.h"
#include "game/input/CControllerNunchaku.h"
#include "game/input/CControllerWiiRemote.h"

#define CHANNEL_COUNT 4
#define TYPE_COUNT 4 // Without TYPE_COMPOSITION

static CControllerWiiRemote sWiiRemotes[CHANNEL_COUNT];
static CControllerNunchaku sNunchuks[CHANNEL_COUNT];
static CControllerClassic sClassics[CHANNEL_COUNT];
static CControllerGCPad sGameCubePads[CHANNEL_COUNT];
static CControllerComposition sActive;

// By IController::Type
static BController* sControllers[TYPE_COUNT][CHANNEL_COUNT] = {
    {&sGameCubePads[0], &sGameCubePads[1], &sGameCubePads[2], &sGameCubePads[3]},
    {&sWiiRemotes[0], &sWiiRemotes[1], &sWiiRemotes[2], &sWiiRemotes[3]},
    {&sClassics[0], &sClassics[1], &sClassics[2], &sClassics[3]},
    {&sNunchuks[0], &sNunchuks[1], &sNunchuks[2], &sNunchuks[3]},
};

static bool sExtensionsEnabled = true;

namespace Controllers {

void Init() {
    for (int type = 0; type < TYPE_COUNT; type++) {
        for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
            sControllers[type][channel]->SetChannel(channel);
        }
    }
}

void EnableExtensions(bool enabled) {
    sExtensionsEnabled = enabled;
}

bool AreExtensionsEnabled() {
    return sExtensionsEnabled;
}

void Update() {
    for (int type = 0; type < TYPE_COUNT; type++) {
        for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
            sControllers[type][channel]->Update();
        }
    }
    sActive.Update();
}

void Shutdown() {}

IController* Get(IController::Type type, int channel) {
    return sControllers[type][channel];
}

IUIInput* GetMenuInput() {
    return &sActive;
}

CControllerComposition* GetActive() {
    return &sActive;
}

} // namespace Controllers
