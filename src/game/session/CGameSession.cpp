#include <string>
#include <set>

class IController;
class SD_BattleRoyalData;
class SD_PiiCollectionData;
class SD_PiiPersonalData;
class SD_StatisticValue;
struct SavedNumber;
struct SavedToy;

// The compiler writes the functions of these templates in the reverse order of their first use
enum { FIRST_TEMPLATE = sizeof(std::set<IController*>) };

#include "game/world/StageDesc.h"
#include <vector>

enum {
    NEXT_TEMPLATES = sizeof(std::vector<SavedToy>) + sizeof(std::vector<SavedNumber>) +
                     sizeof(std::vector<SD_StatisticValue>) + sizeof(std::vector<SD_BattleRoyalData>) +
                     sizeof(std::vector<SD_PiiCollectionData>) + sizeof(std::vector<SD_PiiPersonalData>),
};

#include "game/session/IGameSession.h"
#include "game/toys/CPiiCollectionBox.h"
#include "game/toys/CPiiBox.h"
#include "game/world/IGameStage.h"
#include "game/io/ISaveManager.h"
#include "game/session/CBattleRoyalBox.h"
#include "game/io/CStatistic.h"
#include "game/session/CPlayer.h"
#include "game/io/CRemoteMemory.h"

#include <algorithm>
#include <list>
#include <memory>

#include "game/core/CFiber.h"
#include "game/core/Math.h"
#include "game/graphics/Draw2D.h"
#include "game/input/CControllerComposition.h"
#include "game/input/Controllers.h"
#include "game/input/IController.h"
#include "game/input/Pad.h"
#include "game/io/SaveData.h"
#include "game/script/CPpuEngine.h"
#include "game/script/CPpuEnv.h"
#include "game/session/AttackData.h"
#include "game/text/Message.h"
#include "game/toys/COyaInfo.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/toys/PiiPropData.h"
#include "game/toys/PiiSpeciesData.h"
#include "game/ui/IDisconMsg.h"
#include "game/world/MapDesc.h"
#include "game/world/MapIndex.h"
#include "nw4r/g3d.h"
#include "nw4r/ut.h"
#include "revolution/os.h"

typedef std::tr1::shared_ptr<CPiiPersonalData> ToyDataPtr;

namespace {

enum {
    PLAYER_COUNT = 4,
    MODE_COUNT = 3,
    AREA_COUNT = 5,
    STAGE_COUNT = 8,
    TEAM_CAPACITY = 1200,
    SLOT_IN_USE = -1,
    GAME_FLAG_STARTED = 3,
    STATISTIC_EARNED_MONEY = -98,
    DEFAULT_FADE_FRAMES = 15,
};

inline MapIndex MakeMapIndex(int mode, int area, int stage, int map) {
    MapIndex index = {0};
    index.mode = mode;
    index.area = area;
    index.stage = stage;
    index.map = map;
    return index;
}

// What the save data has about a game
struct SessionData {
    s64 time;
    u32 money;
    u32 ownerID;
    SavedToys toys;
    std::vector<SavedSpecies> species;
    SavedBattleRoyals battleRoyals;
    std::vector<SavedNumber> systemNumbers;
    std::vector<SavedNumber> numbers;
    std::vector<SavedNumber> usedMoves;
};

class CGameSession : public IGameSession {
public:
    explicit CGameSession(IDisconMsg* disconMsg);
    virtual ~CGameSession();

