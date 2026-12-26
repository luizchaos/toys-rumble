// The functions that the scripts use to create the toys and for what only the toys have
#include <algorithm>
#include <list>
#include <vector>

#include "game/graphics/CModel.h"
#include "game/script/CPpuEngine.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/toys/CBossPii.h"
#include "game/toys/CDropPii.h"
#include "game/toys/CEnemyPii.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/toys/CPlayerPii.h"
#include "game/toys/PiiSpeciesData.h"
#include "game/ui/CHPBar.h"
#include "game/ui/CPiiInfoWorldObjStat.h"
#include "game/ui/IWorldObjStatDisplay.h"
#include "game/world/BWorld.h"
#include "game/world/IGameMap.h"
#include "nw4r/g3d.h"

using nw4r::math::VEC3;

typedef std::list<BWorldObj*> ObjectList;

int GetBestBattlePoints();

// The functions of this file call each other, and the ones of the headers too
#pragma dont_inline on

static const float FLY_HEIGHT = 0.3f;
static const float PLAYER_DISTANCE = 0.7f; // Between the toys of the players at the start

int CreatePlayerToy(NPpu::CEngine* baseEngine) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    int index = engine->PopInt();
    u32 id = 0;
    CPlayer* player = IGameSession::GetInstance()->GetPlayer(index);
    std::tr1::shared_ptr<CPiiPersonalData> data = player->GetNextToyData();
    if (data) {
        player->ClearNextToyData();
    } else {
        data = player->GetToyData();
    }
    if (!player->HasJoined()) {
        data.reset();
    }
    if (data) {
        CPlayerPii* oldToy = player->GetToy();
        if (oldToy != NULL) {
            if (oldToy->GetData() == data) {
                id = oldToy->GetID();
            }
        }
        if (id == 0) {
            std::tr1::shared_ptr<CPlayerPii> toy(new CPlayerPii(player, data, CPlayerPii::TYPE));
            toy->SwapRegister(engine->GetRegister());
            toy->Load();
            VEC3 position;
            float rotation;
            if (oldToy != NULL) {
                position = oldToy->GetCurrentPosition();
                rotation = oldToy->GetRotation();
            } else {
                // The players stand side by side
                position = VEC3(0.0f, 0.0f, 0.0f);
                rotation = 180.0f;
                int count = 0;
                int place = 0;
                for (int i = 0; i < 4; ++i) {
                    if (IGameSession::GetInstance()->GetPlayer(i)->HasJoined()) {
                        if (i == index) {
                            place = count;
                        }
                        ++count;
                    }
                }
                position.x += PLAYER_DISTANCE * (-(count - 1) / 2.0f + place);
            }
            if (data->GetSpeciesData()->IsFlying()) {
                position.y = FLY_HEIGHT;
            } else {
                position.y = 0.0f;
            }
            toy->SetPosition(position);
            toy->SetRotation(rotation);
            if (engine->GetWorld()->Add(toy)) {
                toy->LoadScript(std::tr1::shared_ptr<CPpuEnv>());
                id = toy->GetID();
            }
        }
    }
    engine->PushInt(id);
    return 0;
}

