#include "game/ui/CHPBar.h"

#include "game/audio/Sound.h"
#include "game/core/MainLoop.h"
#include "game/core/Math.h"
#include "game/io/l10n_files.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/text/Font.h"
#include "game/text/Format.h"
#include "game/toys/CPii.h"
#include "game/toys/ToyMotions.h"

using nw4r::lyt::Pane;
using nw4r::lyt::Size;
using nw4r::math::MTX34;
using nw4r::math::MTX44;
using nw4r::math::VEC3;

#pragma pool_data off

namespace {

const u32 SE_LOW_HEALTH = 0x32C;
const int LATE_FRAMES = 60;

nw4r::snd::SoundHandle sLowHealthSound;
int sLowHealthCount; // How many bars need the sound

const char* sPlayerPaneNames[4] = {"P0_P", "P1_P", "P2_P", "P3_P"};

} // namespace

class CHPBar::CDamage {
public:
    CDamage(int kind, int value) : place_(1) {
        const char* name;
        if (value >= 0) {
            name = "hp_heal";
        } else if (kind == KIND_PLAYER) {
            name = "hp_player_damage";
        } else {
            name = "hp_enemy_damage";
        }
        layout_.Load(gCommonLayoutPaths, name, GetDefaultFonts(), false);

        if (value < 0) {
            value = -value;
        }
        layout_.SetText("TEXT", FormatString(L"%d", value).c_str());
        motion_ = layout_.PlayMotion("show", "TEXT", 0.0f, 1.0f);
        layout_.PlayMotionNext("move1");
    }

    // Leaves the place for a new number
    void Move() {
        place_++;
        layout_.EnqueueMotion(FormatString("move%d", place_).c_str());
    }

    bool IsPlaying() const {
        bool isPlaying = motion_;
        if (isPlaying) {
            isPlaying = !motion_->IsFinished();
        }
        return isPlaying;
    }

    int place_;
    CLayout layout_;
    CLayout::MotionPtr motion_;
    u32 unused_[6];
};

CHPBar::CHPBar(u32 type)
    : flags_(0), type_(type), kind_(KIND_NONE), player_(-1), animation_(ANIMATION_NONE), health_(1.0f),
      lateHealth_(1.0f), waitFrames_(0), barPane_(NULL), barWidth_(0.0f), yellowPane_(NULL), greenPane_(NULL),
      levelPane_(NULL), hasDamageSound_(false) {}

CHPBar::~CHPBar() {
    if (hasDamageSound_) {
        if (--sLowHealthCount == 0) {
            StopSE(&sLowHealthSound, NULL, 0.0f);
        }
    }
}

void CHPBar::Load(int player, CPiiPersonalData* toy, bool background) {
    health_ = lateHealth_ = toy->GetHealthRate();
    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();

    const char* name;
    if (player >= 0) {
        kind_ = KIND_PLAYER;
        player_ = player;
        name = "hp_player";
    } else if (toy->IsBoss()) {
        kind_ = KIND_BOSS;
        name = "hp_boss";
    } else {
        kind_ = KIND_ENEMY;
        name = "hp_enemy";
    }
    layout_.Load(gCommonLayoutPaths, name, fonts, background);

    barPane_ = layout_.FindPane("BAR");
    Pane* sizePane = layout_.FindPane("SIZE");
    if (sizePane) {
        barWidth_ = sizePane->GetSize().width;
    } else {
        barWidth_ = layout_.FindPane("RED")->GetSize().width;
    }
    yellowPane_ = layout_.FindPane("YELLOW");
    greenPane_ = layout_.FindPane("GREEN");
    levelPane_ = layout_.FindPane("LEVEL");
    if (kind_ == KIND_PLAYER) {
        for (int i = 0; i < 4; i++) {
            Pane* pane = layout_.FindPane(sPlayerPaneNames[i]);
            if (pane) {
                layout_.SetVisible(pane, player_ == i);
            }
        }
    }
    layout_.SetVisible(false);
}

