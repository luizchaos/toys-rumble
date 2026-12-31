#include "game/ui/CUIPiiListItem.h"

#include "game/session/AttackData.h"
#include "game/session/IGameSession.h"
#include "game/text/Format.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/toys/PiiSpeciesData.h"
#include "game/ui/CLayout.h"
#include "game/ui/IColorConst.h"

CUIPiiListItem::CUIPiiListItem(std::tr1::shared_ptr<CPiiPersonalData> toy, int player)
    : flags_(FLAG_SELECTABLE), toy_(toy), player_(player), types_(0), attackTypes_(0) {
    const PiiSpeciesData* species = toy->GetSpeciesData();
    types_ |= 1 << species->GetFirstType();
    types_ |= 1 << species->GetSecondType();
    AttackData* attackData = IGameSession::GetInstance()->GetAttackData();
    for (int i = 0; i < 2; ++i) {
        int attack = toy->GetAttack(i);
        if (attack != 0) {
            int type = attackData->Get(attack, AttackColumn::COLUMN_TYPE)->ToInt();
            attackTypes_ |= 1 << type;
        }
    }
    if (toy->IsInRemote()) {
        flags_ |= FLAG_IN_REMOTE;
    }
}

CUIPiiListItem::~CUIPiiListItem() {}

void CUIPiiListItem::SetMarkedToSell(bool isMarked) {
    if (IsSelectable()) {
        if (isMarked) {
            flags_ |= FLAG_MARKED_TO_SELL;
        } else {
            flags_ &= ~FLAG_MARKED_TO_SELL;
        }
    }
}

void CUIPiiListItem::SetInRemote(bool isInRemote) {
    if (IsSelectable()) {
        if (isInRemote) {
            flags_ |= FLAG_IN_REMOTE;
        } else {
            flags_ &= ~FLAG_IN_REMOTE;
        }
    }
}

bool CUIPiiListItem::IsSelectable() const {
    return (flags_ & FLAG_SELECTABLE) != 0;
}

void CUIPiiListItem::Update(CUIList* list, CLayout* layout) {
    layout->SetText("NAME", toy_->GetSpeciesData()->GetName());
    layout->SetText("VALUE", FormatString(L"%d", toy_->GetBattlePoints()).c_str());
    GetColorConst()->SetTextColor(
        layout, "NAME", IGameSession::GetInstance()->AddToy(player_, std::tr1::shared_ptr<CPiiPersonalData>(toy_)), 2);
    layout->SetVisible("NEW", toy_->IsAbilityHidden());

    nw4r::lyt::Pane* green = layout->FindPane("HP_GREEN");
    nw4r::lyt::Pane* red = layout->FindPane("HP_RED");
    if (green && red) {
        layout->SetVisible(green, !toy_->IsAbilityHidden());
        layout->SetVisible(red, !toy_->IsAbilityHidden());
        nw4r::lyt::Size size = red->GetSize();
        size.width *= toy_->GetHealthRate();
        green->SetSize(size);
    }

    layout->SetVisible("FAVORITE", toy_->IsFavorite());
    layout->SetVisible("IN_WIIREMOTE", (flags_ & FLAG_IN_REMOTE) != 0);
    layout->SetVisible("CHECK", (flags_ & FLAG_MARKED_TO_SELL) != 0);
}
