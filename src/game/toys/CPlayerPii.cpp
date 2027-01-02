#include "game/toys/CPlayerPii.h"

#include "game/session/CPlayer.h"
#include "game/ui/CHPBar.h"
#include "game/ui/CMiniMapMarker.h"
#include "game/world/IGameMap.h"

#pragma dont_inline on

static const u32 LAST_POSITION_COUNT = 120;

CPlayerPii::CPlayerPii(CPlayer* player, std::tr1::shared_ptr<CPiiPersonalData> data, u32 type)
    : CPii(data, type | TYPE), player_(player) {}

CPlayerPii::~CPlayerPii() {}

void CPlayerPii::Load(bool background) {
    player_->SetToy(this);
    SetSizeMode(1);
    CPii::Load(background);

    std::tr1::shared_ptr<CHPBar> hpBar(new CHPBar(5 - player_->GetIndex()));
    hpBar->Load(player_->GetIndex(), GetData().get(), background);
    SetHPBar(hpBar);

    std::tr1::shared_ptr<CMiniMapMarker> marker(new CMiniMapMarker);
    marker->Load(CMiniMapMarker::TYPE_PLAYER, "minimap_player", background);
    SetMapMarker(marker);
}

bool CPlayerPii::LoadScript(int mode, const std::tr1::shared_ptr<CPpuEnv>& environment) {
    SetupEnvironment(environment.get());
    return CPii::LoadScript("CPlayerPii.pkc", mode, environment);
}

void CPlayerPii::Calc() {
    CPii::Calc();
    if (lastPositions_.size() == LAST_POSITION_COUNT) {
        lastPositions_.pop_front();
    }
    lastPositions_.push_back(GetCurrentPosition());
}

const char* CPlayerPii::GetShadowModelPath() const {
    const char* const paths[] = {
        "5:/misc.arc/p1.brres",
        "5:/misc.arc/p2.brres",
        "5:/misc.arc/p3.brres",
        "5:/misc.arc/p4.brres",
    };
    return paths[player_->GetIndex()];
}

bool CPlayerPii::IsVisible() const {
    if (BWorldObj::IsVisible()) {
        IGameMap* map = GetActiveGameMap();
        if (map != NULL && !map->IsPaused()) {
            return true;
        }
    }
    return false;
}
