#include "game/ui/CUIType.h"

#include "game/io/l10n_files.h"
#include "game/text/Font.h"
#include "game/text/Message.h"
#include "game/ui/IColorConst.h"

CUIType::CUIType() {}

CUIType::~CUIType() {}

void CUIType::LoadLayout(int background) {
    Load(gCommonLayoutPaths, "type", GetDefaultFonts(), background);
}

void CUIType::SetType(int type) {
    GetLayout()->SetText("TYPE", GetMessageOrEmpty(type + 0x40000));
    nw4r::lyt::Pane* pane = GetLayout()->FindPane("COLOR");
    GetColorConst()->SetVertexColor(pane, type + 11, 4);
}