    virtual void Calc();
    virtual void CalcMtx();
    virtual void CalcView();
    virtual void Draw();
    virtual void Run();
    virtual AttackData* GetAttackData();
    virtual PiiPropData* GetPropData();
    virtual CPiiCollectionBox* GetCollectionBox();
    virtual int GetCollectionState(u16 species);
    virtual CBattleRoyalBox* GetBattleRoyalBox();
    virtual CStatistic* GetStatistic();
    virtual std::wstring GetAttackName(int attack);
    virtual StageDesc* GetStageDesc(MapIndex index);
    virtual MapDesc* GetMapDesc(MapIndex index);
    virtual MapDesc* CreateMapDesc(MapIndex index);
    virtual int MoveToysToTeamBox();
    virtual int GetMoney();
    virtual void SetMoney(int money);
    virtual void AddMoney(int money);
    virtual IGameStage* GetGameStage();
    virtual bool AreAllBoxesFull();
    virtual CPiiBox* GetTeamBox();
    virtual CPlayer* GetPlayer(int player);
    virtual CRemoteMemory* GetRemoteMemory(int player);
    virtual COyaInfo* GetOwnerInfo();
    virtual std::tr1::shared_ptr<CPpuEnv> GetEnvironment() const;
    virtual int AddToy(int player, ToyDataPtr data);
    virtual bool CanAddToy(int player, ToyDataPtr data);
    virtual bool CanReplaceToy(int player);
    virtual float GetPlaySeconds();
    virtual int GetMapChangeType();
    virtual void SetFade(int type, int frames);
    virtual int GetFadeFrames();
    virtual void RequestMapChange(MapIndex index, int type, int frames);
    virtual void RequestSceneChange(int type, int frames);
    virtual void StartSave();
    virtual void StartSaveWithoutBackup();
    virtual void StartSaveCommit();
    virtual bool IsSaveOver();
    virtual IDisconMsg* GetDisconMsg();
    virtual bool IsControllerInUse(const IController* controller);
    virtual void RecordTeamToys();

private:
    enum FadeType {
        FADE_NONE,
        FADE_BLACK,
        FADE_WHITE,
    };

    // What to do after the end of a stage
    enum NextStep {
        NEXT_STAGE = 0,
        NEXT_LEAVE = 1,
        NEXT_RELOAD = 3,
    };

    enum ChangeType {
        CHANGE_NORMAL = 0,
        CHANGE_1 = 1,     // Not known
        CHANGE_UNDO = 2,  // The players lose what they found in the stage
        CHANGE_LEAVE = 3,
    };

    void ClearInstance();
    void ClearStages();
    void Export(SessionData* data) const;
    void WriteSaveData();
    void ReadSaveData();
    void RunStage();
    void UpdateFade();
    const CPiiBox* GetTeam() const { return teamBox_.get(); }

    void SavePlayers() {
        for (int i = 0; i < PLAYER_COUNT; i++) {
            players_[i]->SaveState();
        }
    }
    void RestorePlayers() {
        for (int i = 0; i < PLAYER_COUNT; i++) {
            players_[i]->RestoreState();
            players_[i]->GetBox().FillHealth();
        }
    }

