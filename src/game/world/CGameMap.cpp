// First, for the order of the data
#include <stdexcept>

#include <algorithm>
#include <string>
#include <vector>

#include "game/world/IGameMap.h"

#include "game/io/CFileData.h"
#include "game/io/SaveData.h"
#include "game/script/CPpuEngine.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/text/Format.h"
#include "game/toys/CPii.h"

// The order of the functions depends on the order of these files
#include "game/world/CDividedGround.h"
#include "game/ui/IBattleRoyalDisplay.h"
#include "game/ui/IComboDisplay.h"
#include "game/ui/IDlgCollection.h"
#include "game/ui/IDlgInfo.h"
#include "game/ui/IDlgMsgWin.h"
#include "game/ui/IDlgPiiList.h"
#include "game/ui/IDlgPiiSelector.h"
#include "game/ui/CEnemyInfo.h"
#include "game/ui/ILayoutManager.h"
#include "game/ui/IMiniMap.h"
#include "game/ui/IMoneyLifeDisplay.h"
#include "game/ui/IMsgBalloon.h"
#include "game/ui/INoticeDisplay.h"
#include "game/ui/INumericInput.h"
#include "game/ui/IPauseMenu.h"
#include "game/graphics/IPostEffect.h"
#include "game/ui/ITutorialMsg.h"
#include "game/ui/IWorldObjStatDisplay.h"
#include "game/world/BWorld.h"
#include "game/world/CItem.h"
#include "game/world/CShadowCamera.h"
#include "game/world/IGameStage.h"
#include "game/world/MapDesc.h"
#include "game/world/StageDesc.h"
#include "nw4r/g3d.h"

namespace {

enum {
    AREA_LOBBY = 0,
    AREA_BATTLE_ROYAL = 7,
    MODE_NORMAL = 0,
    MODE_HARD = 1,
    MODE_EXTRA = 2,

    PLAYER_COUNT = 4,
};

class CGameMap : public IGameMap {
public:
    explicit CGameMap(const Param& param);
    virtual ~CGameMap();

    void Load();

    virtual void Calc();
    virtual void CalcMtx();
    virtual void CalcView();
    virtual void Draw();
    virtual void RunAction();
    virtual const MapDesc& GetMapDesc() const { return *param_.mapDesc; }
    virtual BWorld* GetWorld() const { return world_.get(); }
    virtual IWorldObjStatDisplay* GetWorldObjStatDisplay() { return statDisplay_.get(); }
    virtual IMiniMap* GetMiniMap() { return miniMap_.get(); }
    virtual IDlgPiiSelector* GetDlgPiiSelector() { return toySelector_.get(); }
    virtual IDlgPiiList* GetDlgPiiList() { return toyList_.get(); }
    virtual IDlgCollection* GetDlgCollection() { return collection_.get(); }
    virtual IDlgInfo* GetDlgInfo() { return info_.get(); }
    virtual IDlgMsgWin* GetDlgMsgWin() { return messageWindow_.get(); }
    virtual INoticeDisplay* GetNoticeDisplay() { return noticeDisplay_.get(); }
    virtual IMoneyLifeDisplay* GetMoneyLifeDisplay() { return moneyLifeDisplay_.get(); }
    virtual IBattleRoyalDisplay* GetBattleRoyalDisplay() { return battleRoyalDisplay_.get(); }
    virtual IComboDisplay* GetComboDisplay() { return comboDisplay_.get(); }
    virtual ILayoutManager* GetLayoutManager() { return layoutManager_.get(); }
    virtual IPauseMenu* GetPauseMenu() { return pauseMenu_.get(); }
    virtual ITutorialMsg* GetTutorialMsg() { return tutorialMessage_.get(); }
    virtual IMsgBalloon* GetMsgBalloon() { return balloon_.get(); }
    virtual IEnemyInfo* GetEnemyInfo() { return enemyInfo_.get(); }
    virtual INumericInput* GetNumericInput() { return numericInput_.get(); }
    virtual IPostEffect* GetPostEffect() { return postEffect_.get(); }

