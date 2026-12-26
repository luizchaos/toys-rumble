#ifndef GAME_SCRIPT_CPPUENGINE_H
#define GAME_SCRIPT_CPPUENGINE_H

#include "game/core/ICalcDraw.h"
#include "game/script/CPpuRegister.h"
#include "game/script/NPpuVM.h"
#include "game/world/MapIndex.h"
#include <memory>

class BWorld;
class BWorldObj;
class CPiiPersonalData;
class CEffect;
class CPpuEnv;
class PiiSpeciesData;

// Incomplete. Runs a script with the functions of the game.
class CPpuEngine : public NPpu::CEngine, public ICalc, public std::tr1::enable_shared_from_this<CPpuEngine> {
public:
    struct Message {
        int sender; // The object
        int id;
        NPpu::CValue argument;
    };

    CPpuEngine();

    // The mode is a value for the script
    bool Execute(const char* path, int mode, const std::tr1::shared_ptr<CPpuEnv>& environment);

    std::tr1::shared_ptr<CPiiPersonalData> PopToy();
    const PiiSpeciesData* PopSpeciesData();
    CEffect* PopEffect();
    u32 GetObjectType(int argument); // Leaves the argument in the stack
    void SetToy(std::tr1::shared_ptr<CPiiPersonalData> toy); // Keeps it alive
    BWorldObj* PopWorldObj();
    BWorld* GetWorld() const;
    NPpu::CEnvironment* GetEnvironment() const;
    CPpuRegister* GetRegister() { return &register_; }

    // The stage or map that the script describes
    void SetDescIndex(const MapIndex& index);
    MapIndex GetDescIndex() const { return descIndex_; }

    void FinishInit(); // The script starts to work with the other objects
    // The function of the script runs when a message with this ID arrives
    int AddCallback(int message, int function, int position);
    int RemoveCallback(int message, int function);
    int SendMessage(const Message& message);

private:
    u8 unk70[0x18];
    CPpuRegister register_;
    MapIndex descIndex_;
    u8 unk94[0x2C];

public:
    virtual ~CPpuEngine();
    virtual void Calc();
};

#endif
