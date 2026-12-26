// The functions that the scripts use for the numbers of a toy
#include "game/script/CPpuEngine.h"
#include "game/toys/CPiiPersonalData.h"

const int FIRST_ATTACK_BUTTON = 0x20; // PAD_BUTTON_*

int GetToyMaxHealth(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetMaxHealth() : 0);
    return 0;
}

int SetToyMaxHealth(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetMaxHealth(value);
        game->PushInt(value);
    } else {
        game->PushNull();
    }
    return 0;
}

int GetToyHealthBonus(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetHealthBonus() : 0);
    return 0;
}

int SetToyHealthBonus(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetHealthBonus(value);
        game->PushInt(value);
    } else {
        game->PushNull();
    }
    return 0;
}

int SetToyAttack(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    int button = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        if (button == FIRST_ATTACK_BUTTON) {
            toy->SetAttack(0, value);
        } else {
            toy->SetAttack(1, value);
        }
    }
    game->PushNull();
    return 0;
}

int GetToyAttack(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int button = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        if (button == FIRST_ATTACK_BUTTON) {
            game->PushInt(toy->GetAttack(0));
        } else {
            game->PushInt(toy->GetAttack(1));
        }
    } else {
        game->PushNull();
    }
    return 0;
}

int GetToySex(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetSex() : 2);
    return 0;
}

int GetToyLevel(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetLevel() : 0);
    return 0;
}

int SetToyLevel(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetLevel(value);
    }
    game->PushNull();
    return 0;
}

int GetToyLimitedLevel(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetLimitedLevel() : 0);
    return 0;
}

int SetToyLimitedLevel(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetLimitedLevel(value);
    }
    game->PushNull();
    return 0;
}

int GetToyPower(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetPower() : 0);
    return 0;
}

int SetToyPower(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetPower(value);
    }
    game->PushNull();
    return 0;
}

int GetToyDefense(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetDefense() : 0);
    return 0;
}

int SetToyDefense(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetDefense(value);
    }
    game->PushNull();
    return 0;
}

int GetToySpeed(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetSpeed() : 0);
    return 0;
}

int SetToySpeed(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetSpeed(value);
    }
    game->PushNull();
    return 0;
}

int GetToyPowerBonus(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetPowerBonus() : 0);
    return 0;
}

int SetToyPowerBonus(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetPowerBonus(value);
    }
    game->PushNull();
    return 0;
}

int GetToyDefenseBonus(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetDefenseBonus() : 0);
    return 0;
}

int SetToyDefenseBonus(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetDefenseBonus(value);
    }
    game->PushNull();
    return 0;
}

int GetToySpeedBonus(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetSpeedBonus() : 0);
    return 0;
}

int SetToySpeedBonus(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetSpeedBonus(value);
    }
    game->PushNull();
    return 0;
}

int GetToyBattlePoints(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetBattlePoints() : 0);
    return 0;
}

int SetToyBattlePoints(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetBattlePoints(value);
    }
    game->PushNull();
    return 0;
}
