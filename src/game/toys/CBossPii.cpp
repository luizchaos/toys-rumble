#include "game/toys/CBossPii.h"

#include "game/ui/CHPBar.h"
#include "game/ui/CMiniMapMarker.h"

CBossPii::CBossPii(std::tr1::shared_ptr<CPiiPersonalData> data, u32 type) : CEnemyPii(data, type | TYPE) {}

CBossPii::~CBossPii() {}

void CBossPii::Load(bool background) {
    if (!GetHPBar()) {
        std::tr1::shared_ptr<CHPBar> hpBar(new CHPBar(106));
        hpBar->Load(-1, GetData().get(), background);
        SetHPBar(hpBar);
    }
    if (GetMapMarker() == NULL) {
        std::tr1::shared_ptr<CMiniMapMarker> marker(new CMiniMapMarker);
        marker->Load(CMiniMapMarker::TYPE_BOSS, "minimap_boss", background);
        SetMapMarker(marker);
    }
    CEnemyPii::Load(background);
}
