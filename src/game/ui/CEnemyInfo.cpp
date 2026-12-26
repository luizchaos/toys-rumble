#include "game/ui/CEnemyInfo.h"

#include "game/core/MainLoop.h"
#include "game/io/l10n_files.h"
#include "game/session/IGameSession.h"
#include "game/text/Font.h"
#include "game/text/Message.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/toys/CPiiTex.h"
#include "game/toys/PiiSpeciesData.h"
#include "game/ui/IColorConst.h"

std::tr1::shared_ptr<IEnemyInfo> CEnemyInfo::Create(bool background) {
    std::tr1::shared_ptr<CEnemyInfo> info(new CEnemyInfo);
    CEnemyInfo* pointer = info.get();
    pointer->Load(background);
    return info;
}

void CEnemyInfo::Draw() {
    layout_.Draw();
}

void CEnemyInfo::CalcView() {
    if (picture_) {
        picture_->CalcView();
    }
}

void CEnemyInfo::CalcMtx() {
    if (picture_) {
        picture_->CalcMtx();
    }
}

void CEnemyInfo::Calc() {
    if (frames_ > gFramesPerPicture) {
        frames_ -= gFramesPerPicture;
    } else if (frames_ > 0) {
        Hide();
    }
    layout_.Calc();
    if (picture_) {
        picture_->Calc();
    }
}

inline void CEnemyInfo::Hide() {
    if (frames_ > 0) {
        frames_ = 0;
        isFlashing_ = false;
        layout_.PlayMotion("end");
        nw4r::lyt::Pane* first = panes_[PANE_FIRST_FLASH];
        if (first) {
            layout_.PlayMotion("end", panes_[PANE_FIRST_FLASH], 0.0f, 1.0f);
            layout_.EnqueueMotion("flash_end", first, 1000.0f, 1.0f);
        }
        nw4r::lyt::Pane* second = panes_[PANE_SECOND_FLASH];
        if (second) {
            layout_.PlayMotion("end", panes_[PANE_SECOND_FLASH], 0.0f, 1.0f);
            layout_.EnqueueMotion("flash_end", second, 1000.0f, 1.0f);
        }
    }
}

inline void CEnemyInfo::Show(const std::tr1::shared_ptr<CPiiPersonalData>& enemy, bool isFlashing, int frames) {
    const PiiSpeciesData* species = enemy->GetSpeciesData();
    int firstType = species->GetFirstType();
    int secondType = species->GetSecondType();
    bool wasHidden = frames_ == 0;
    bool stopsFlash = !isFlashing && isFlashing_;
    isFlashing_ = isFlashing;
    frames_ = frames;

    layout_.SetText("NAME", species->GetName());
    layout_.SetText("TYPE0", GetMessageOrEmpty(firstType + 0x40000));
    layout_.SetText("TYPE1", GetMessageOrEmpty(secondType + 0x40000));
    GetColorConst()->SetVertexColor(panes_[PANE_FIRST_COLOR], firstType + 11, 4);
    GetColorConst()->SetVertexColor(panes_[PANE_SECOND_COLOR], secondType + 11, 4);
    layout_.SetVisible(panes_[PANE_SECOND_TYPE], firstType != secondType);
    if (wasHidden) {
        layout_.PlayMotion("begin");
    }

    nw4r::lyt::Pane* first = panes_[PANE_FIRST_FLASH];
    nw4r::lyt::Pane* second = panes_[PANE_SECOND_FLASH];
    if (isFlashing) {
        if (firstType == secondType) {
            if (first) {
                layout_.PlayMotion("flash_begin", panes_[PANE_FIRST_FLASH], 0.0f, 1.0f);
                layout_.EnqueueMotion("flash_loop", first, 0.0f, 1.0f);
            }
            if (second) {
                layout_.PlayMotion("flash_end", second, 1000.0f, 1.0f);
            }
        } else {
            if (second) {
                layout_.PlayMotion("flash_begin", panes_[PANE_SECOND_FLASH], 0.0f, 1.0f);
                layout_.EnqueueMotion("flash_loop", second, 0.0f, 1.0f);
            }
            if (first) {
                layout_.PlayMotion("flash_end", first, 1000.0f, 1.0f);
            }
        }
    }
    if (stopsFlash) {
        if (panes_[PANE_FIRST_FLASH]) {
            layout_.PlayMotion("flash_end", panes_[PANE_FIRST_FLASH], 1000.0f, 1.0f);
        }
        if (panes_[PANE_SECOND_FLASH]) {
            layout_.PlayMotion("flash_end", panes_[PANE_SECOND_FLASH], 1000.0f, 1.0f);
        }
    }

    picture_.reset(new CPiiTex(enemy, 256, 256));
    layout_.SetTexture("PII", picture_->GetTexMap(), -1);
    int speciesNumber = species->GetSpecies();
    bool isCollected = IGameSession::GetInstance()->GetCollectionState(speciesNumber) == 3;
    if (wasHidden || isCollected != isCollected_) {
        isCollected_ = isCollected;
        const char* motion = isCollected ? "pii_already" : "pii_not_yet";
        layout_.PlayMotion("init", "PII", 0.0f, 1.0f);
        layout_.PlayMotionNext(motion, "PII", 0.0f, 1.0f);
    }
}

inline void CEnemyInfo::Load(bool background) {
    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    layout_.Load(gCommonLayoutPaths, "enemy_info", fonts, background);
    layout_.SetVisible(true);
    static const char* PANE_NAMES[] = {"COLOR0", "COLOR1", "TYPE0", "TYPE1", "FLASH1", "FLASH2"};
    for (int i = 0; i < PANE_COUNT; ++i) {
        panes_[i] = layout_.FindPane(PANE_NAMES[i]);
    }
    layout_.PlayMotion("init");
    frames_ = 0;
    isFlashing_ = false;
}
