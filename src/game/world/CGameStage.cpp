#include "game/world/IGameStage.h"

#include "game/audio/Sound.h"
#include "game/core/CFiber.h"
#include "game/core/Math.h"
#include "game/session/IGameSession.h"
#include "game/world/IGameMap.h"
#include "game/world/IGameResult.h"
#include "game/world/IGameEnding.h"
#include "game/ui/IMultiRanking.h"
#include "game/world/MapDesc.h"

namespace {

const int MAX_LIVES = 3;

class CGameStage : public IGameStage {
public:
    explicit CGameStage(const Param& param);
    virtual ~CGameStage();
    virtual void Run();
    virtual void Calc();
    virtual void CalcMtx();
    virtual void CalcView();
    virtual void Draw();
    virtual IGameMap* GetGameMap();
    virtual int GetLives();
    virtual void SetLives(int count);
    virtual void ChangeMap(MapIndex index);
    virtual void RequestState(int exitType);
    virtual void PlayBackgroundSound(int id);
    virtual void StopBackgroundSound();

private:
    enum State {
        STATE_RUNNING,
        STATE_CHANGING_MAP,
        STATE_LEAVING = 3,
        STATE_QUITTING,
        STATE_RESULT,
        STATE_RANKING,
        STATE_ENDING,
        STATE_SAME_MAP, // Ignored in the same map
    };

    void Release() {}
    int RunMap(); // Returns the state after the map

    Param param_;
    MapIndex mapIndex_;
    int lives_;
    std::tr1::shared_ptr<IGameMap> map_;
    int state_;
    nw4r::snd::SoundHandle backgroundSound_;
};

CGameStage::CGameStage(const Param& param)
    : param_(param), mapIndex_(param.mapIndex), lives_(MAX_LIVES), state_(STATE_RUNNING) {}

CGameStage::~CGameStage() {
    Release();
}

void CGameStage::Run() {
    for (;;) {
        int state = RunMap();
        switch (state) {
        case STATE_LEAVING:
        case STATE_QUITTING:
            StopBackgroundSound();
            return;
        case STATE_RESULT:
        case STATE_RANKING:
        case STATE_ENDING:
            StopBackgroundSound();
            map_ = IMultiRanking::Create(*IGameSession::GetInstance()->GetMapDesc(mapIndex_), true);
            map_->RunAction();
            map_.reset();
            switch (state) {
            case STATE_RANKING:
                return;
            case STATE_RESULT:
                map_ = IGameResult::Create(*IGameSession::GetInstance()->GetMapDesc(mapIndex_), true);
                map_->RunAction();
                map_.reset();
                return;
            case STATE_ENDING:
                map_ = IGameEnding::Create(*IGameSession::GetInstance()->GetMapDesc(mapIndex_), true);
                map_->RunAction();
                map_.reset();
                IGameSession::GetInstance()->RequestSceneChange(0, 4);
                return;
            }
        }
    }
}

int CGameStage::RunMap() {
    IGameMap::Param param;
    param.mapDesc = IGameSession::GetInstance()->GetMapDesc(mapIndex_);
    param.environment = param_.environment;
    map_ = IGameMap::Create(param);
    map_->RunAction();

    state_ = STATE_RUNNING;
    int state;
    for (;;) {
        state = state_;
        state_ = STATE_RUNNING;
        if (state == STATE_RUNNING || (state == STATE_SAME_MAP && param.mapDesc->index == mapIndex_)) {
            CFiber::Yield();
            continue;
        }
        break;
    }

    if ((state >= STATE_RESULT && state <= STATE_ENDING) || state == STATE_CHANGING_MAP || state == STATE_LEAVING) {
        IGameSession::GetInstance()->SetFade(1, -1);
        while (IGameSession::GetInstance()->GetFadeFrames() > 0) {
            CFiber::Yield();
        }
    }
    IGameSession::GetInstance()->SetFade(1, 0);
    map_.reset();
    return state;
}

IGameMap* CGameStage::GetGameMap() {
    return map_.get();
}

int CGameStage::GetLives() {
    return lives_;
}

void CGameStage::SetLives(int count) {
    lives_ = Clamp(count, 0, MAX_LIVES);
}

void CGameStage::ChangeMap(MapIndex index) {
    state_ = STATE_CHANGING_MAP;
    mapIndex_ = index;
}

void CGameStage::RequestState(int exitType) {
    switch (exitType) {
    default:
        state_ = STATE_LEAVING;
        break;
    case EXIT_RESULT:
        state_ = STATE_RESULT;
        break;
    case EXIT_RANKING:
        state_ = STATE_RANKING;
        break;
    case EXIT_ENDING:
        state_ = STATE_ENDING;
        break;
    case EXIT_QUIT:
        state_ = STATE_QUITTING;
        break;
    }
}

void CGameStage::PlayBackgroundSound(int id) {
    StopBackgroundSound();
    PlaySE(id, &backgroundSound_, NULL);
}

void CGameStage::StopBackgroundSound() {
    StopSE(&backgroundSound_, NULL, 0.0f);
}

void CGameStage::Calc() {
    if (map_) {
        map_->Calc();
    }
}

void CGameStage::CalcMtx() {
    if (map_) {
        map_->CalcMtx();
    }
}

void CGameStage::CalcView() {
    if (map_) {
        map_->CalcView();
    }
}

void CGameStage::Draw() {
    if (map_) {
        map_->Draw();
    }
}

} // namespace

std::tr1::shared_ptr<IGameStage> IGameStage::Create(const Param& param) {
    std::tr1::shared_ptr<CGameStage> stage(new CGameStage(param));
    return stage;
}

IGameStage* GetGameStage() {
    IGameSession* session = GetGameSession();
    return session ? session->GetGameStage() : NULL;
}

IGameStage* GetActiveGameStage() {
    IGameSession* session = GetGameSession();
    return session ? session->GetGameStage() : NULL;
}
