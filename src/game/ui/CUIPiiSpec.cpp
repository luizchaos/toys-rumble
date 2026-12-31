#include "game/ui/CUIPiiSpec.h"

#include "game/input/IController.h"
#include "game/session/AttackData.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/text/Format.h"
#include "game/text/Message.h"
#include "game/toys/COyaInfo.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/toys/CPiiTex.h"
#include "game/toys/PiiPropData.h"
#include "game/toys/PiiSpeciesData.h"
#include "game/ui/CUIStar.h"
#include "game/ui/CUIType.h"
#include "game/ui/IColorConst.h"
#include "game/ui/IIconCollection.h"

namespace {

int GetPowerStars(int power) {
    if (power >= 153) {
        return 5;
    }
    if (power >= 134) {
        return 4;
    }
    if (power >= 100) {
        return 3;
    }
    if (power >= 70) {
        return 2;
    }
    if (power >= 1) {
        return 1;
    }
    return 0;
}

int GetDefenseStars(int defense) {
    if (defense >= 130) {
        return 5;
    }
    if (defense >= 110) {
        return 4;
    }
    if (defense >= 83) {
        return 3;
    }
    if (defense >= 59) {
        return 2;
    }
    if (defense >= 1) {
        return 1;
    }
    return 0;
}

} // namespace

CUIPiiSpec::CUIPiiSpec() : pictureDelay_(0) {
    for (int i = 0; i < 2; ++i) {
        types_[i].reset(new CUIType);
    }
    for (int i = 0; i < ATTACK_COUNT; ++i) {
        attackTypes_[i].reset(new CUIType);
        attackStars_[i].reset(new CUIStar);
    }
}

CUIPiiSpec::~CUIPiiSpec() {}

void CUIPiiSpec::Load(const char* const* paths, const char* name, const std::tr1::shared_ptr<FontMap>& fonts,
                      int background) {
    BUILayout::Load(paths, name, fonts, background);
    SetText("BP_TITLE", GetMessageOrEmpty(0x600C0));
    SetText("HP_TITLE", GetMessageOrEmpty(0x600C1));
    SetText("prefix_title", GetMessageOrEmpty(0x600C2));
    SetText("AP_TITLE", GetMessageOrEmpty(0x600C3));
    SetText("DP_TITLE", GetMessageOrEmpty(0x600C4));

    types_[0]->LoadLayout(background);
    types_[1]->LoadLayout(background);
    attackTypes_[0]->LoadLayout(background);
    attackTypes_[1]->LoadLayout(background);
    attackStars_[0]->Load(paths, "star", fonts, background);
    attackStars_[1]->Load(paths, "star", fonts, background);
    AttachChild("TYPE0", types_[0]);
    AttachChild("TYPE1", types_[1]);
    AttachChild("WAZA0_TYPE", attackTypes_[0]);
    AttachChild("WAZA1_TYPE", attackTypes_[1]);
    AttachChild("WAZA0_STAR", attackStars_[0]);
    AttachChild("WAZA1_STAR", attackStars_[1]);
    if (GetLayout()->FindPane("AP_STAR")) {
        powerStars_.reset(new CUIStar);
        powerStars_->Load(paths, "apdp", fonts, background);
        AttachChild("AP_STAR", powerStars_);
    }
    if (GetLayout()->FindPane("DP_STAR")) {
        defenseStars_.reset(new CUIStar);
        defenseStars_->Load(paths, "apdp", fonts, background);
        AttachChild("DP_STAR", defenseStars_);
    }
    GetLayout()->SetVisible("PII_TEX", false);
}

