#include "game/toys/CDropPii.h"

#include "game/ui/CHPBar.h"
#include "game/ui/CMiniMapMarker.h"

CDropPii::CDropPii(std::tr1::shared_ptr<CPiiPersonalData> data, u32 type) : CPii(data, type | TYPE) {}

CDropPii::~CDropPii() {}

void CDropPii::Load(bool background) {
    if (!GetHPBar()) {
        std::tr1::shared_ptr<CHPBar> hpBar(new CHPBar(1));
        hpBar->Load(-1, GetData().get(), background);
        SetHPBar(hpBar);
    }
    if (GetMapMarker() == NULL) {
        std::tr1::shared_ptr<CMiniMapMarker> marker(new CMiniMapMarker);
        marker->Load(CMiniMapMarker::TYPE_DROPPED_TOY, "minimap_drop", background);
        SetMapMarker(marker);
    }
    CPii::Load(background);
}
