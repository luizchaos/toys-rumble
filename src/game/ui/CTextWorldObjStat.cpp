#include "game/ui/CTextWorldObjStat.h"

#include "game/io/l10n_files.h"
#include "game/text/Font.h"
#include "game/world/BWorldObj.h"

static const char* sLayoutNames[CTextWorldObjStat::KIND_COUNT] = {
    "wos_money",
    "wos_spstat",
    "wos_chit",
    "wos_time",
};

CTextWorldObjStat::CTextWorldObjStat() : flags_(0), type_(FIRST_TYPE) {}

CTextWorldObjStat::~CTextWorldObjStat() {}

void CTextWorldObjStat::Load(int kind, const wchar_t* text, bool background) {
    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    layout_.Load(gCommonLayoutPaths, sLayoutNames[kind], fonts, background);
    layout_.SetText("TEXT", text);
    motion_ = layout_.PlayMotion("show");
    layout_.SetVisible(false);
    type_ = FIRST_TYPE + kind;
}

void CTextWorldObjStat::Update(BWorldObj* object) {
    if (object != NULL && object->IsVisible()) {
        position_ = object->GetCurrentPosition();
        flags_ |= FLAG_HAS_POSITION;
    }
}

void CTextWorldObjStat::CalcView(const nw4r::math::MTX34& view, const nw4r::math::MTX44& projection) {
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

bool CTextWorldObjStat::IsVisible() const {
    return flags_ & FLAG_VISIBLE;
}

void CTextWorldObjStat::Draw() {
    layout_.Draw();
}

int CTextWorldObjStat::GetType() const {
    return type_;
}