void CUIPiiSpec::SetToy(std::tr1::shared_ptr<CPiiPersonalData> toy, int player) {
    AttackData* attackData = IGameSession::GetInstance()->GetAttackData();
    CPlayer* owner = IGameSession::GetInstance()->GetPlayer(player);
    IController* controller = owner->GetController();

    // A toy with a title has other panes for its name
    GetLayout()->SetVisible("PREFIX", toy->GetTitle() != 0);
    GetLayout()->SetVisible("PREFIX_NAME", toy->GetTitle() != 0);
    GetLayout()->SetVisible("NAME", toy->GetTitle() == 0);
    GetLayout()->SetVisible("PREFIX_TEXT", toy->GetTitle() != 0);
    int color = IGameSession::GetInstance()->AddToy(player, std::tr1::shared_ptr<CPiiPersonalData>(toy));
    if (toy->GetTitle() != 0) {
        GetLayout()->SetText("PREFIX", toy->GetTitleText());
        GetLayout()->SetText("PREFIX_NAME", toy->GetSpeciesData()->GetName());
        GetColorConst()->SetTextColor(GetLayout(), "PREFIX", color, 2);
        GetColorConst()->SetTextColor(GetLayout(), "PREFIX_NAME", color, 2);
        GetLayout()->SetText("PREFIX_DESC", GetMessageOrEmpty(0x60049 + toy->GetTitle()));
    } else {
        GetLayout()->SetText("NAME", toy->GetSpeciesData()->GetName());
        GetColorConst()->SetTextColor(GetLayout(), "NAME", color, 2);
    }

    GetLayout()->SetText("BP", FormatString(L"%d", toy->GetBattlePoints()).c_str());
    // The toys of others can have a limit
    if (IGameSession::GetInstance()->GetOwnerInfo()->GetID() != toy->GetOwnerID()) {
        GetLayout()->SetVisible("CAP", toy->GetLimitedLevel() < toy->GetLevel());
        GetLayout()->SetVisible("CAP_OK", toy->GetLimitedLevel() >= toy->GetLevel());
    } else {
        GetLayout()->SetVisible("CAP", false);
        GetLayout()->SetVisible("CAP_OK", false);
    }

    int firstType = toy->GetSpeciesData()->GetFirstType();
    int secondType = toy->GetSpeciesData()->GetSecondType();
    types_[0]->SetType(firstType);
    types_[0]->SetVisible(true);
    types_[1]->SetType(secondType);
    types_[1]->SetVisible(firstType != secondType);

    GetLayout()->SetText("HP_CUR", FormatString(L"%d", toy->GetHealth()).c_str());
    GetLayout()->SetText("HP_MAX", FormatString(L"%d", toy->GetMaxHealth()).c_str());
    nw4r::lyt::Pane* green = GetLayout()->FindPane("HP_GREEN");
    nw4r::lyt::Pane* red = GetLayout()->FindPane("HP_RED");
    if (green && red) {
        nw4r::lyt::Size size = red->GetSize();
        size.width *= toy->GetHealthRate();
        green->SetSize(size);
    }

    if (powerStars_) {
        const PiiSpeciesData* speciesData = toy->GetSpeciesData();
        int form = speciesData->GetForm();
        int species = speciesData->GetSpecies();
        powerStars_->SetStars(
            GetPowerStars(IGameSession::GetInstance()->GetPropData()->GetProperty(species, form, 0).ToInt()), false);
    }
    if (defenseStars_) {
        const PiiSpeciesData* speciesData = toy->GetSpeciesData();
        int form = speciesData->GetForm();
        int species = speciesData->GetSpecies();
        defenseStars_->SetStars(
            GetDefenseStars(IGameSession::GetInstance()->GetPropData()->GetProperty(species, form, 1).ToInt()), false);
    }

    for (int i = 0; i < ATTACK_COUNT; ++i) {
        int attack = toy->GetAttack(i);
        bool hasAttack = attack != 0;
        GetLayout()->SetVisible(FormatString("WAZA%d", i).c_str(), hasAttack);
        if (hasAttack) {
            GetLayout()->SetText(FormatString("WAZA%d_NAME", i).c_str(),
                                 IGameSession::GetInstance()->GetAttackName(attack).c_str());
            int type = attackData->Get(attack, AttackColumn::COLUMN_TYPE)->ToInt();
            attackTypes_[i]->SetType(type);
            int stars = attackData->Get(attack, AttackColumn::COLUMN_STARS)->ToInt();
            attackStars_[i]->SetStars(stars, type == firstType || type == secondType);
            GetLayout()->SetText(
                FormatString("WAZA%d_DESC", i).c_str(),
                GetMessageOrEmpty(attackData->Get(attack, AttackColumn::COLUMN_DESCRIPTION)->ToInt()));
            if (controller) {
                GetLayout()->SetTexture(FormatString("WAZA%d_BUTTON", i).c_str(),
                                        GetIconCollection()->GetButtonIcon(controller, i == 0 ? 0x20 : 0x10), -1);
            }
        }
    }

    if (toy_ != toy) {
        picture_.reset();
        nw4r::lyt::Pane* pane = GetLayout()->FindPane("PII_TEX");
        if (pane) {
            GetLayout()->SetVisible(pane, false);
            toy_ = toy;
            pictureDelay_ = 20;
        }
    }
}

void CUIPiiSpec::Calc() {
    BUILayout::Calc();
    if (!picture_) {
        if (toy_) {
            if (pictureDelay_ <= 0) {
                GetLayout()->SetVisible("PII_TEX", true);
                picture_.reset(new CPiiTex(toy_, 256, 256));
                picture_->Calc();
                GetLayout()->SetTexture("PII_TEX", picture_->GetTexMap(), -1);
            } else {
                --pictureDelay_;
            }
        }
    } else {
        picture_->Calc();
    }
}

void CUIPiiSpec::CalcMtx() {
    BUILayout::CalcMtx();
    if (picture_) {
        picture_->CalcMtx();
    }
}

void CUIPiiSpec::CalcView() {
    BUILayout::CalcView();
    if (picture_) {
        picture_->CalcView();
    }
}
