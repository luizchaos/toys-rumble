#include "game/core/NResetMgr.h"

#include "revolution/os/OSReset.h"
#include "revolution/os/OSStateTM.h"
#include "revolution/pad.h"
#include "revolution/vi.h"
#include <algorithm>
#include <list>
#include <memory>

namespace NResetMgr {
namespace {

enum Request {
    REQUEST_NONE,
    REQUEST_MANUAL,
    REQUEST_RESTART,
    REQUEST_DATA_MANAGER,
    REQUEST_MENU,
    REQUEST_SETTING, // Nothing in this file makes this request
    REQUEST_SHUTDOWN,
};

struct IDCallback {
    int id;
    int skipBits;
    std::tr1::function<void()> function;
};

typedef std::list<IDCallback> CallbackList;

int sRequest;
union {
    const char* manualArg;
    u32 resetCode;
    u8 settingPage;
} sArgument;
int sDisableCount;
std::tr1::shared_ptr<CallbackList> spCallbacks;

void OnResetButton() {
    if (sRequest == REQUEST_NONE) {
        sRequest = REQUEST_RESTART;
        sArgument.resetCode = 0;
    }
}

void OnPowerButton() {
    if (sRequest == REQUEST_NONE) {
        sRequest = REQUEST_SHUTDOWN;
    }
}

inline void Call(const IDCallback& callback, int skipBit) {
    if (!(callback.skipBits & skipBit)) {
        callback.function();
    }
}

// The callbacks run once, and the screen stays black until the next program
inline void PrepareToLeave(int skipBit) {
    std::tr1::shared_ptr<CallbackList> callbacks = spCallbacks;
    spCallbacks.reset();
    for (CallbackList::iterator it = callbacks->end(); it != callbacks->begin(); --it) {
        CallbackList::const_iterator previous = it;
        --previous;
        Call(*previous, skipBit);
    }

    VISetBlack(TRUE);
    VIFlush();
    VIWaitForRetrace();
}

} // namespace

void Init() {
    sRequest = REQUEST_NONE;
    sDisableCount = 0;
    OSSetResetCallback(OnResetButton);
    OSSetPowerCallback(OnPowerButton);
}

void Update() {
    if (sDisableCount != 0) {
        return;
    }

    switch (sRequest) {
        case REQUEST_MANUAL:
            sRequest = REQUEST_NONE;
            PrepareToLeave(RESET_SKIP_MANUAL);
            OSLaunchManualViewer(sArgument.manualArg);
            break;
        case REQUEST_RESTART:
            sRequest = REQUEST_NONE;
            PrepareToLeave(RESET_SKIP_RESTART);
            PADRecalibrate(PAD_CHAN0_BIT | PAD_CHAN1_BIT | PAD_CHAN2_BIT | PAD_CHAN3_BIT);
            OSRestart(sArgument.resetCode);
            break;
        case REQUEST_DATA_MANAGER:
            PrepareToLeave(RESET_SKIP_DATA_MANAGER);
            OSReturnToDataManager();
            break;
        case REQUEST_MENU:
            PrepareToLeave(RESET_SKIP_MENU);
            OSReturnToMenu();
            break;
        case REQUEST_SETTING:
            PrepareToLeave(RESET_SKIP_SETTING);
            OSReturnToSetting(sArgument.settingPage);
            break;
        case REQUEST_SHUTDOWN:
            sRequest = REQUEST_NONE;
            PrepareToLeave(RESET_SKIP_SHUTDOWN);
            OSShutdownSystem();
            break;
    }
}

bool IsEnabled() {
    return sDisableCount == 0;
}

void ForceEnable() {
    sDisableCount = 0;
}

CDisable::CDisable() {
    sDisableCount++;
}

CDisable::~CDisable() {
    sDisableCount--;
    sDisableCount = std::max(0, sDisableCount);
}

bool RequestManual(const char* arg) {
    if (sRequest != REQUEST_NONE) {
        return false;
    }
    sArgument.manualArg = arg;
    sRequest = REQUEST_MANUAL;
    return true;
}

bool RequestRestart(u32 resetCode) {
    if (sRequest != REQUEST_NONE) {
        return false;
    }
    sArgument.resetCode = resetCode;
    sRequest = REQUEST_RESTART;
    return true;
}

bool RequestDataManager() {
    if (sRequest != REQUEST_NONE) {
        return false;
    }
    sRequest = REQUEST_DATA_MANAGER;
    return true;
}

bool RequestMenu() {
    if (sRequest != REQUEST_NONE) {
        return false;
    }
    sRequest = REQUEST_MENU;
    return true;
}

bool IsRestartRequested() {
    return sRequest == REQUEST_RESTART;
}

bool IsShutdownRequested() {
    return sRequest == REQUEST_SHUTDOWN;
}

bool CancelRestart() {
    if (sRequest == REQUEST_RESTART) {
        sRequest = REQUEST_NONE;
        return true;
    }
    return false;
}

int AddCallback(const std::tr1::function<void()>& function, int skipBits) {
    int id;
    if (!spCallbacks) {
        spCallbacks.reset(new CallbackList);
        id = 1;
    } else {
        id = spCallbacks->back().id + 1;
    }

    IDCallback callback;
    callback.id = id;
    callback.function = function;
    callback.skipBits = skipBits;
    spCallbacks->push_back(callback);
    return id;
}

} // namespace NResetMgr
