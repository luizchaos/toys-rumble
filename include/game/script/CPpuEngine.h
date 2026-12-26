#ifndef GAME_SCRIPT_CPPUENGINE_H
#define GAME_SCRIPT_CPPUENGINE_H

#include "game/core/ICalcDraw.h"
#include "game/script/NPpuVM.h"
#include <memory>

class BWorldObj;
class CPiiPersonalData;
class CPpuEnv;

// Incomplete. Runs a script with the functions of the game.
class CPpuEngine : public NPpu::CEngine, public ICalc, public std::tr1::enable_shared_from_this<CPpuEngine> {
public:
    CPpuEngine();

    // The mode is a value for the script
    bool Execute(const char* path, int mode, const std::tr1::shared_ptr<CPpuEnv>& environment);

    std::tr1::shared_ptr<CPiiPersonalData> PopToy();
    BWorldObj* PopWorldObj();

private:
    u8 unk70[0x50];

public:
    virtual ~CPpuEngine();
    virtual void Calc();
};

#endif
