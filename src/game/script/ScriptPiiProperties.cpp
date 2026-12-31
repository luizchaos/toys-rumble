// The functions that the scripts use for the state of a toy
#include "game/script/CPpuEngine.h"
#include "game/toys/CPiiPersonalData.h"

int GetToyPrice(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetPrice() : 0);
    return 0;
}

int SetToyPrice(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetPrice(value);
    }
    game->PushNull();
    return 0;
}

int GetToyGroup(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetGroup() : 0);
    return 0;
}

int SetToyGroup(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetGroup(value);
    }
    game->PushNull();
    return 0;
}

int GetToyTitle(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetTitle() : 0);
    return 0;
}

int SetToyTitle(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetTitle(value);
    }
    game->PushNull();
    return 0;
}

int SetToyBoss(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetBoss(value != 0);
    }
    game->PushNull();
    return 0;
}

int IsToyBoss(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->IsBoss() : false);
    return 0;
}

int SetToyBossHealthHidden(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetBossHealthHidden(value != 0);
    }
    game->PushNull();
    return 0;
}

int IsToyBossHealthHidden(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->IsBossHealthHidden() : false);
    return 0;
}

int IsToySelling(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->IsSelling() : false);
    return 0;
}

int IsToyNewlyShown(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->IsNewlyShown() : false);
    return 0;
}

int GetToyRegister(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int index = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        game->Push(toy->GetRegister()->Get(index));
    } else {
        game->PushNull();
    }
    return 0;
}

int SetToyRegister(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    NPpu::CValue value;
    game->Pop(value);
    int index = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->GetRegister()->Set(index, value);
    }
    game->PushNull();
    return 0;
}

int GetToyOwnerID(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetOwnerID() : 0);
    return 0;
}

int SetToyOwnerID(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetOwnerID(value);
    }
    game->PushNull();
    return 0;
}

int GetToySeed(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetSeed() : 0);
    return 0;
}

int SetToySeed(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetSeed(value);
    }
    game->PushNull();
    return 0;
}

int HasToyRareColor(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->HasRareColor() : false);
    return 0;
}

int SetToyRareColor(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetRareColor();
    }
    game->PushNull();
    return 0;
}

int SetToyNormalColor(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetNormalColor();
    }
    game->PushNull();
    return 0;
}

int SetToyAbilityHidden(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int value = game->PopInt();
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        toy->SetAbilityHidden(value != 0);
    }
    game->PushNull();
    return 0;
}

int IsToyAbilityHidden(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? static_cast<const CPiiPersonalData&>(*toy).IsAbilityHidden() : false);
    return 0;
}

int IsToyInRemote(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->IsInRemote() : false);
    return 0;
}
