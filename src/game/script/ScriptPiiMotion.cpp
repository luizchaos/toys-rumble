// The functions that the scripts use for the motions of the toys and for the boxes of the players
#include <list>

#include "game/script/CPpuEngine.h"
#include "game/script/CPpuEnv.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/toys/CPii.h"
#include "game/toys/CPiiBox.h"
#include "game/toys/CPiiCollectionBox.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/toys/PiiSpeciesData.h"

struct MotionArguments {
    int motion;
    float frame;
    float speed;
};

static inline MotionArguments PopMotion(NPpu::CEngine* engine, bool isWhole, float frame) {
    MotionArguments arguments;
    if (isWhole) {
        arguments.speed = engine->PopFloat();
        arguments.frame = engine->PopFloat();
    } else {
        arguments.speed = 1.0f;
        arguments.frame = frame;
    }
    arguments.motion = engine->PopInt();
    return arguments;
}

int PlayToyMotion(NPpu::CEngine* engine) {
    MotionArguments arguments = PopMotion(engine, false, 0.0f);
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (toy != NULL) {
        CModel::MotionPtr motion = toy->PlayToyMotion(arguments.motion, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int PlayToyMotionAt(NPpu::CEngine* engine) {
    MotionArguments arguments = PopMotion(engine, true, 0.0f);
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (toy != NULL) {
        CModel::MotionPtr motion = toy->PlayToyMotion(arguments.motion, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int PlayToyMotionFor(NPpu::CEngine* engine) {
    MotionArguments arguments = PopMotion(engine, true, 0.0f);
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (toy != NULL) {
        CModel::MotionPtr motion = toy->PlayToyMotionFor(arguments.motion, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int PlayNextToyMotion(NPpu::CEngine* engine) {
    MotionArguments arguments = PopMotion(engine, false, -1.0f);
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (toy != NULL) {
        CModel::MotionPtr motion = toy->PlayNextToyMotion(arguments.motion, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int PlayNextToyMotionAt(NPpu::CEngine* engine) {
    MotionArguments arguments = PopMotion(engine, true, 0.0f);
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (toy != NULL) {
        CModel::MotionPtr motion = toy->PlayNextToyMotion(arguments.motion, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int PlayNextToyMotionFor(NPpu::CEngine* engine) {
    MotionArguments arguments = PopMotion(engine, true, 0.0f);
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (toy != NULL) {
        CModel::MotionPtr motion = toy->PlayNextToyMotionFor(arguments.motion, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int EnqueueToyMotion(NPpu::CEngine* engine) {
    MotionArguments arguments = PopMotion(engine, false, -1.0f);
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (toy != NULL) {
        CModel::MotionPtr motion = toy->EnqueueToyMotion(arguments.motion, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int EnqueueToyMotionAt(NPpu::CEngine* engine) {
    MotionArguments arguments = PopMotion(engine, true, 0.0f);
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (toy != NULL) {
        CModel::MotionPtr motion = toy->EnqueueToyMotion(arguments.motion, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int EnqueueToyMotionFor(NPpu::CEngine* engine) {
    MotionArguments arguments = PopMotion(engine, true, 0.0f);
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (toy != NULL) {
        CModel::MotionPtr motion = toy->EnqueueToyMotionFor(arguments.motion, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int GetToyMotionLength(NPpu::CEngine* engine) {
    int motion = engine->PopInt();
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    int length;
    if (toy != NULL) {
        length = toy->GetToyMotionLength(motion);
    } else {
        length = 0;
    }
    engine->PushInt(length);
    return 0;
}

int IsPlayingToyMotion(NPpu::CEngine* engine) {
    int motion = engine->PopInt();
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    int isPlaying = 0;
    if (toy != NULL) {
        isPlaying = toy->IsPlayingToyMotion(motion);
    }
    engine->PushInt(isPlaying);
    return 0;
}

int GetToySpeciesData(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        game->PushInt(reinterpret_cast<int>(toy->GetSpeciesData()));
    } else {
        game->PushInt(0);
    }
    return 0;
}

int GetToySpecies(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? static_cast<u16>(toy->GetSpeciesData()->GetSpecies()) : 0);
    return 0;
}

int GetToyForm(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? static_cast<u8>(toy->GetSpeciesData()->GetForm()) : 0);
    return 0;
}

int GetToyFirstType(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetSpeciesData()->GetFirstType() : 0);
    return 0;
}

int GetToySecondType(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    game->PushInt(toy ? toy->GetSpeciesData()->GetSecondType() : 0);
    return 0;
}

int RecordToySeen(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        int species = toy->GetSpeciesData()->GetSpecies();
        int form = toy->GetSpeciesData()->GetForm();
        IGameSession::GetInstance()->GetCollectionBox()->Record(species, form, CPiiCollectionBox::STATE_SEEN,
                                                                 toy->HasRareColor());
    }
    game->PushNull();
    return 0;
}

int RecordToyDefeated(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    if (toy) {
        int species = toy->GetSpeciesData()->GetSpecies();
        int form = toy->GetSpeciesData()->GetForm();
        IGameSession::GetInstance()->GetCollectionBox()->Record(species, form, CPiiCollectionBox::STATE_DEFEATED,
                                                                 toy->HasRareColor());
    }
    game->PushNull();
    return 0;
}

int AreToyBoxesFull(NPpu::CEngine* engine) {
    engine->PushInt(IGameSession::GetInstance()->AreAllBoxesFull());
    return 0;
}

int AddToyToPlayerBox(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    int player = game->PopInt();
    toy->RunInitScript(0, static_cast<CPpuEnv*>(game->GetEnvironment())->shared_from_this());
    if (!IGameSession::GetInstance()->AreAllBoxesFull()) {
        game->PushInt(IGameSession::GetInstance()->GetPlayer(player)->GetBox().AddToy(toy));
    }
    return 0;
}

int AddToyToTeamBox(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<CPiiPersonalData> toy = game->PopToy();
    toy->RunInitScript(0, static_cast<CPpuEnv*>(game->GetEnvironment())->shared_from_this());
    game->PushInt(IGameSession::GetInstance()->GetTeamBox()->AddToy(toy));
    CPiiCollectionBox* collection = IGameSession::GetInstance()->GetCollectionBox();
    int species = toy->GetSpeciesData()->GetSpecies();
    int form = toy->GetSpeciesData()->GetForm();
    collection->Record(species, form, CPiiCollectionBox::STATE_OWNED, toy->HasRareColor());
    return 0;
}

// The ID with this bit is of a toy that is not in the world
int GetTeamBoxToy(NPpu::CEngine* engine) {
    int index = engine->PopInt();
    CPiiBox* box = IGameSession::GetInstance()->GetTeamBox();
    if (index >= 0 && index < static_cast<int>(box->GetCount())) {
        CPiiBox::ToyList::iterator it = box->GetToys().begin();
        std::advance(it, index);
        engine->PushInt((*it)->GetID() | 0x80000000);
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int GetTeamBoxCount(NPpu::CEngine* engine) {
    engine->PushInt(IGameSession::GetInstance()->GetTeamBox()->GetCount());
    return 0;
}