    virtual IDlg* GetOpenDialog() { return dialog_.lock().get(); }
    virtual bool AddDialog(std::tr1::shared_ptr<IDlg> dialog);
    virtual void RemoveDialog(const std::tr1::shared_ptr<IDlg>& dialog);

    virtual void SetPaused(bool isPaused) { isPaused_ = isPaused; }
    virtual bool IsPaused();
    virtual void StopForHit(int frames) { stopFrames_ = std::max(frames, stopFrames_); }
    virtual bool IsStoppedForHit() { return world_->TestFlags(BWorld::FLAG_STOPPED); }
    virtual void EnterEvent() { world_->Pause(); }
    virtual void ExitEvent() { world_->Resume(); }
    virtual bool IsInEvent() { return world_->TestFlags(BWorld::FLAG_PAUSED); }

    virtual void StartTimer(int frame, int step) {
        timerFrame_ = frame;
        timerStep_ = step;
    }
    virtual void AddTimer(int frames) {
        timerFrame_ += frames;
        if (frames > 0) {
            battleRoyalDisplay_->OnTimeAdded();
        }
    }
    virtual void StopTimer() { timerStep_ = 0; }
    virtual bool IsTimerWorking() { return timerStep_ != 0; }
    virtual int GetTimerFrame() { return timerFrame_; }

    virtual void HideModels();
    virtual void ShowModels();

private:
    void Unload() {}
    void LoadLights();

