#ifndef GAME_SCRIPT_SCRIPTARGUMENTS_H
#define GAME_SCRIPT_SCRIPTARGUMENTS_H

#include "game/script/NPpuVM.h"

// CEngine::PopString() as a function gives other instructions
inline const char* PopText(NPpu::CEngine* engine) {
    NPpu::CValue value;
    engine->Pop(value);
    return engine->ToString(value);
}

#endif