// The script and the parent are optional
static int CreateToy(CPpuEngine* engine, bool isDropped) {
    int count = engine->FetchArgumentCount();
    BWorldObj* parent = NULL;
    if (count >= 3) {
        parent = engine->PopWorldObj();
    }
    const char* script = NULL;
    if (count >= 2) {
        NPpu::CValue argument;
        engine->Pop(argument);
        if (argument.IsString()) {
            script = engine->ToString(argument);
        }
    }
    std::tr1::shared_ptr<CPiiPersonalData> data = engine->PopToy();
    std::tr1::shared_ptr<CPii> toy;
    if (isDropped) {
        toy.reset(new CDropPii(data, CDropPii::TYPE));
    } else {
        toy.reset(new CPii(data, CPii::TYPE));
    }
    toy->SwapRegister(engine->GetRegister());
    toy->Load();
    if (parent != NULL) {
        toy->SetParent(parent->shared_from_this());
    }
    if (engine->GetWorld()->Add(toy)) {
        if (data->GetSpeciesData()->IsFlying()) {
            toy->SetPosition(VEC3(0.0f, FLY_HEIGHT, 0.0f));
        }
        if (script != NULL) {
            toy->LoadScript(script, std::tr1::shared_ptr<CPpuEnv>());
        }
        engine->PushInt(toy->GetID());
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int CreateStageToy(NPpu::CEngine* engine) {
    return CreateToy(static_cast<CPpuEngine*>(engine), false);
}

int CreateDroppedToy(NPpu::CEngine* engine) {
    return CreateToy(static_cast<CPpuEngine*>(engine), true);
}

int CreateEnemyToy(NPpu::CEngine* baseEngine) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    std::tr1::shared_ptr<CPiiPersonalData> data = engine->PopToy();
    std::tr1::shared_ptr<CEnemyPii> toy;
    if (data->IsBoss()) {
        toy.reset(new CBossPii(data, CBossPii::TYPE));
    } else {
        toy.reset(new CEnemyPii(data, CEnemyPii::TYPE));
    }
    toy->SwapRegister(engine->GetRegister());
    toy->CPii::Load();
    if (engine->GetWorld()->Add(toy)) {
        if (data->GetSpeciesData()->IsFlying()) {
            toy->SetPosition(VEC3(0.0f, FLY_HEIGHT, 0.0f));
        }
        toy->LoadScript(std::tr1::shared_ptr<CPpuEnv>());
        engine->PushInt(toy->GetID());
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int MakeToyLookForward(NPpu::CEngine* engine) {
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (toy != NULL) {
        toy->LookForward();
    }
    engine->PushNull();
    return 0;
}

int MakeToyLookAtZX(NPpu::CEngine* engine) {
    float x = engine->PopFloat();
    float z = engine->PopFloat();
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (toy != NULL) {
        toy->LookAt(VEC3(x, toy->GetPosition().y, z));
    }
    engine->PushNull();
    return 0;
}

int MakeToyLookAtXYZ(NPpu::CEngine* engine) {
    float z = engine->PopFloat();
    float y = engine->PopFloat();
    float x = engine->PopFloat();
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (toy != NULL) {
        toy->LookAt(VEC3(x, y, z));
    }
    engine->PushNull();
    return 0;
}

int MakeToyLookAtObject(NPpu::CEngine* engine) {
    BWorldObj* target = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (toy != NULL) {
        toy->LookAt(target);
    }
    engine->PushNull();
    return 0;
}

int MakeToyLookAtNode(NPpu::CEngine* engine) {
    const char* node = engine->PopString();
    BModelObj* target = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (toy != NULL) {
        toy->LookAt(target, node);
    }
    engine->PushNull();
    return 0;
}

// -1 when it is not the toy of a player
int GetPlayerOfToy(NPpu::CEngine* baseEngine) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    BWorldObj* object = engine->PopWorldObj();
    int index = -1;
    if (object != NULL) {
        CPlayerPii* toy = DynamicCast<CPlayerPii>(object);
        if (toy != NULL) {
            index = toy->GetPlayer()->GetIndex();
        }
    }
    engine->PushInt(index);
    return 0;
}

// What to do with the objects of a search. The array has the IDs and then a 0.
typedef int (*FoundFunction)(NPpu::CEngine* engine, NPpu::CValue* ids, int capacity, ObjectList& objects);
typedef int (*NoneFunction)(NPpu::CEngine* engine, NPpu::CValue* ids, int capacity);

static int StoreToys(NPpu::CEngine* engine, NPpu::CValue* ids, int capacity, ObjectList& objects) {
    int i = 0;
    int count = std::min(capacity - 1, static_cast<int>(objects.size()));
    const ObjectList& list = objects;
    ObjectList::const_iterator it = list.begin();
    for (; i < count; ++it, ++i) {
        ids[i].SetInt((*it)->GetID());
    }
    if (count > 0) {
        ids[count].SetInt(0);
    }
    engine->PushInt(count);
    return 0;
}

static int StoreNoToys(NPpu::CEngine* engine, NPpu::CValue* ids, int capacity) {
    if (capacity > 0) {
        ids[0].SetInt(0);
    }
    engine->PushInt(0);
    return 0;
}

static int SearchGroupOfToy(NPpu::CEngine* baseEngine, FoundFunction onFound, NoneFunction onNone);

// The enemies of the same group
int FindGroupOfToy(NPpu::CEngine* engine) {
    return SearchGroupOfToy(engine, StoreToys, StoreNoToys);
}

static int SearchGroupOfToy(NPpu::CEngine* baseEngine, FoundFunction onFound, NoneFunction onNone) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    int capacity = 0;
    NPpu::CValue* ids = engine->PopArray(&capacity);
    CEnemyPii* enemy = DynamicCast<CEnemyPii>(engine->PopWorldObj());
    if (enemy != NULL) {
        std::vector<BWorldObj*> objects = engine->GetWorld()->GetObjects(CEnemyPii::TYPE);
        ObjectList found;
        int group = enemy->GetData()->GetGroup();
        if (group != 0) {
            for (std::vector<BWorldObj*>::iterator it = objects.begin(); it != objects.end(); ++it) {
                if (DynamicCast<CPii>(*it)->GetData()->GetGroup() == group) {
                    found.push_back(*it);
                }
            }
        }
        return onFound(engine, ids, capacity, found);
    }
    return onNone(engine, ids, capacity);
}

int FindEnemiesOfGroup(NPpu::CEngine* baseEngine) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    int group = engine->PopInt();
    int capacity = 0;
    NPpu::CValue* ids = engine->PopArray(&capacity);
    std::vector<BWorldObj*> objects = engine->GetWorld()->GetObjects(CEnemyPii::TYPE);
    ObjectList found;
    for (std::vector<BWorldObj*>::iterator it = objects.begin(); it != objects.end(); ++it) {
        if (DynamicCast<CPii>(*it)->GetData()->GetGroup() == group) {
            found.push_back(*it);
        }
    }
    return StoreToys(engine, ids, capacity, found);
}

