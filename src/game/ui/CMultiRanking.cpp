#include "game/ui/CMultiRanking.h"

#include <algorithm>

#include "game/audio/Sound.h"
#include "game/core/CFiber.h"
#include "game/input/IController.h"
#include "game/io/SaveData.h"
#include "game/io/l10n_files.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/text/ArgumentFormatter.h"
#include "game/text/Font.h"
#include "game/text/Format.h"
#include "game/text/Message.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/toys/ToyMotions.h"
#include "game/world/MapDesc.h"

using nw4r::math::VEC3;

VEC3 GetNodePosition(std::tr1::shared_ptr<BModelObj> object, const char* nodeName) {
    if (object && object->GetModel()) {
        nw4r::g3d::ScnMdlSimple* model = object->GetModel()->GetSceneObject();
        if (model != NULL) {
            nw4r::math::MTX34 mtx;
            nw4r::g3d::ResNode node = model->GetResMdl().GetResNode(nodeName);
            model->GetScnMtxPos(&mtx, nw4r::g3d::ScnObj::MTX_WORLD, node.GetID());
            return VEC3(mtx.m[0][3], mtx.m[1][3], mtx.m[2][3]);
        }
    }
    return VEC3(0.0f, 0.0f, 0.0f);
}

inline CMultiRanking::CMultiRanking(const MapDesc& mapDesc)
    : mapDesc_(&mapDesc), ui_(new CUIManager), rootLayout_(new BUILayout), layout_(new BUILayout), highestScore_(0),
      playerCount_(0), motionCount_(0), finishedMotionCount_(0),
      hasLost_(IGameSession::GetInstance()->GetMapChangeType() == 1), isLoaded_(false) {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        scores_[i] = 0;
        areReady_[i] = false;
        areFinished_[i] = false;
        offsets_[i] = VEC3(0.0f, 0.0f, 0.0f);
    }
}

namespace {

// Also the names of their motions. The last one is the background.
const char* MODEL_NAMES[5] = {"ranking_p1", "ranking_p2", "ranking_p3", "ranking_p4", "ranking_back"};
const char* TOY_NODE_NAMES[4] = {"ROOT_p1", "ROOT_p2", "ROOT_p3", "ROOT_p4"};

} // namespace

inline void CMultiRanking::StartLayout() {
    layout_->GetLayout()->PlayMotion("begin");
}

inline void CMultiRanking::StartPlayerLayout(int player) {
    if (playerLayouts_[player]) {
        playerLayouts_[player]->GetLayout()->PlayMotion("begin");
    }
}

inline void CMultiRanking::StartTower(int player) {
    motions_[player] = towers_[player]->PlayMotion(MODEL_NAMES[player], 0.0f, 1.0f);
}

inline void CMultiRanking::StartPlayer(int player) {
    if (playerIDs_[player] && scores_[player] > 0) {
        StartTower(player);
        ++motionCount_;
    } else {
        areFinished_[player] = true;
    }
}

inline void CMultiRanking::SkipTowers() {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        if (motions_[i] && !areFinished_[i]) {
            towers_[i]->PlayMotion(MODEL_NAMES[i],
                                   float(scores_[i]) * float(motions_[i]->GetLength()) / float(highestScore_), 0.0f);
        }
    }
}

