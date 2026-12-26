// The functions that the scripts use to get and to create toys
#include "game/script/CPpuEngine.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/toys/COyaInfo.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/toys/CPlayerPii.h"
#include "game/toys/PiiSpeciesData.h"

// The ID with this bit is of a toy that is not in the world
const u32 TOY_DATA_ID = 0x80000000;

#pragma dont_inline on
int WantsPlayerToyChange(NPpu::CEngine* engine) {
    CPlayer* player = IGameSession::GetInstance()->GetPlayer(engine->PopInt());
    engine->PushInt(player->WantsToyChange());
    return 0;
}

int FinishPlayerToyChange(NPpu::CEngine* engine) {
    CPlayer* player = IGameSession::GetInstance()->GetPlayer(engine->PopInt());
    player->FinishToyChange();
    engine->PushNull();
    return 0;
}

int GetPlayerToy(NPpu::CEngine* engine) {
    CPlayer* player = IGameSession::GetInstance()->GetPlayer(engine->PopInt());
    CPlayerPii* toy = player->GetToy();
    if (toy) {
        engine->PushInt(toy->GetID());
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int HasPlayerJoined(NPpu::CEngine* engine) {
    CPlayer* player = IGameSession::GetInstance()->GetPlayer(engine->PopInt());
    engine->PushInt(player->HasJoined());
    return 0;
}

int GetPlayerToyData(NPpu::CEngine* engine) {
    CPlayer* player = IGameSession::GetInstance()->GetPlayer(engine->PopInt());
    std::tr1::shared_ptr<CPiiPersonalData> toy = player->GetToyData();
    if (toy) {
        engine->PushInt(toy->GetID() | TOY_DATA_ID);
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int AddPlayerDefeat(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    CPlayerPii* toy = DynamicCast<CPlayerPii>(game->PopWorldObj());
    if (toy && toy->GetPlayer()) {
        toy->GetPlayer()->AddDefeat();
    }
    engine->PushNull();
    return 0;
}
#pragma dont_inline reset

int NewToyData(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int sex = game->PopInt();
    const PiiSpeciesData* speciesData = game->PopSpeciesData();
    std::tr1::shared_ptr<CPiiPersonalData> toy =
        CreateToy(IGameSession::GetInstance()->GetOwnerInfo(), speciesData, sex);
    toy->ChangeSeed();
    game->SetToy(toy);
    engine->PushInt(toy->GetID() | TOY_DATA_ID);
    return 0;
}

int IsToy(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? 1 : 0);
    return 0;
}

int GetToyData(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy->GetID() | TOY_DATA_ID);
    return 0;
}

int GetToyHealth(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetHealth() : 0);
    return 0;
}

int SetToyHealth(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int health = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetHealth(health);
        game->PushInt(health);
    } else {
        game->PushNull();
    }
    return 0;
}

int FillToyHealth(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->FillHealth();
    }
    game->PushNull();
    return 0;
}

int ClearToyDamage(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->ClearDamage();
    }
    game->PushNull();
    return 0;
}

int ClearToyHeal(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->ClearHeal();
    }
    game->PushNull();
    return 0;
}
