#include <memory> // Before the others, for the order of the data

#include "game/ui/IMoneyLifeDisplay.h"

#include "game/io/l10n_files.h"
#include "game/session/IGameSession.h"
#include "game/text/Font.h"
#include "game/text/Format.h"
#include "game/ui/BUILayout.h"
#include "game/ui/CDisplayPhaseCtrl.h"
#include "game/ui/CUIManager.h"
#include "game/world/IGameStage.h"
#include "game/world/MapDesc.h"

namespace {

enum Parts {
    PARTS_NONE = 0,
    PARTS_MONEY = 1 << 0,
    PARTS_LIVES = 1 << 1,
    PARTS_ALL = PARTS_MONEY | PARTS_LIVES,
};

const int MAX_LIVES = 3;

inline Parts GetParts(const MapDesc* mapDesc) {
    if (mapDesc->index.stage == 7) {
        if (mapDesc->index.map == 1) {
            return PARTS_NONE;
        }
        return PARTS_LIVES;
    }
    if (mapDesc->index.stage == 0) {
        return PARTS_MONEY;
    }
    return PARTS_ALL;
}

class CMoneyLifeDisplay : public IMoneyLifeDisplay {
public:
    explicit CMoneyLifeDisplay(const MapDesc* mapDesc)
        : parts_(GetParts(mapDesc)), phase_(NULL), shownMoney_(-1), shownLives_(-1) {}

    virtual void Calc() {
        if (parts_ == PARTS_NONE) {
            return;
        }

        phase_.Calc();
        manager_->Calc();

        if (parts_ & PARTS_LIVES) {
            if (motion_ && motion_->state_ == CLayout::CMotionProgram::STATE_FINISHED) {
                motion_.reset();
            }

            // One life at a time
            int lives = GetGameStage()->GetLives();
            if (!motion_) {
                if (shownLives_ < lives) {
                    motion_ = lifeLayouts_[shownLives_]->GetLayout()->PlayMotion("begin");
                    lifeLayouts_[shownLives_]->GetLayout()->PlayMotionNext("normal");
                    ++shownLives_;
                } else if (lives < shownLives_) {
                    --shownLives_;
                    motion_ = lifeLayouts_[shownLives_]->GetLayout()->PlayMotion("end");
                }
            }
        }

        if (parts_ & PARTS_MONEY) {
            if (shownMoney_ != IGameSession::GetInstance()->GetMoney()) {
                rootLayout_->GetLayout()->SetText(
                    "MONEY", FormatString(L"%d", IGameSession::GetInstance()->GetMoney()).c_str());
                rootLayout_->GetLayout()->PlayMotion("get", "MONEY", 0.0f, 1.0f);
                shownMoney_ = IGameSession::GetInstance()->GetMoney();
            }
        }
    }

    virtual void Draw() {
        if (parts_ != PARTS_NONE && phase_.IsVisible()) {
            manager_->Draw();
        }
    }

    virtual void SetForced(bool isForced) {
        if (parts_ != PARTS_NONE) {
            phase_.SetForced(isForced);
        }
    }

    virtual void Show() {
        if (parts_ != PARTS_NONE) {
            phase_.Show();
        }
    }

    virtual void Hide() {
        if (parts_ != PARTS_NONE) {
            phase_.Hide();
        }
    }

    bool Load(bool background) {
        if (parts_ == PARTS_NONE) {
            return true;
        }

        std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
        const char* const* paths = gCommonLayoutPaths;
        manager_.reset(new CUIManager());
        rootLayout_.reset(new BUILayout());
        if (parts_ & PARTS_LIVES) {
            for (int i = 0; i < MAX_LIVES; ++i) {
                lifeLayouts_[i].reset(new BUILayout());
            }
        }

        const char* name;
        switch (parts_) {
            default:
                name = "money_root";
                break;
            case PARTS_LIVES:
                name = "life_root";
                break;
            case PARTS_ALL:
                name = "moneylife_root";
                break;
        }
        rootLayout_->Load(paths, name, fonts, background);
        manager_->AddChild(rootLayout_);

        if (parts_ & PARTS_LIVES) {
            for (int i = 0; i < MAX_LIVES; ++i) {
                lifeLayouts_[i].reset(new BUILayout());
                lifeLayouts_[i]->Load(paths, "life", fonts, background);
            }
        }
        manager_->AddChild(rootLayout_);
        if (parts_ & PARTS_LIVES) {
            for (int i = 0; i < MAX_LIVES; ++i) {
                rootLayout_->AttachChild(FormatString("LIFE%d", i).c_str(), lifeLayouts_[i]);
            }
        }

        phase_.SetTarget(rootLayout_->GetLayout(), static_cast<nw4r::lyt::Pane*>(NULL));
        shownLives_ = GetGameStage()->GetLives();
        shownMoney_ = IGameSession::GetInstance()->GetMoney();
        if (parts_ & PARTS_MONEY) {
            rootLayout_->GetLayout()->SetText("MONEY", FormatString(L"%d", shownMoney_).c_str());
        }
        if (parts_ & PARTS_LIVES) {
            for (int i = 0; i < MAX_LIVES; ++i) {
                // Starts at the end of the motion
                CLayout* layout = lifeLayouts_[i]->GetLayout();
                const char* motion = i < shownLives_ ? "normal" : "end";
                u16 frame = layout->GetMotionLength(motion);
                layout->PlayMotion(motion, sWholeLayout, frame, 1.0f);
                layout->StopMotions(sWholeLayout);
            }
        }
        return true;
    }

private:
    Parts parts_;
    CDisplayPhaseCtrl phase_;
    int shownMoney_;
    int shownLives_;
    CLayout::MotionPtr motion_;
    std::tr1::shared_ptr<CUIManager> manager_;
    std::tr1::shared_ptr<BUILayout> rootLayout_;
    std::tr1::shared_ptr<BUILayout> lifeLayouts_[MAX_LIVES];
};

} // namespace

std::tr1::shared_ptr<IMoneyLifeDisplay> IMoneyLifeDisplay::Create(MapDesc* __restrict mapDesc, bool background) {
    std::tr1::shared_ptr<CMoneyLifeDisplay> display(new CMoneyLifeDisplay(mapDesc));
    if (display->Load(background)) {
        return display;
    }
    return std::tr1::shared_ptr<IMoneyLifeDisplay>();
}
