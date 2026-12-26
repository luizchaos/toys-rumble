#ifndef GAME_UI_CMULTIRANKING_H
#define GAME_UI_CMULTIRANKING_H

#include "game/ui/IMultiRanking.h"

#include "game/toys/CPii.h"
#include "game/ui/BUILayout.h"
#include "game/ui/CUIManager.h"
#include "game/ui/CUIPlayerID.h"
#include "game/ui/IPauseMenu.h"
#include "game/world/BModelObj.h"
#include "game/world/BWorld.h"
#include "game/world/BWorldCamera.h"
#include "nw4r/snd.h"

// The toys go up in towers, by the number of enemies that each player defeated
class CMultiRanking : public IMultiRanking {
public:
    explicit CMultiRanking(const MapDesc& mapDesc);
    virtual void Calc();
    virtual void CalcMtx();
    virtual void CalcView();
    virtual void Draw();
    virtual void RunAction();
    virtual BWorld* GetWorld() const { return world_.get(); }
    virtual const MapDesc& GetMapDesc() const { return *mapDesc_; }
    virtual IPauseMenu* GetPauseMenu() { return pauseMenu_.get(); }

    bool Load(bool background);

private:
    enum {
        PLAYER_COUNT = 4,
        BLINK_FRAMES = 90,
    };

    void StartLayout();
    void StartTower(int player);
    void StartPlayer(int player);
    void StartPlayerLayout(int player);
    void SkipTowers();

    const MapDesc* mapDesc_;
    std::tr1::shared_ptr<BWorld> world_;
    std::tr1::shared_ptr<BWorldCamera> camera_;
    std::tr1::shared_ptr<CUIManager> ui_;
    std::tr1::shared_ptr<BUILayout> rootLayout_;
    std::tr1::shared_ptr<BUILayout> layout_;
    std::tr1::shared_ptr<IPauseMenu> pauseMenu_;
    std::tr1::shared_ptr<BModelObj> towers_[PLAYER_COUNT];
    std::tr1::shared_ptr<CPii> toys_[PLAYER_COUNT];
    std::tr1::shared_ptr<BUILayout> playerLayouts_[PLAYER_COUNT];
    std::tr1::shared_ptr<CUIPlayerID> playerIDs_[PLAYER_COUNT]; // Empty for who did not join
    int scores_[PLAYER_COUNT];
    CModel::MotionPtr motions_[PLAYER_COUNT];
    bool areReady_[PLAYER_COUNT];
    bool areFinished_[PLAYER_COUNT];
    nw4r::math::VEC3 offsets_[PLAYER_COUNT]; // From the top of the tower to the toy
    int highestScore_;
    int playerCount_;
    int blinkFrame_;
    nw4r::snd::SoundHandle sound_;
    int motionCount_;
    int finishedMotionCount_;
    bool hasLost_;
    bool isLoaded_;
};

#endif
