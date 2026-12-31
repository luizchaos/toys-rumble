#ifndef GAME_SCRIPT_CPPUENV_H
#define GAME_SCRIPT_CPPUENV_H

#include <memory>

#include "game/script/NPpuVM.h"

// Incomplete. The global variables of the scripts of a game.
class CPpuEnv : public NPpu::CEnvironment, public std::tr1::enable_shared_from_this<CPpuEnv> {
public:
    virtual ~CPpuEnv();
};

std::tr1::shared_ptr<CPpuEnv> CreateScriptEnvironment();

#endif