void CHPBar::Update(BWorldObj* object) {
    flags_ |= FLAG_UPDATED;
    CPii* toy = DynamicCast<CPii>(object);
    std::tr1::shared_ptr<CPiiPersonalData> data;
    if (toy) {
        if (toy->BWorldObj::IsVisible()) {
            position_ = toy->GetCurrentPosition();
            flags_ |= FLAG_HAS_POSITION;
        }
        data = toy->GetData();
    }

    if (data) {
        health_ = data->GetHealthRate();
        int damage = data->GetDamage();
        int heal = data->GetHeal();
        if (damage < 0 || heal > 0) {
            for (std::list<std::tr1::shared_ptr<CDamage> >::iterator it = damages_.begin(); it != damages_.end();
                 ++it) {
                (*it)->Move();
            }

            std::tr1::shared_ptr<CDamage> number;
            bool showsGauge = true;
            if (damage < 0) {
                number.reset(new CDamage(kind_, damage));
                data->ClearDamage();
            } else if (heal > 0) {
                number.reset(new CDamage(kind_, heal));
                data->ClearHeal();
                if (toy && kind_ == KIND_PLAYER) {
                    CPlayer* player = IGameSession::GetInstance()->GetPlayer(player_);
                    if (player->HasJoined() && player->GetNextToyData()) {
                        showsGauge = false;
                    }
                }
            }
            damages_.push_back(number);
            waitFrames_ = LATE_FRAMES;
            if (showsGauge) {
                SetAnimation(ANIMATION_GAUGE);
            }
        }

        if (kind_ == KIND_PLAYER) {
            if (0.0f < health_ && health_ < 0.2f) {
                if (!hasDamageSound_) {
                    hasDamageSound_ = true;
                    StopSE(&sLowHealthSound, NULL, 0.0f);
                    PlaySE(SE_LOW_HEALTH, &sLowHealthSound, NULL);
                    sLowHealthCount++;
                }
            } else if (hasDamageSound_) {
                hasDamageSound_ = false;
                if (--sLowHealthCount == 0) {
                    StopSE(&sLowHealthSound, NULL, 0.0f);
                }
            }
        }

        bool isHidden = false;
        if (kind_ == KIND_BOSS && data->IsBossHealthHidden()) {
            isHidden = true;
        }
        if (isHidden) {
            flags_ |= FLAG_BOSS_HIDDEN;
        } else {
            flags_ &= ~FLAG_BOSS_HIDDEN;
        }
    }

    if (toy && kind_ == KIND_PLAYER) {
        if (!(flags_ & FLAG_ARRIVED)) {
            if (animation_ == ANIMATION_NONE) {
                if (toy->IsPlayingToyMotion(TOY_MOTION_ARRIVE)) {
                    SetAnimation(ANIMATION_PLAYER);
                } else {
                    SetAnimation(ANIMATION_PLAYER_OUT);
                    flags_ |= FLAG_ARRIVED;
                }
            } else if (!toy->IsPlayingToyMotion(TOY_MOTION_ARRIVE)) {
                SetAnimation(ANIMATION_PLAYER_OUT);
                flags_ |= FLAG_ARRIVED;
            }
        } else {
            CPlayer* player = IGameSession::GetInstance()->GetPlayer(player_);
            bool changesToy = player->HasJoined() && player->GetNextToyData();
            if (changesToy) {
                SetAnimation(ANIMATION_PLAYER);
            } else if (animation_ == ANIMATION_PLAYER) {
                SetAnimation(ANIMATION_PLAYER_OUT);
            } else if (animation_ == ANIMATION_PLAYER_OUT && health_ <= 0.2f) {
                SetAnimation(ANIMATION_GAUGE);
            }
        }
    }

    if (levelPane_) {
        layout_.SetVisible(levelPane_, false);
    }
}

void CHPBar::SetEnabled(bool isEnabled) {
    if (!isEnabled) {
        flags_ |= FLAG_DISABLED;
    } else {
        flags_ &= ~FLAG_DISABLED;
    }
}

