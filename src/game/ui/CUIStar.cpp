#include "game/ui/CUIStar.h"

#include "game/text/Format.h"

CUIStar::CUIStar() {}

CUIStar::~CUIStar() {}

void CUIStar::SetStars(int count, bool areSpecial) {
    for (int i = 0; i < 5; ++i) {
        GetLayout()->SetVisible(FormatString("STAR%d", i).c_str(), i < count && !areSpecial);
        GetLayout()->SetVisible(FormatString("TSTAR%d", i).c_str(), i < count && areSpecial);
    }
}