inline bool CMultiRanking::Load(bool background) {
    if (!IsGameFlagSet(2)) {
        return true;
    }
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        if (IGameSession::GetInstance()->GetPlayer(i)->HasJoined()) {
            ++playerCount_;
        }
    }

    const char* const* paths = gCommonLayoutPaths;
    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    layout_->Load(paths, "ranking", fonts, background);
    layout_->SetText("time_c_00", GetMessageOrEmpty(0x600F4));
    layout_->SetText("time_se_00", GetMessageOrEmpty(0x600F4));
    ui_->AddChild(layout_);
    rootLayout_->Load(paths, "dlgpiisel_root", fonts, background);
    ui_->AddChild(rootLayout_);
    pauseMenu_ = IPauseMenu::Create(*mapDesc_, true, 1);

    BWorld::Desc desc;
    desc.SetDrawType(0);
    desc.SetEffectCapacity(128);
    desc.SetObjectCapacity(256);
    desc.SetOutlineCapacity(128);
    desc.SetModelCapacity(128);
    desc.SetScnObjCapacity(512);
    desc.SetSoundListenerEnable(true);
    world_.reset(new BWorld(desc));
    camera_.reset(new BWorldCamera(2));
    world_->AddCamera(camera_);
    world_->SetCurrentCamera(camera_);
    camera_->LoadAnimations("5:/event/ranking.arc/event.brres", background);
    camera_->PlayMotion("ranking_camera", 0.0f, 1.0f);

    for (int i = 0; i < 5; ++i) {
        std::tr1::shared_ptr<CModel> model(new CModel);
        std::string path = FormatString("5:/event/ranking.arc/%s.brres", MODEL_NAMES[i]);
        const char* files[2] = {path.c_str(), NULL};
        CModel::LoadParams params = {files, false, 0, 0, NULL};
        if (model->Load(params, background)) {
            std::tr1::shared_ptr<BModelObj> object(new BModelObj(32));
            object->ChangeModel(model, BModelObj::MODEL_WITH_SHADOWS);
            object->SetVisible(true);
            world_->Add(object);
            if (i < PLAYER_COUNT) {
                towers_[i] = object;
            }
        }
    }

    highestScore_ = 0;
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        CPlayer* player = IGameSession::GetInstance()->GetPlayer(i);
        if (player->HasJoined()) {
            playerLayouts_[i].reset(new BUILayout);
            playerLayouts_[i]->Load(paths, "dlgpiisel_p_root", fonts, background);
            rootLayout_->AttachChild(FormatString("P%d", i).c_str(), playerLayouts_[i]);
            playerIDs_[i].reset(new CUIPlayerID);
            playerIDs_[i]->Setup(i, CUIPlayerID::MODE_READY, paths, "playerid", fonts, background);
            playerIDs_[i]->Update();
            playerIDs_[i]->SetVisible(true);
            playerLayouts_[i]->AttachChild("PLAYERID", playerIDs_[i]);

            std::tr1::shared_ptr<CPii> toy(new CPii(player->GetToyData(), 64));
            toy->Load(false);
            toy->SetVisible(true);
            world_->Add(toy);
            toys_[i] = toy;

            scores_[i] = player->GetDefeatCount();
            CLayout* layout = layout_->GetLayout();
            layout->SetText(FormatString("P%d_TEXT", i).c_str(),
                            NIntl::FormatMessage(GetMessageOrEmpty(0x600E2), std::min(scores_[i], 999)).c_str());
            layout->SetVisible(FormatString("P%d", i).c_str(), true);
            if (scores_[i] > highestScore_) {
                highestScore_ = scores_[i];
            }
        }
    }

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        CPlayer* player = IGameSession::GetInstance()->GetPlayer(i);
        if (player->HasJoined()) {
            bool isLying = player->GetToyData()->GetHealth() <= 0 || hasLost_;
            if (isLying) {
                toys_[i]->PlayToyMotion(TOY_MOTION_LIE, 0.0f, 1.0f);
                const VEC3 size = toys_[i]->GetSize();
                offsets_[i].x = -size.y;
            } else if (highestScore_ == scores_[i] && highestScore_ > 0) {
                toys_[i]->PlayToyMotion(TOY_MOTION_JOY, 0.0f, 1.0f);
                toys_[i]->PlayNextToyMotion(TOY_MOTION_JOY, -1.0f, 1.0f);
                toys_[i]->EnqueueToyMotion(TOY_MOTION_WAIT, -1.0f, 1.0f);
            } else {
                toys_[i]->PlayToyMotion(TOY_MOTION_WAIT, 0.0f, 1.0f);
            }
        }
    }
    blinkFrame_ = 0;
    isLoaded_ = true;
    return true;
}

std::tr1::shared_ptr<IMultiRanking> IMultiRanking::Create(const MapDesc& mapDesc, bool background) {
    std::tr1::shared_ptr<CMultiRanking> ranking(new CMultiRanking(mapDesc));
    if (ranking->Load(background)) {
        return ranking;
    }
    return std::tr1::shared_ptr<IMultiRanking>();
}