int CountEnemiesOfGroup(NPpu::CEngine* baseEngine) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    int group = engine->PopInt();
    std::vector<BWorldObj*> objects = engine->GetWorld()->GetObjects(CEnemyPii::TYPE);
    int count = 0;
    for (std::vector<BWorldObj*>::iterator it = objects.begin(); it != objects.end(); ++it) {
        if (DynamicCast<CPii>(*it)->GetData()->GetGroup() == group) {
            count++;
        }
    }
    engine->PushInt(count);
    return 0;
}

int ShowToyInfo(NPpu::CEngine* engine) {
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (toy != NULL) {
        std::tr1::shared_ptr<CPiiInfoWorldObjStat> stat(new CPiiInfoWorldObjStat);
        stat->Load(toy->GetData());
        toy->AddStat(stat);
        GetGameMap()->GetWorldObjStatDisplay()->Add(toy);
    }
    engine->PushNull();
    return 0;
}

int GetToyNodeY(NPpu::CEngine* baseEngine) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    const char* name = engine->PopString();
    CPii* toy = DynamicCast<CPii>(engine->PopWorldObj());
    float y = 0.0f;
    if (toy != NULL && toy->GetModel()) {
        nw4r::g3d::ScnMdlSimple* model = toy->GetModel()->GetSceneObject();
        if (model != NULL) {
            nw4r::g3d::ResNode node = model->GetResMdl().GetResNode(name);
            if (node.IsValid()) {
                nw4r::math::MTX34 transform;
                model->GetScnMtxPos(&transform, nw4r::g3d::ScnObj::MTX_WORLD, node.GetID());
                y = transform.m[1][3];
            }
        }
    }
    engine->PushFloat(y);
    return 0;
}

int ShowToyHPBar(NPpu::CEngine* engine) {
    bool isVisible = engine->PopInt() != 0;
    CPii* toy = DynamicCast<CPii>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (toy != NULL) {
        std::tr1::shared_ptr<CHPBar> bar = toy->GetHPBar();
        if (bar) {
            bar->SetEnabled(isVisible);
        }
    }
    engine->PushNull();
    return 0;
}

int IsNewSpecies(NPpu::CEngine* engine) {
    u16 species = engine->PopInt();
    engine->PushInt(IGameSession::GetInstance()->GetCollectionState(species) != 3);
    return 0;
}

int PushBestBattlePoints(NPpu::CEngine* engine) {
    engine->PushInt(GetBestBattlePoints());
    return 0;
}

int GetToyFlyHeight(NPpu::CEngine* baseEngine) {
    CPpuEngine* engine = static_cast<CPpuEngine*>(baseEngine);
    std::tr1::shared_ptr<CPiiPersonalData> data = engine->PopToy();
    float height = 0.0f;
    if (data) {
        if (data->GetSpeciesData()->IsFlying()) {
            height = FLY_HEIGHT;
        }
    }
    engine->PushFloat(height);
    return 0;
}