void CHPBar::CalcView(const MTX34& view, const MTX44& projection) {
    if (!(flags_ & FLAG_UPDATED)) {
        flags_ |= FLAG_LEFT;
    }
    flags_ &= ~(FLAG_UPDATED | FLAG_VISIBLE | FLAG_CALCULATED);
    if (!(flags_ & FLAG_HAS_POSITION) && static_cast<u32>(kind_) <= KIND_ENEMY) {
        return;
    }

    VEC3 position = position_;
    PSMTXMultVec(view, position, position);
    nw4r::math::VEC3TransformCoord(&position, &projection, &position);
    if (!(flags_ & FLAG_ON_SCREEN) && static_cast<u32>(kind_) <= KIND_ENEMY) {
        if (!(-1.2f < position.x) || !(position.x < 1.2f) || !(-1.2f < position.y) || !(position.y < 1.2f)) {
            layout_.SetVisible(false);
            return;
        }
        flags_ |= FLAG_ON_SCREEN;
    }

    const nw4r::ut::Rect& rect = layout_.GetViewRect();
    float width = rect.right - rect.left;
    position.x = position.x * width / 2.0f;
    float height = rect.bottom - rect.top;
    position.y = -position.y * height / 2.0f;
    position.z = 0.0f;
    if (static_cast<u32>(kind_) <= KIND_ENEMY) {
        layout_.GetLayout()->GetRootPane()->SetTranslate(position);
    }
    layout_.SetVisible(true);

    if (kind_ == KIND_ENEMY && 1.0f == health_) {
        layout_.SetVisible(barPane_, false);
    } else if (flags_ & (FLAG_DISABLED | FLAG_BOSS_HIDDEN)) {
        layout_.SetVisible(barPane_, false);
    } else {
        layout_.SetVisible(barPane_, true);
        if (health_ < lateHealth_) {
            float speed;
            if (waitFrames_ > 0) {
                speed = (lateHealth_ - health_) / waitFrames_;
                speed *= gFramesPerPicture;
                waitFrames_ -= gFramesPerPicture;
            } else {
                speed = 0.0f;
            }
            speed = Max(0.004f * gFramesPerPicture, speed);
            lateHealth_ = Min(Max(health_, lateHealth_ - speed), 1.0f);
        } else {
            lateHealth_ = health_;
        }
        if (animation_ == ANIMATION_GAUGE && lateHealth_ == health_) {
            if (!(kind_ == KIND_PLAYER && health_ <= 0.2f)) {
                SetAnimation(ANIMATION_NONE);
            }
        }

        Size size(barWidth_ * lateHealth_, yellowPane_->GetSize().height);
        yellowPane_->SetSize(size);
        size.height = greenPane_->GetSize().height;
        size.width = barWidth_ * health_;
        greenPane_->SetSize(size);
        if (health_ != lateHealth_) {
            flags_ |= FLAG_VISIBLE;
        }
    }
    layout_.Calc();

    if (flags_ & FLAG_HAS_POSITION) {
        std::list<std::tr1::shared_ptr<CDamage> >::iterator it = damages_.begin();
        while (it != damages_.end()) {
            CDamage* damage = it->get();
            damage->layout_.GetLayout()->GetRootPane()->SetTranslate(position);
            damage->layout_.Calc();
            if (!damage->IsPlaying()) {
                it = damages_.erase(it);
            } else {
                ++it;
            }
        }
    }
    if (!damages_.empty()) {
        flags_ |= FLAG_VISIBLE;
    }
    flags_ |= FLAG_CALCULATED;
}

bool CHPBar::IsVisible() const {
    return (flags_ & FLAG_VISIBLE) != 0;
}

void CHPBar::Draw() {
    if (flags_ & FLAG_CALCULATED) {
        if (!(flags_ & FLAG_LEFT) || kind_ != KIND_PLAYER) {
            layout_.Draw();
        }
        if (flags_ & FLAG_HAS_POSITION) {
            for (std::list<std::tr1::shared_ptr<CDamage> >::iterator it = damages_.begin(); it != damages_.end();
                 ++it) {
                (*it)->layout_.Draw();
            }
        }
    }
}

void CHPBar::SetAnimation(int animation) {
    if (animation == animation_) {
        return;
    }
    switch (animation) {
    case ANIMATION_NONE:
        if (animation_ == ANIMATION_GAUGE) {
            layout_.PlayMotion("gauge_out");
        }
        break;
    case ANIMATION_GAUGE:
        if (animation_ == ANIMATION_PLAYER_OUT) {
            layout_.PlayMotionNext("gauge_out");
            layout_.PlayMotionNext("gauge_in");
        } else {
            layout_.PlayMotion("gauge_in");
        }
        layout_.PlayMotionNext("gauge_loop");
        break;
    case ANIMATION_PLAYER_OUT:
        layout_.PlayMotion("player_out");
        break;
    case ANIMATION_PLAYER:
        if (animation_ == ANIMATION_NONE) {
            if (!(flags_ & FLAG_ARRIVED)) {
                layout_.PlayMotion("player_loop");
            } else {
                layout_.PlayMotion("player_in");
                layout_.PlayMotionNext("player_loop");
            }
        } else {
            layout_.PlayMotion("player_in");
            layout_.PlayMotionNext("player_loop");
        }
        break;
    }
    animation_ = animation;
}

int CHPBar::GetType() const {
    return type_;
}
