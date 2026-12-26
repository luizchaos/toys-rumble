#ifndef GAME_SCRIPT_CPPUENGINE_H
#define GAME_SCRIPT_CPPUENGINE_H

#include "game/core/ICalcDraw.h"
#include "game/script/CPpuRegister.h"
#include "game/script/NPpuVM.h"
#include "game/world/MapIndex.h"
#include "nw4r/math.h"
#include <memory>
#include <set>
#include <vector>

class BWorld;
class BWorldObj;
class CPiiPersonalData;
class CEffect;
class CFileData;
class CPpuEnv;
class PiiSpeciesData;

// Incomplete. Runs a script with the functions of the game.
// Runs a script until its end
void RunScript(const char* name, int mode, const std::tr1::shared_ptr<CPpuEnv>& environment);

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
    BWorldObj* GetOwner() const { return owner_; } // The object that runs the script
    BWorld* GetWorld() const;
    NPpu::CEnvironment* GetEnvironment() const;
    CPpuRegister* GetRegister() { return &register_; }

    // The stage or map that the script describes
    void SetDescIndex(const MapIndex& index);
    MapIndex GetDescIndex() const { return descIndex_; }

    // The environment has the functions and the variables that the script shares.
    bool Load(const char* name, int mode, const std::tr1::shared_ptr<CPpuEnv>& environment);
    bool Load(BWorldObj* owner, const char* name, int mode, const std::tr1::shared_ptr<CPpuEnv>& environment);

    std::tr1::shared_ptr<CFileData> LoadFile(const char* path, bool background);
    static std::tr1::shared_ptr<CFileData> LoadScriptFile(const char* name, int background);
    // The matrices of the nodes with this prefix, in the first frame of an animation
    bool LoadPlaces(const char* path, const char* animationName, const char* prefix, bool background);
    u32 GetPlaceCount() const { return places_.size(); }
    const nw4r::math::MTX34& GetPlace(u32 index) const { return places_[index]; }

    void FinishInit(); // The script starts to work with the other objects
    // The function of the script runs when a message with this ID arrives
    int AddCallback(int message, int function, int position);
    int RemoveCallback(int message, int function);
    int SendMessage(const Message& message);

private:
    u8 unk70[4];
    BWorldObj* owner_;
    u8 unk78[0x10];
    CPpuRegister register_;
    MapIndex descIndex_;
    std::set<std::tr1::shared_ptr<CFileData> > files_;
    std::vector<nw4r::math::MTX34> places_;
    std::tr1::shared_ptr<CPiiPersonalData> toy_;
    int lastToyID_;
    std::tr1::weak_ptr<CPiiPersonalData> lastToy_;

public:
    virtual ~CPpuEngine();
    virtual void Calc();
};

#endif