    Param param_;
    bool isPaused_;
    std::tr1::weak_ptr<IDlg> dialog_; // The one that is open
    int timerFrame_;
    int timerStep_; // Negative to count down
    int stopFrames_;
    bool areModelsHidden_;
    std::vector<u32> hiddenObjects_; // Their IDs
    std::tr1::shared_ptr<BWorld> world_;
    std::tr1::shared_ptr<IPostEffect> postEffect_;
    std::tr1::shared_ptr<IWorldObjStatDisplay> statDisplay_;
    std::tr1::shared_ptr<IMiniMap> miniMap_;
    std::tr1::shared_ptr<IDlgPiiSelector> toySelector_;
    std::tr1::shared_ptr<IDlgPiiList> toyList_;
    std::tr1::shared_ptr<IDlgCollection> collection_;
    std::tr1::shared_ptr<IDlgInfo> info_;
    std::tr1::shared_ptr<IMoneyLifeDisplay> moneyLifeDisplay_;
    std::tr1::shared_ptr<IBattleRoyalDisplay> battleRoyalDisplay_;
    std::tr1::shared_ptr<IComboDisplay> comboDisplay_;
    std::tr1::shared_ptr<INoticeDisplay> noticeDisplay_;
    std::tr1::shared_ptr<ILayoutManager> layoutManager_;
    std::tr1::shared_ptr<IDlgMsgWin> messageWindow_;
    std::tr1::shared_ptr<IPauseMenu> pauseMenu_;
    std::tr1::shared_ptr<ITutorialMsg> tutorialMessage_;
    std::tr1::shared_ptr<IMsgBalloon> balloon_;
    std::tr1::shared_ptr<IEnemyInfo> enemyInfo_;
    std::tr1::shared_ptr<INumericInput> numericInput_;
};

CGameMap::CGameMap(const Param& param)
    : param_(param), isPaused_(true), timerFrame_(0), timerStep_(0), stopFrames_(0), areModelsHidden_(false) {}

CGameMap::~CGameMap() {
    Unload();
}

void CGameMap::Calc() {
    CPpuEngine::SetDefaultEnvironment(param_.environment);
    MapIndex index = param_.mapDesc->index;
    CPpuEngine::SetDefaultDescIndex(index);
    world_->SetOutlineAlpha(255);
    world_->SetOutlineWidth(1);
    if (stopFrames_ > 0) {
        if (!world_->TestFlags(BWorld::FLAG_STOPPED)) {
            for (int i = 0; i < PLAYER_COUNT; i++) {
                IGameSession::GetInstance()->GetPlayer(i)->StartCollectingButtons();
            }
        }
        world_->SetFlags(BWorld::FLAG_STOPPED, true);
        stopFrames_--;
    } else {
        world_->SetFlags(BWorld::FLAG_STOPPED, false);
    }
    if (!IsPaused()) {
        timerFrame_ += timerStep_;
    }
    world_->Calc();
    if (!world_->TestFlags(BWorld::FLAG_STOPPED)) {
        for (int i = 0; i < PLAYER_COUNT; i++) {
            IGameSession::GetInstance()->GetPlayer(i)->StopCollectingButtons();
        }
    }
    postEffect_->Calc();
    statDisplay_->Calc();
    miniMap_->Calc();
    enemyInfo_->Calc();
    if (toyList_) {
        toyList_->Calc();
    }
    if (collection_) {
        collection_->Calc();
    }
    if (info_) {
        info_->Calc();
    }
    moneyLifeDisplay_->Calc();
    balloon_->Calc();
    battleRoyalDisplay_->Calc();
    comboDisplay_->Calc();
    noticeDisplay_->Calc();
    layoutManager_->Calc();
    messageWindow_->Calc();
    tutorialMessage_->Calc();
    toySelector_->Calc();
    numericInput_->Calc();
}

// The window to choose a toy pauses only the battle royals
bool CGameMap::IsPaused() {
    if (IsBattleRoyalMap(GetMapDesc().index)) {
        for (int i = 0; i < PLAYER_COUNT; i++) {
            if (toySelector_->IsShown(i)) {
                return true;
            }
        }
    }
    return isPaused_;
}

void CGameMap::CalcMtx() {
    world_->CalcMtx();
    postEffect_->CalcMtx();
    statDisplay_->CalcMtx();
    miniMap_->CalcMtx();
    enemyInfo_->CalcMtx();
    if (toyList_) {
        toyList_->CalcMtx();
    }
    if (collection_) {
        collection_->CalcMtx();
    }
    if (info_) {
        info_->CalcMtx();
    }
    moneyLifeDisplay_->CalcMtx();
    balloon_->CalcMtx();
    battleRoyalDisplay_->CalcMtx();
    comboDisplay_->CalcMtx();
    noticeDisplay_->CalcMtx();
    layoutManager_->CalcMtx();
    messageWindow_->CalcMtx();
    tutorialMessage_->CalcMtx();
    toySelector_->CalcMtx();
    numericInput_->CalcMtx();
    pauseMenu_->CalcMtx();
}

void CGameMap::CalcView() {
    world_->CalcView();
    postEffect_->CalcView();
    if (!areModelsHidden_) {
        statDisplay_->CalcView();
    }
    miniMap_->CalcView();
    enemyInfo_->CalcView();
    if (toyList_) {
        toyList_->CalcView();
    }
    if (collection_) {
        collection_->CalcView();
    }
    if (info_) {
        info_->CalcView();
    }
    moneyLifeDisplay_->CalcView();
    balloon_->CalcView();
    battleRoyalDisplay_->CalcView();
    comboDisplay_->CalcView();
    noticeDisplay_->CalcView();
    layoutManager_->CalcView();
    messageWindow_->CalcView();
    tutorialMessage_->CalcView();
    toySelector_->CalcView();
    numericInput_->CalcView();
    pauseMenu_->CalcView();
}

void CGameMap::Draw() {
    world_->Draw();
    postEffect_->Draw();
    if (!areModelsHidden_) {
        statDisplay_->Draw();
    }
    miniMap_->Draw();
    balloon_->Draw();
    enemyInfo_->Draw();
    if (toyList_) {
        toyList_->Draw();
    }
    if (collection_) {
        collection_->Draw();
    }
    if (info_) {
        info_->Draw();
    }
    moneyLifeDisplay_->Draw();
    battleRoyalDisplay_->Draw();
    comboDisplay_->Draw();
    noticeDisplay_->Draw();
    layoutManager_->Draw();
    messageWindow_->Draw();
    tutorialMessage_->Draw();
    toySelector_->Draw();
    numericInput_->Draw();
}

// The extra battle royal uses the grounds of the other ones
int GetGroundNumber(MapDesc* desc) {
    MapIndex index = desc->index;
    MapDesc* source = desc;
    MapIndex sourceIndex;
    if (index.mode == MODE_EXTRA && index.stage == AREA_BATTLE_ROYAL) {
        index.mode = !IsFirstBattleRoyalMap(index);
        index.area = static_cast<u8>(GetSaveSlot(-1)->data_.extraBattleRoyalRound);
        index.map = (index.map - 1) % 2 + 1;
        sourceIndex = index;
        source = IGameSession::GetInstance()->GetMapDesc(sourceIndex);
    }
    return source->params.Get(0).ToInt();
}

void CGameMap::Load() {
    if (GetSaveSlot(-1)) {
        MapIndex index = param_.mapDesc->index;
        int area = index.area;
        GetSaveSlot(-1)->data_.area = area;
        int mode = index.mode;
        GetSaveSlot(-1)->data_.mode = mode;
        switch (mode) {
        case MODE_NORMAL:
            GetSaveSlot(-1)->data_.normalArea = area;
            break;
        case MODE_HARD:
            GetSaveSlot(-1)->data_.extraArea = area;
            break;
        }
    }

    BWorld::Desc desc;
    desc.SetDrawType(1);
    desc.SetObjectCapacity(1024);
    desc.SetOutlineCapacity(desc.GetObjectCapacity());
    desc.SetModelCapacity(desc.GetObjectCapacity() + 128);
    desc.SetScnObjCapacity(desc.GetOutlineCapacity() + desc.GetModelCapacity() + 512);
    desc.SetEffectCapacity(desc.GetObjectCapacity());
    desc.SetCaptureEnable(true);
    desc.SetSoundListenerEnable(true);
    world_.reset(new BWorld(desc));

    std::tr1::shared_ptr<CShadowCamera> shadowCamera;
    shadowCamera.reset(new CShadowCamera(BWorldObj::TYPE_SHADOW_CAMERA));
    shadowCamera->Setup(512, 512, 1, false);
    world_->AddCamera(shadowCamera, 1);
    for (int i = 0; i < PLAYER_COUNT; i++) {
        IGameSession::GetInstance()->GetPlayer(i)->StopCollectingButtons();
    }
    LoadLights();

    postEffect_ = IPostEffect::Create(true, true);
    miniMap_ = IMiniMap::Create(param_.mapDesc, world_.get(), 0.0f, true);
    enemyInfo_ = CEnemyInfo::Create(true);
    messageWindow_ = IDlgMsgWin::Create(true, true);
    moneyLifeDisplay_ = IMoneyLifeDisplay::Create(param_.mapDesc, true);
    balloon_ = IMsgBalloon::Create(true);
    battleRoyalDisplay_ = IBattleRoyalDisplay::Create(true);
    comboDisplay_ = CreateComboDisplay(true);
    noticeDisplay_ = CreateNoticeDisplay(1);
    layoutManager_ = ILayoutManager::Create();
    statDisplay_ = IWorldObjStatDisplay::Create(world_.get());
    tutorialMessage_ = ITutorialMsg::Create(true);
    numericInput_ = INumericInput::Create(true);
    pauseMenu_ = IPauseMenu::Create(*param_.mapDesc, false, 1);
    if (param_.mapDesc->index.stage == AREA_LOBBY) {
        toyList_ = IDlgPiiList::Create(true);
        collection_ = IDlgCollection::Create(true);
        info_ = IDlgInfo::Create(true);
    }
    toySelector_ = IDlgPiiSelector::Create(true);

    std::tr1::shared_ptr<CDividedGround> ground(new CDividedGround(BWorldObj::TYPE_DIVIDED_GROUND));
    ground->Load(reinterpret_cast<const StageDesc*>(&param_.mapDesc->index), GetGroundNumber(param_.mapDesc), true);
    world_->AddGround(ground);
}

// The files of the map come before the ones of the area, and the lights with a longer name before the others
void CGameMap::LoadLights() {
    MapDesc* desc = param_.mapDesc;
    int ground = desc->params.Get(0).ToInt();
    std::string area = gStageAreas[desc->index.stage].name;
    std::string rank = gStageRanks[desc->index.area].name;
    std::string number = FormatString("%02d", ground);
    std::string names[3];
    if (desc->index.mode == MODE_EXTRA) {
        rank = "EX";
    }
    names[0] = "light_" + rank + number;
    names[1] = "light_" + rank;
    names[2] = "light_" + number;
    const std::tr1::shared_ptr<CFileData>& mapFile =
        LoadFile(("5:/stage/" + area + "/" + number + ".arc/stage.brres").c_str(), 0, true);
    std::tr1::shared_ptr<CFileData> areaFile;
    std::tr1::shared_ptr<CFileData> file = mapFile;
    for (int i = 0; i < 2; i++) {
        if (file && file->IsLoaded()) {
            for (int j = 0; j < 3; j++) {
                if (names[j].size() != 0) {
                    nw4r::g3d::ResFile resFile(file->GetData());
                    nw4r::g3d::ResAnmScn lights = resFile.GetResAnmScn(names[j].c_str());
                    if (lights.IsValid()) {
                        world_->LoadLights(file->GetPath().c_str(), names[j].c_str(), true);
                        world_->GetShadowCamera()->ChooseLight();
                        return;
                    }
                }
            }
        }
        areaFile = LoadResourceFile(("5:/stage/" + area + "/common.arc/stage.brres").c_str(), 0, true);
        file = areaFile;
    }
    world_->GetShadowCamera()->ChooseLight();
}

void CGameMap::RunAction() {
    CPpuEngine::SetDefaultEnvironment(param_.environment);
    MapIndex index = param_.mapDesc->index;
    CPpuEngine::SetDefaultDescIndex(index);
    CDividedGround* ground = DynamicCast<CDividedGround>(world_->GetGround());
    ground->LoadScript(1, std::tr1::shared_ptr<CPpuEnv>(), NULL);
}

// Only one dialog can be open. False when the current one cannot close.
bool CGameMap::AddDialog(std::tr1::shared_ptr<IDlg> dialog) {
    if (!dialog) {
        return false;
    }
    std::tr1::shared_ptr<IDlg> current = dialog_.lock();
    if (current.get() == dialog.get()) {
        return true;
    }
    if (current && !current->Close()) {
        return false;
    }
    current.reset();
    dialog_ = dialog;
    return true;
}

void CGameMap::RemoveDialog(const std::tr1::shared_ptr<IDlg>& dialog) {
    std::tr1::shared_ptr<IDlg> current = dialog_.lock();
    if (current && current.get() == dialog.get()) {
        dialog_.reset();
    }
}

void CGameMap::HideModels() {
    areModelsHidden_ = true;
    std::vector<BWorldObj*> objects =
        world_->GetObjects(BWorldObj::TYPE_TOY | BWorldObj::TYPE_ITEM | BWorldObj::TYPE_ATTACK);
    for (std::vector<BWorldObj*>::iterator it = objects.begin(); it != objects.end(); ++it) {
        if ((*it)->IsVisible()) {
            hiddenObjects_.push_back((*it)->GetID());
            (*it)->SetVisible(false);
        }
    }
}

void CGameMap::ShowModels() {
    for (std::vector<u32>::iterator it = hiddenObjects_.begin(); it != hiddenObjects_.end(); ++it) {
        BWorldObj* object = world_->GetObject(*it);
        if (object) {
            object->SetVisible(true);
        }
    }
    hiddenObjects_.clear();
    areModelsHidden_ = false;
}

} // namespace

std::tr1::shared_ptr<IGameMap> IGameMap::Create(const Param& param) {
    std::tr1::shared_ptr<CGameMap> map(new CGameMap(param));
    map->Load();
    return map;
}

IGameMap* GetGameMap() {
    IGameStage* stage = GetActiveGameStage();
    return stage != NULL ? stage->GetGameMap() : NULL;
}

IGameMap* GetActiveGameMap() {
    IGameStage* stage = GetActiveGameStage();
    return stage != NULL ? stage->GetGameMap() : NULL;
}
