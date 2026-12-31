#ifndef GAME_SESSION_IGAMESESSION_H
#define GAME_SESSION_IGAMESESSION_H

#include "game/core/ICalcDraw.h"
#include "game/world/MapIndex.h"
#include "types.h"
#include <memory>
#include <string>

class CBattleRoyalBox;
class COyaInfo;
class CPiiBox;
class CPiiCollectionBox;
class CPiiPersonalData;
class CPlayer;
class CPpuEnv;
class CRemoteMemory;
class CStatistic;
class CValueTable;
class IController;
class IDisconMsg;
class IGameStage;
class PiiPropData;
struct MapDesc;
struct StageDesc;
typedef CValueTable AttackData;

// What the program is doing, until it returns to the title
class ISession : public ICalcDraw, public std::tr1::enable_shared_from_this<ISession> {
public:
    virtual ~ISession() {}
    virtual void Run() = 0;
};

// A game that the player started or loaded
class IGameSession : public ISession {
public:
    virtual AttackData* GetAttackData() = 0;
    virtual PiiPropData* GetPropData() = 0;
    virtual CPiiCollectionBox* GetCollectionBox() = 0;
    virtual int GetCollectionState(u16 species) = 0;
    virtual CBattleRoyalBox* GetBattleRoyalBox() = 0;
    virtual CStatistic* GetStatistic() = 0;
    virtual std::wstring GetAttackName(int attack) = 0;
    virtual StageDesc* GetStageDesc(MapIndex index) = 0;
    virtual MapDesc* GetMapDesc(MapIndex index) = 0;
    virtual MapDesc* CreateMapDesc(MapIndex index) = 0;
    virtual int MoveToysToTeamBox() = 0;

    virtual int GetMoney() = 0;
    virtual void SetMoney(int money) = 0;
    virtual void AddMoney(int money) = 0;

    virtual IGameStage* GetGameStage() = 0;
    virtual bool AreAllBoxesFull() = 0;
    virtual CPiiBox* GetTeamBox() = 0;
    virtual CPlayer* GetPlayer(int player) = 0;
    virtual CRemoteMemory* GetRemoteMemory(int player) = 0;
    virtual COyaInfo* GetOwnerInfo() = 0;
    virtual std::tr1::shared_ptr<CPpuEnv> GetEnvironment() const = 0;
    virtual int AddToy(int player, std::tr1::shared_ptr<CPiiPersonalData> data) = 0;
    virtual bool CanAddToy(int player, std::tr1::shared_ptr<CPiiPersonalData> data) = 0;
    virtual bool CanReplaceToy(int player) = 0;
    virtual float GetPlaySeconds() = 0;

    virtual int GetMapChangeType() = 0;
    virtual void SetFade(int type, int frames) = 0;
    virtual int GetFadeFrames() = 0;
    virtual void RequestMapChange(MapIndex index, int type, int frames) = 0;
    virtual void RequestSceneChange(int type, int frames) = 0;

    // These only start to save the game. IsSaveOver tells when it is over.
    virtual void StartSave() = 0;
    virtual void StartSaveWithoutBackup() = 0;
    virtual void StartSaveCommit() = 0;
    virtual bool IsSaveOver() = 0;

    virtual IDisconMsg* GetDisconMsg() = 0;
    virtual bool IsControllerInUse(const IController* controller) = 0;

    static std::tr1::shared_ptr<IGameSession> Create(IDisconMsg* disconMsg);
    static IGameSession* GetInstance();
};

// The same object as GetInstance
IGameSession* GetGameSession();

#endif
