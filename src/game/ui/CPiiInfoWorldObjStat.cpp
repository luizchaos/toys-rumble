#include "game/ui/CPiiInfoWorldObjStat.h"

#include "game/io/l10n_files.h"
#include "game/session/IGameSession.h"
#include "game/text/Font.h"
#include "game/text/Format.h"
#include "game/text/Message.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/toys/PiiSpeciesData.h"
#include "game/ui/IColorConst.h"
#include "game/world/BWorldObj.h"

CPiiInfoWorldObjStat::CPiiInfoWorldObjStat() : flags_(0) {}

CPiiInfoWorldObjStat::~CPiiInfoWorldObjStat() {}

void CPiiInfoWorldObjStat::Load(std::tr1::shared_ptr<CPiiPersonalData> toy, bool background) {
    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    layout_.Load(gCommonLayoutPaths, "wos_piiinfo", fonts, background);
    layout_.SetText("NEW_c", GetMessageOrEmpty(0x600F5));

    int species;
    int color;
    if (toy->GetTitle() != 0) {
        layout_.SetVisible("PREFIX", true);
        layout_.SetText("PREFIX", toy->GetTitleText());
        bool hasRareColor = toy->HasRareColor();
        color = 2;
        if (hasRareColor) {
            color = 3;
        }
        GetColorConst()->SetTextColor(&layout_, "PREFIX", color, 2);
    } else {
        color = 0;
        layout_.SetVisible("PREFIX", false);
    }
    species = toy->GetSpeciesData()->GetSpecies();
    layout_.SetVisible("NEW", IGameSession::GetInstance()->GetCollectionState(species) != 3);
    GetColorConst()->SetTextColor(&layout_, "NAME", color, 2);
    layout_.SetText("NAME", toy->GetSpeciesData()->GetName());
    layout_.SetText("BP", FormatString(L"%d", toy->GetBattlePoints()).c_str());
    motion_ = layout_.PlayMotion("show");
    layout_.SetVisible(false);
}

void CPiiInfoWorldObjStat::Update(BWorldObj* object) {
    if (object != NULL && object->IsVisible()) {
        if (flags_ & FLAG_HAS_POSITION) {
            return;
        }
        position_ = object->GetCurrentPosition();
        flags_ |= FLAG_HAS_POSITION;
    }
}

void CPiiInfoWorldObjStat::CalcView(const nw4r::math::MTX34& view, const nw4r::math::MTX44& projection) {
    layout_.SetVisible(false);
    bool hasPosition = flags_ & FLAG_HAS_POSITION;
    flags_ &= ~FLAG_VISIBLE;
    if (!hasPosition) {
        return;
    }

    nw4r::math::VEC3 position = position_;
    nw4r::math::VEC3Transform(&position, &view, &position);
    nw4r::math::VEC3TransformCoord(&position, &projection, &position);
    if (!(-1.2f < position.x) || !(position.x < 1.2f) || !(-1.2f < position.y) || !(position.y < 1.2f)) {
        return;
    }

    const nw4r::ut::Rect& rect = layout_.GetViewRect();
    float width = rect.right - rect.left;
    position.x = position.x * width / 2.0f;
    float height = rect.bottom - rect.top;
    position.y = -position.y * height / 2.0f;
    position.z = 0.0f;
    layout_.GetLayout()->GetRootPane()->SetTranslate(position);
    layout_.SetVisible(true);
    layout_.Calc();
    if (motion_ && !motion_->IsFinished()) {
        flags_ |= FLAG_VISIBLE;
    }
}

bool CPiiInfoWorldObjStat::IsVisible() const {
    return flags_ & FLAG_VISIBLE;
}

void CPiiInfoWorldObjStat::Draw() {
    layout_.Draw();
}

int CPiiInfoWorldObjStat::GetType() const {
    return TYPE;
}
