#ifndef GAME_CORE_NRESETMGR_H
#define GAME_CORE_NRESETMGR_H

namespace NResetMgr {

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