void CMultiRanking::RunAction() {
    if (!isLoaded_) {
        CFiber::YieldReady();
        return;
    }
    IGameSession::GetInstance()->SetFade(0, -1);
    CFiber::YieldReady();
    if (mapDesc_->index.stage != 7 || hasLost_) {
        ChangeBGM(626);
    }
    while (IGameSession::GetInstance()->GetFadeFrames() > 0) {
        CFiber::Yield();
    }

    StartLayout();
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        StartPlayer(i);
        StartPlayerLayout(i);
    }
    if (highestScore_ > 0) {
        PlaySE(818, &sound_, NULL);
    }
    CFiber::Yield();

    // The first button skips the towers. Then each player confirms.
    int readyCount = 0;
    bool areAllReady = false;
    while (!areAllReady) {
        for (int i = 0; i < PLAYER_COUNT; ++i) {
            if (playerIDs_[i]) {
                CPlayer* player = IGameSession::GetInstance()->GetPlayer(i);
                if (player->HasJoined()) {
                    IController* controller = player->GetController();
                    if (controller && controller->IsConnected() && (controller->GetPressed() & 0x30)) {
                        if (finishedMotionCount_ != motionCount_) {
                            SkipTowers();
                        } else {
                            if (!areReady_[i]) {
                                PlaySE(8);
                                playerIDs_[i]->SetMode(CUIPlayerID::MODE_NUMBER);
                                playerIDs_[i]->Update();
                                areReady_[i] = true;
                                if (++readyCount == playerCount_) {
                                    areAllReady = true;
                                }
                            }
                        }
                    }
                }
            }
        }
        CFiber::Yield();
    }

    IGameSession::GetInstance()->SetFade(1, -1);
    while (IGameSession::GetInstance()->GetFadeFrames() > 0) {
        CFiber::Yield();
    }
}

void CMultiRanking::Draw() {
    if (isLoaded_) {
        world_->Draw();
        ui_->Draw();
    }
}

void CMultiRanking::CalcView() {
    if (isLoaded_) {
        world_->CalcView();
        ui_->CalcView();
        pauseMenu_->CalcView();
    }
}

void CMultiRanking::CalcMtx() {
    if (isLoaded_) {
        world_->CalcMtx();
        for (int i = 0; i < PLAYER_COUNT; ++i) {
            if (toys_[i]) {
                toys_[i]->SetPosition(GetNodePosition(towers_[i], TOY_NODE_NAMES[i]) + offsets_[i]);
            }
        }
        ui_->CalcMtx();
        pauseMenu_->CalcMtx();
    }
}

void CMultiRanking::Calc() {
    if (isLoaded_) {
        world_->Calc();
        blinkFrame_ = (blinkFrame_ + 1) % BLINK_FRAMES;
        for (int i = 0; i < PLAYER_COUNT; ++i) {
            if (playerIDs_[i]) {
                if (!areReady_[i]) {
                    if (blinkFrame_ == 0) {
                        playerIDs_[i]->SetMode(CUIPlayerID::MODE_NUMBER);
                        playerIDs_[i]->Update();
                    } else if (blinkFrame_ == BLINK_FRAMES / 2) {
                        playerIDs_[i]->SetMode(CUIPlayerID::MODE_READY);
                        playerIDs_[i]->Update();
                    }
                }
                // The tower stops at the score of the player
                if (motions_[i] && !areFinished_[i]) {
                    if (!(motions_[i]->IsPlaying())) {
                        areFinished_[i] = true;
                    } else if (!motions_[i]->IsPaused()) {
                        if (highestScore_ * motions_[i]->GetCurrentFrame() >= scores_[i] * motions_[i]->GetLength()) {
                            motions_[i]->Pause();
                            areFinished_[i] = true;
                        }
                    }
                    if (areFinished_[i]) {
                        if (++finishedMotionCount_ == motionCount_) {
                            StopSE(&sound_, NULL, 0.0f);
                        }
                    }
                }
            }
        }
        ui_->Calc();
    }
}