    s64 savedTime_;
    s64 startTime_;
    u32 money_;
    u32 moneyBackup_;
    COyaInfo ownerInfo_;
    std::tr1::shared_ptr<CPiiBox> teamBox_;
    std::tr1::shared_ptr<CPlayer> players_[PLAYER_COUNT];
    std::tr1::shared_ptr<CRemoteMemory> remoteMemories_[PLAYER_COUNT];
    std::tr1::shared_ptr<CPpuEnv> environment_;
    AttackData attackData_;
    PiiPropData propData_;
    std::tr1::shared_ptr<CPiiCollectionBox> collectionBox_;
    std::tr1::shared_ptr<CBattleRoyalBox> battleRoyalBox_;
    std::tr1::shared_ptr<CStatistic> statistic_;
    StageDesc stages_[MODE_COUNT][AREA_COUNT][STAGE_COUNT];
    MapIndex nextMap_;
    std::tr1::shared_ptr<IGameStage> gameStage_;
    int nextStep_;
    int changeType_;
    nw4r::ut::Color fadeColor_;
    nw4r::ut::Color fadeTarget_;
    int fadeFrames_;
    std::tr1::shared_ptr<ISaveManager> saveManager_;
    IDisconMsg* disconMsg_;
};

CGameSession* sInstance;

CGameSession::CGameSession(IDisconMsg* disconMsg)
    : savedTime_(0), startTime_(0), money_(0), moneyBackup_(0), nextMap_(MakeMapIndex(0, 1, 0, 1)),
      nextStep_(NEXT_STAGE), changeType_(CHANGE_NORMAL), fadeColor_(0, 0, 0, 255), fadeTarget_(0, 0, 0, 255),
      fadeFrames_(0), disconMsg_(disconMsg) {
    sInstance = this;
    for (int i = 0; i < PLAYER_COUNT; i++) {
        players_[i].reset(new CPlayer(i));
    }
    players_[0].get()->SetController(Controllers::Get(IController::TYPE_WII_REMOTE, 0));
    for (int i = 0; i < PLAYER_COUNT; i++) {
        remoteMemories_[i].reset(new CRemoteMemory(i, &ownerInfo_));
    }
    remoteMemories_[0]->Update();
    ClearStages();
    ReadSaveData();
}

void CGameSession::ClearInstance() {
    sInstance = NULL;
}

CGameSession::~CGameSession() {
    ClearInstance();
}

#pragma dont_inline on
void CGameSession::ClearStages() {
    for (int mode = 0; mode < MODE_COUNT; mode++) {
        for (int area = 0; area < AREA_COUNT; area++) {
            for (int stage = 0; stage < STAGE_COUNT; stage++) {
                MapIndex index = {0};
                index.mode = mode;
                index.area = area;
                index.stage = stage;
                GetStageDesc(index)->Init(index);
            }
        }
    }
}
#pragma dont_inline reset

void CGameSession::Export(SessionData* data) const {
    data->time = savedTime_ + (OSGetTime() - startTime_);
    data->money = money_;
    data->ownerID = ownerInfo_.GetID();
    teamBox_->Save(data->toys);
    collectionBox_->Save(data->species);
    battleRoyalBox_->Save(data->battleRoyals);
    statistic_->Export(data->systemNumbers, data->numbers, data->usedMoves);
}

void CGameSession::WriteSaveData() {
    SessionData data;
    Export(&data);
    GetSaveSlot(SLOT_IN_USE)->data_.time = data.time;
    GetSaveSlot(SLOT_IN_USE)->data_.ownerID = data.ownerID;
    GetSaveSlot(SLOT_IN_USE)->data_.money = data.money;
    GetSaveSlot(SLOT_IN_USE)->data_.playSeconds = OSTicksToSeconds(OSGetTime());

    std::vector<SD_PiiCollectionData> species;
    species.reserve(data.species.size());
    for (std::vector<SavedSpecies>::iterator it = data.species.begin(); it != data.species.end(); ++it) {
        SD_PiiCollectionData record;
        record.data_ = *it;
        species.push_back(record);
    }
    std::swap(GetSaveSlot(SLOT_IN_USE)->species_, species);

    // The menu of the saved games shows this toy
    ToyDataPtr leader;
    for (int i = 0; i < PLAYER_COUNT; i++) {
        if ((leader = players_[i].get()->GetToyData())) {
            break;
        }
        if ((leader = players_[i].get()->GetNextToyData())) {
            break;
        }
    }
    u64 leaderID = 0;
    int leaderSpecies = 0;
    if (leader) {
        leaderID = leader->GetTime();
        leaderSpecies = leader->GetSpeciesData()->GetSpecies();
    }
    GetSaveSlot(SLOT_IN_USE)->data_.leaderIDHigh = leaderID >> 32;
    GetSaveSlot(SLOT_IN_USE)->data_.leaderIDLow = leaderID;
    SlotData* slot = GetSaveSlot(SLOT_IN_USE);
    slot->data_.leaderSpecies = leaderSpecies;

    std::vector<SD_PiiPersonalData> toys;
    toys.reserve(data.toys.size());
    for (std::vector<SavedToy>::iterator it = data.toys.begin(); it != data.toys.end(); ++it) {
        SD_PiiPersonalData record;
        record.data_ = *it;
        toys.push_back(record);
    }
    std::swap(GetSaveSlot(SLOT_IN_USE)->toys_, toys);

    std::vector<SD_BattleRoyalData> battleRoyals;
    battleRoyals.reserve(data.battleRoyals.size());
    for (std::vector<SavedBattleRoyal>::iterator it = data.battleRoyals.begin(); it != data.battleRoyals.end();
         ++it) {
        SD_BattleRoyalData record;
        record.data_ = *it;
        battleRoyals.push_back(record);
    }
    std::swap(GetSaveSlot(SLOT_IN_USE)->battleRoyals_, battleRoyals);

    std::vector<SD_StatisticValue> systemNumbers;
    for (std::vector<SavedNumber>::iterator it = data.systemNumbers.begin(); it != data.systemNumbers.end(); ++it) {
        SD_StatisticValue record;
        record.data_ = *it;
        systemNumbers.push_back(record);
    }
    std::swap(GetSaveSlot(SLOT_IN_USE)->systemNumbers_, systemNumbers);

    std::vector<SD_StatisticValue> numbers;
    for (std::vector<SavedNumber>::iterator it = data.numbers.begin(); it != data.numbers.end(); ++it) {
        SD_StatisticValue record;
        record.data_ = *it;
        numbers.push_back(record);
    }
    std::swap(GetSaveSlot(SLOT_IN_USE)->numbers_, numbers);

    std::vector<SD_StatisticValue> usedMoves;
    for (std::vector<SavedNumber>::iterator it = data.usedMoves.begin(); it != data.usedMoves.end(); ++it) {
        SD_StatisticValue record;
        record.data_ = *it;
        usedMoves.push_back(record);
    }
    std::swap(GetSaveSlot(SLOT_IN_USE)->usedMoves_, usedMoves);
}

void CGameSession::ReadSaveData() {
    SessionData data;
    data.time = GetSaveSlot(SLOT_IN_USE)->data_.time;
    data.ownerID = GetSaveSlot(SLOT_IN_USE)->data_.ownerID;
    data.money = GetSaveSlot(SLOT_IN_USE)->data_.money;

    data.species.reserve(GetSaveSlot(SLOT_IN_USE)->species_.size());
    for (std::vector<SD_PiiCollectionData>::const_iterator it = GetSaveSlot(SLOT_IN_USE)->species_.begin();
         it != GetSaveSlot(SLOT_IN_USE)->species_.end(); ++it) {
        data.species.push_back(it->data_);
    }

    data.toys.reserve(GetSaveSlot(SLOT_IN_USE)->toys_.size());
    for (std::vector<SD_PiiPersonalData>::const_iterator it = GetSaveSlot(SLOT_IN_USE)->toys_.begin();
         it != GetSaveSlot(SLOT_IN_USE)->toys_.end(); ++it) {
        data.toys.push_back(it->data_);
    }

    data.battleRoyals.reserve(GetSaveSlot(SLOT_IN_USE)->battleRoyals_.size());
    for (std::vector<SD_BattleRoyalData>::const_iterator it = GetSaveSlot(SLOT_IN_USE)->battleRoyals_.begin();
         it != GetSaveSlot(SLOT_IN_USE)->battleRoyals_.end(); ++it) {
        data.battleRoyals.push_back(it->data_);
    }

    data.systemNumbers.reserve(GetSaveSlot(SLOT_IN_USE)->systemNumbers_.size());
    for (std::vector<SD_StatisticValue>::const_iterator it = GetSaveSlot(SLOT_IN_USE)->systemNumbers_.begin();
         it != GetSaveSlot(SLOT_IN_USE)->systemNumbers_.end(); ++it) {
        data.systemNumbers.push_back(it->data_);
    }

    data.numbers.reserve(GetSaveSlot(SLOT_IN_USE)->numbers_.size());
    for (std::vector<SD_StatisticValue>::const_iterator it = GetSaveSlot(SLOT_IN_USE)->numbers_.begin();
         it != GetSaveSlot(SLOT_IN_USE)->numbers_.end(); ++it) {
        data.numbers.push_back(it->data_);
    }

    data.usedMoves.reserve(GetSaveSlot(SLOT_IN_USE)->usedMoves_.size());
    for (std::vector<SD_StatisticValue>::const_iterator it = GetSaveSlot(SLOT_IN_USE)->usedMoves_.begin();
         it != GetSaveSlot(SLOT_IN_USE)->usedMoves_.end(); ++it) {
        data.usedMoves.push_back(it->data_);
    }

    savedTime_ = data.time;
    ownerInfo_.SetID(data.ownerID);
    SetMoney(data.money);
    startTime_ = OSGetTime();
    teamBox_ = CPiiBox::Load(data.toys, CPiiBox::TYPE_TEAM, TEAM_CAPACITY, &ownerInfo_);
    collectionBox_ = CPiiCollectionBox::Load(data.species);
    battleRoyalBox_ = CBattleRoyalBox::Load(data.battleRoyals);
    statistic_ = CStatistic::Create(data.systemNumbers, data.numbers, data.usedMoves);
    RecordTeamToys();
    if (GetSaveSlot(SLOT_IN_USE)->data_.rank == 0) {
        GetSaveSlot(SLOT_IN_USE)->data_.rank = 1;
    }
    if (IsGameFlagSet(GAME_FLAG_STARTED)) {
        if (GetSaveSlot(SLOT_IN_USE)->data_.area == 0) {
            GetSaveSlot(SLOT_IN_USE)->data_.area = 1;
        }
        reinterpret_cast<StageID&>(nextMap_) = reinterpret_cast<const StageID&>(
            MakeMapIndex(GetSaveSlot(SLOT_IN_USE)->data_.mode, GetSaveSlot(SLOT_IN_USE)->data_.area, 0, 1));
    }
    Pad::EnableGameCubeRumble(GetSavedOption() == 0);
}

void CGameSession::Run() {
    environment_.reset();
reload:
    {
        attackData_.Clear();
        propData_.Reset();
        ClearStages();
        environment_ = CreateScriptEnvironment();
        RunScript("StageDescData.pkc", 1, environment_);
        RunScript("WazaDescData.pkc", 1, environment_);
        RunScript("PiiPropData.pkc", 1, environment_);
        RunScript("WazaTableData.pkc", 1, environment_);
        RunScript("CGameSession.pkc", 1, environment_);
        RunScript("CStatistic.pkc", 1, environment_);
        teamBox_->RunInitScripts(true, environment_);
        environment_->CollectGarbage();
        {
            // The toy of the last time, or else the strongest one
            s64 leaderID = (static_cast<s64>(GetSaveSlot(SLOT_IN_USE)->data_.leaderIDHigh) << 32) |
                           GetSaveSlot(SLOT_IN_USE)->data_.leaderIDLow;
            ToyDataPtr leader;
            int bestPoints = 0;
            for (CPiiBox::ToyList::const_iterator it = GetTeam()->GetToys().begin();
                 it != GetTeam()->GetToys().end(); ++it) {
                if ((*it)->GetTime() == leaderID) {
                    leader = *it;
                    break;
                }
                if ((*it)->GetBattlePoints() > bestPoints) {
                    leader = *it;
                    bestPoints = (*it)->GetBattlePoints();
                }
            }
            players_[0]->SetNextToyData(ToyDataPtr(leader));
            players_[0]->Join();
        }
        while (true) {
            RunStage();
            environment_->CollectGarbage();
            switch (nextStep_) {
            case NEXT_LEAVE:
                goto end;
            case NEXT_RELOAD:
                goto reload;
            }
        }
    }
end:
    environment_.reset();
}

void CGameSession::RunStage() {
    teamBox_->ShowAbilities();
    SavePlayers();
    collectionBox_->KeepCopy();
    statistic_->Backup();
    moneyBackup_ = money_;
    players_[0]->ResetDefeatCount();
    players_[1]->ResetDefeatCount();
    players_[2]->ResetDefeatCount();
    players_[3]->ResetDefeatCount();
    ownerInfo_.RunInitScripts(true, environment_);
    IGameStage::Param param = {0};
    param.mapIndex = nextMap_;
    param.environment = environment_;
    gameStage_ = IGameStage::Create(param);
    gameStage_->Run();
    gameStage_.reset();
    switch (changeType_) {
    case CHANGE_NORMAL:
    case CHANGE_1:
        MoveToysToTeamBox();
        break;
    case CHANGE_UNDO:
        RestorePlayers();
        collectionBox_->RestoreCopy();
        statistic_->Restore();
        money_ = moneyBackup_;
        for (int i = 0; i < PLAYER_COUNT; i++) {
            remoteMemories_[i]->GetBox()->FillHealth();
        }
        teamBox_->FillHealth();
    case CHANGE_LEAVE:
        SetFade(FADE_BLACK, DEFAULT_FADE_FRAMES);
        while (GetFadeFrames() > 0) {
            CFiber::Yield();
        }
        SetFade(FADE_NONE, 0);
        StartSave();
        while (!IsSaveOver()) {
            CFiber::Yield();
        }
        SetFade(FADE_BLACK, 0);
        break;
    }
}

AttackData* CGameSession::GetAttackData() {
    return &attackData_;
}

PiiPropData* CGameSession::GetPropData() {
    return &propData_;
}

CPiiCollectionBox* CGameSession::GetCollectionBox() {
    return collectionBox_.get();
}

CBattleRoyalBox* CGameSession::GetBattleRoyalBox() {
    return battleRoyalBox_.get();
}

CStatistic* CGameSession::GetStatistic() {
    return statistic_.get();
}

int CGameSession::GetCollectionState(u16 species) {
    int state = collectionBox_->GetState(species);
    if (state == CPiiCollectionBox::STATE_OWNED) {
        return CPiiCollectionBox::STATE_OWNED;
    }
    // The players may have the toy, but not in the team yet
    for (int i = 0; i < PLAYER_COUNT; i++) {
        std::tr1::shared_ptr<CPlayer> player = players_[i];
        if (!player->HasJoined()) {
            continue;
        }
        const CPiiBox::ToyList& toys = player->GetBox().GetToys();
        for (CPiiBox::ToyList::const_iterator it = toys.begin(); it != toys.end(); ++it) {
            if (species == static_cast<u16>((*it)->GetSpeciesData()->GetSpecies())) {
                return CPiiCollectionBox::STATE_OWNED;
            }
        }
    }
    return state;
}

std::wstring CGameSession::GetAttackName(int attack) {
    if (attackData_.GetColumnCount() > 0 && attack < attackData_.GetRowCount()) {
        NPpu::CValue value;
        value = *attackData_.Get(attack, 0);
        return GetMessageOrEmpty(value.ToInt());
    }
    return std::wstring(L"");
}

StageDesc* CGameSession::GetStageDesc(MapIndex index) {
    return &stages_[index.mode][index.area][index.stage];
}

MapDesc* CGameSession::GetMapDesc(MapIndex index) {
    StageDesc* stage = GetStageDesc(index);
    if (index.map < stage->maps.size()) {
        return stage->maps[index.map].get();
    }
    return NULL;
}

MapDesc* CGameSession::CreateMapDesc(MapIndex index) {
    MapDesc* existing = GetMapDesc(index);
    if (existing != NULL) {
        return existing;
    }
    std::tr1::shared_ptr<MapDesc> desc(new MapDesc);
    desc->index = index;
    StageDesc* stage = GetStageDesc(index);
    int map = index.map;
    if (stage->maps.size() <= map) {
        stage->maps.resize(map + 1);
    }
    stage->maps[map] = desc;
    return desc.get();
}

int CGameSession::MoveToysToTeamBox() {
    int count = 0;
    for (int i = 0; i < PLAYER_COUNT; i++) {
        std::tr1::shared_ptr<CPlayer> player = players_[i];
        CPiiBox& box = player->GetBox();
        const CPiiBox::ToyList& toys = box.GetToys();
        for (CPiiBox::ToyList::const_iterator it = toys.begin(); it != toys.end(); ++it) {
            if (sInstance->GetTeamBox()->AddToy(*it)) {
                count++;
            }
        }
        box.Clear();
        player->GetBox().FillHealth();
    }
    for (int i = 0; i < PLAYER_COUNT; i++) {
        remoteMemories_[i]->GetBox()->FillHealth();
    }
    teamBox_->FillHealth();
    RecordTeamToys();
    return count;
}

void CGameSession::RecordTeamToys() {
    CPiiBox::ToyList& toys = teamBox_->GetToys();
    for (CPiiBox::ToyList::iterator it = toys.begin(); it != toys.end(); ++it) {
        int species = (*it)->GetSpeciesData()->GetSpecies();
        int form = (*it)->GetSpeciesData()->GetForm();
        collectionBox_->Record(species, form, CPiiCollectionBox::STATE_OWNED, (*it)->HasRareColor());
    }
}

int sMaxMoney = 9999999;

int CGameSession::GetMoney() {
    return money_;
}

void CGameSession::SetMoney(int money) {
    money_ = std::min(money, sMaxMoney);
}

void CGameSession::AddMoney(int money) {
    int limit = 0x7FFFFFFF;
    int current = CGameSession::GetMoney();
    int total;
    if (money > 0) {
        int sum = current + money;
        if (current < sum) {
            total = sum;
        } else {
            total = limit;
        }
    } else if (money < 0) {
        total = current + money;
        if (current > total) {
            total = std::max(current + money, limit);
        } else {
            total = 9999999;
        }
    } else {
        total = current;
    }
    SetMoney(total);
    if (money > 0) {
        statistic_->Add(STATISTIC_EARNED_MONEY, money);
    }
}

bool CGameSession::AreAllBoxesFull() {
    u32 count = teamBox_->GetCount();
    for (int i = 0; i < PLAYER_COUNT; i++) {
        CPlayer* player = GetPlayer(i);
        if (player->HasJoined()) {
            count += player->GetBox().GetCount();
        }
    }
    return count >= teamBox_->GetCapacity();
}

IGameStage* CGameSession::GetGameStage() {
    return gameStage_.get();
}

CPiiBox* CGameSession::GetTeamBox() {
    return teamBox_.get();
}

CPlayer* CGameSession::GetPlayer(int player) {
    return players_[player].get();
}

CRemoteMemory* CGameSession::GetRemoteMemory(int player) {
    return remoteMemories_[player].get();
}

COyaInfo* CGameSession::GetOwnerInfo() {
    return &ownerInfo_;
}

std::tr1::shared_ptr<CPpuEnv> CGameSession::GetEnvironment() const {
    return environment_;
}

int CGameSession::AddToy(int player, ToyDataPtr data) {
    int result = data->GetLook();
    if (data->GetHealth() > 0 && 0 <= player && player < PLAYER_COUNT) {
        if (data == GetPlayer(player)->GetToyData()) {
            result = 4;
        } else if (!CanAddToy(player, data)) {
            result = 5;
        }
    }
    return result;
}

// Not when a player already uses it
bool CGameSession::CanAddToy(int player, ToyDataPtr data) {
    if (data->GetHealth() <= 0) {
        return false;
    }
    for (int i = 0; i < PLAYER_COUNT; i++) {
        CPlayer* other = GetPlayer(i);
        if (other->HasJoined()) {
            if (other->GetToyData() == data) {
                return false;
            }
            if (i != player && other->GetNextToyData() == data) {
                return false;
            }
        }
    }
    return true;
}

bool CGameSession::CanReplaceToy(int playerIndex) {
    CPlayer* player = GetPlayer(playerIndex);
    if (!player->HasJoined()) {
        return false;
    }
    const CPiiBox::ToyList& toys = player->GetBox().GetToys();
    for (CPiiBox::ToyList::const_iterator it = toys.begin(); it != toys.end(); ++it) {
        if (CanAddToy(playerIndex, ToyDataPtr(*it))) {
            return true;
        }
    }
    IController* controller = player->GetController();
    if (controller != NULL && controller->IsConnected()) {
        CRemoteMemory* memory = remoteMemories_[controller->GetChannel()].get();
        if (memory->IsReady()) {
            const CPiiBox::ToyList& remoteToys = memory->GetBox()->GetToys();
            for (CPiiBox::ToyList::const_iterator it = remoteToys.begin(); it != remoteToys.end(); ++it) {
                if (CanAddToy(playerIndex, ToyDataPtr(*it))) {
                    return true;
                }
            }
        }
    }
    const CPiiBox::ToyList& teamToys = teamBox_->GetToys();
    for (CPiiBox::ToyList::const_iterator it = teamToys.begin(); it != teamToys.end(); ++it) {
        if (CanAddToy(playerIndex, ToyDataPtr(*it))) {
            return true;
        }
    }
    return false;
}

float CGameSession::GetPlaySeconds() {
    OSTime total = savedTime_ + (OSGetTime() - startTime_);
    return OSTicksToMicroseconds(total) / 1000000.0;
}

void CGameSession::SetFade(int type, int frames) {
    if (frames < 0) {
        fadeFrames_ = DEFAULT_FADE_FRAMES;
    } else {
        fadeFrames_ = frames;
    }
    switch (type) {
    default:
        fadeTarget_ = nw4r::ut::Color(0x00000000);
        break;
    case FADE_BLACK:
        fadeTarget_ = nw4r::ut::Color(0x000000FF);
        break;
    case FADE_WHITE:
        fadeTarget_ = nw4r::ut::Color(0xFFFFFFFF);
        break;
    }
    if (fadeFrames_ == 0) {
        fadeColor_ = fadeTarget_;
    } else if (fadeColor_.a == 0) {
        fadeColor_.r = fadeTarget_.r;
        fadeColor_.g = fadeTarget_.g;
        fadeColor_.b = fadeTarget_.b;
    }
}

int CGameSession::GetFadeFrames() {
    return fadeFrames_;
}

void CGameSession::UpdateFade() {
    if (fadeFrames_ <= 0) {
        return;
    }
    fadeFrames_--;
    if (fadeFrames_ == 0) {
        fadeColor_ = fadeTarget_;
        return;
    }
    float ratio = 1.0f / (fadeFrames_ + 1);
    float r = fadeColor_.r + ratio * (fadeTarget_.r - fadeColor_.r);
    float g = fadeColor_.g + ratio * (fadeTarget_.g - fadeColor_.g);
    float b = fadeColor_.b + ratio * (fadeTarget_.b - fadeColor_.b);
    float a = fadeColor_.a + ratio * (fadeTarget_.a - fadeColor_.a);
    fadeColor_.r = Min(Max(0.0f, r), 255.0f);
    fadeColor_.g = Min(Max(0.0f, g), 255.0f);
    fadeColor_.b = Min(Max(0.0f, b), 255.0f);
    fadeColor_.a = Min(Max(0.0f, a), 255.0f);
    if (static_cast<u32>(fadeColor_) == static_cast<u32>(fadeTarget_)) {
        fadeFrames_ = 0;
    }
}

void CGameSession::RequestMapChange(MapIndex index, int type, int frames) {
    MapIndex first = index;
    first.map = 1;
    nextMap_ = first;
    changeType_ = type;
    if (gameStage_) {
        gameStage_->RequestState(frames);
    }
    nextStep_ = NEXT_STAGE;
}

void CGameSession::RequestSceneChange(int type, int frames) {
    changeType_ = type;
    if (gameStage_) {
        gameStage_->RequestState(frames);
    }
    nextStep_ = NEXT_LEAVE;
}

void CGameSession::Calc() {
    for (int i = 0; i < PLAYER_COUNT; i++) {
        players_[i]->Calc();
    }
    if (gameStage_) {
        gameStage_->Calc();
    }
    UpdateFade();
    std::set<IController*> used;
    for (int i = 0; i < PLAYER_COUNT; i++) {
        CPlayer* player = players_[i].get();
        if (player->HasJoined() && player->GetController() != NULL) {
            used.insert(player->GetController());
        }
    }
    std::vector<IController*> controllers;
    controllers.reserve(used.size());
    controllers.assign(used.begin(), used.end());
    Controllers::GetActive()->SetControllers(controllers);
}

void CGameSession::CalcMtx() {
    if (gameStage_) {
        gameStage_->CalcMtx();
    }
}

void CGameSession::CalcView() {
    if (gameStage_) {
        gameStage_->CalcView();
    }
}

void CGameSession::Draw() {
    if (fadeColor_.a < 255 && gameStage_) {
        gameStage_->Draw();
    }
    if (fadeColor_.a != 0) {
        const GXRenderModeObj* mode = nw4r::g3d::G3DState::GetRenderModeObj();
        Draw2D::SetUpOverlayMaterial();
        Draw2D::SetUpScreenCoordinates();
        Draw2D::FillRectangle(0.0f, 0.0f, mode->fbWidth, mode->efbHeight, -0.1f, fadeColor_);
    }
}

void CGameSession::StartSave() {
    if (!saveManager_) {
        saveManager_ = ISaveManager::Create();
    }
    WriteSaveData();
    saveManager_->RequestSave();
}

void CGameSession::StartSaveWithoutBackup() {
    if (!saveManager_) {
        saveManager_ = ISaveManager::Create();
    }
    WriteSaveData();
    saveManager_->RequestSaveWithoutBackup();
}

void CGameSession::StartSaveCommit() {
    saveManager_->RequestCommit();
}

bool CGameSession::IsSaveOver() {
    if (!saveManager_) {
        return true;
    }
    return saveManager_->IsIdle();
}

IDisconMsg* CGameSession::GetDisconMsg() {
    return disconMsg_;
}

bool CGameSession::IsControllerInUse(const IController* controller) {
    for (int i = 0; i < PLAYER_COUNT; i++) {
        if (players_[i]->GetController() == controller) {
            return true;
        }
    }
    return false;
}

inline int CGameSession::GetMapChangeType() {
    return changeType_;
}

} // namespace

std::tr1::shared_ptr<IGameSession> IGameSession::Create(IDisconMsg* disconMsg) {
    std::tr1::shared_ptr<IGameSession> session(new CGameSession(disconMsg));
    return session;
}

IGameSession* IGameSession::GetInstance() {
    return sInstance;
}

IGameSession* GetGameSession() {
    return sInstance;
}
