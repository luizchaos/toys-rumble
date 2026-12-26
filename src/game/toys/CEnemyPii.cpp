#include "game/toys/CEnemyPii.h"

#include "game/ui/CHPBar.h"
#include "game/ui/CMiniMapMarker.h"

CEnemyPii::CEnemyPii(std::tr1::shared_ptr<CPiiPersonalData> data, u32 type) : CPii(data, type | TYPE) {}

CEnemyPii::~CEnemyPii() {}

void CEnemyPii::Load(bool background) {
    if (!GetHPBar()) {
        std::tr1::shared_ptr<CHPBar> hpBar(new CHPBar(1));
        hpBar->Load(-1, GetData().get(), background);
        SetHPBar(hpBar);
    }
    if (GetMapMarker() == NULL) {
        std::tr1::shared_ptr<CMiniMapMarker> marker(new CMiniMapMarker);
        marker->Load(CMiniMapMarker::TYPE_ENEMY, "minimap_enemy", background);
        SetMapMarker(marker);
    }
    CPii::Load(background);
}

bool CEnemyPii::LoadScript(int mode, const std::tr1::shared_ptr<CPpuEnv>& environment) {
    return CPii::LoadScript("CEnemyPii.pkc", mode, environment);
}
