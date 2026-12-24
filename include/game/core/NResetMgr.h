#ifndef GAME_CORE_NRESETMGR_H
#define GAME_CORE_NRESETMGR_H

#include "types.h"
#include <functional>

// Leaves the game: a reset, the Wii Menu, or turning the console off. A request waits for the next Update that is not
// disabled. The RESET and POWER buttons make requests too.
namespace NResetMgr {

// The ways of leaving, as bits to skip a callback in some of them
#define RESET_SKIP_MANUAL 0x01
#define RESET_SKIP_RESTART 0x02
#define RESET_SKIP_DATA_MANAGER 0x04
#define RESET_SKIP_MENU 0x08
#define RESET_SKIP_SETTING 0x10
#define RESET_SKIP_SHUTDOWN 0x20

void Init();
void Update();

// Functions to call before leaving, from the newest to the oldest. Returns an ID.
int AddCallback(const std::tr1::function<void()>& callback, int skipBits);

// Only one request is kept: these return false when there is another one
bool RequestManual(const char* arg);
bool RequestRestart(u32 resetCode);
bool RequestDataManager();
bool RequestMenu();

bool IsRestartRequested();
bool IsShutdownRequested();
bool CancelRestart();

bool IsEnabled();
void ForceEnable();

// Delays the requests while the object exists
class CDisable {
public:
    CDisable();
    ~CDisable();

private:
    int mUnused;
};

} // namespace NResetMgr

#endif
