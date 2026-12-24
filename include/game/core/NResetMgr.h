#ifndef GAME_CORE_NRESETMGR_H
#define GAME_CORE_NRESETMGR_H

#include <functional>

namespace NResetMgr {

// Functions to call before the reset. Returns an ID.
int AddCallback(const std::tr1::function<void()>& callback, int priority);

// Delays the reset of the console while the object exists
class CDisable {
public:
    CDisable();
    ~CDisable();

private:
    int mUnused;
};

} // namespace NResetMgr

#endif
