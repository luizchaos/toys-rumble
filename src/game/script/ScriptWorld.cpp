// The functions that the scripts use for the stages, the messages and the attacks
#include "game/core/MainLoop.h"
#include "game/script/CPpuEngine.h"
#include "game/session/AttackData.h"
#include "game/session/IGameSession.h"
#include "game/text/Message.h"
#include "game/toys/CWaza.h"
#include "game/world/BWorld.h"
#include "game/world/IGameMap.h"
#include "game/world/MapDesc.h"
#include "game/world/StageDesc.h"

int DescribeCurrentStage(NPpu::CEngine* engine) {
    MapIndex index = GetGameMap()->GetMapDesc().index;
    static_cast<CPpuEngine*>(engine)->SetDescIndex(index);
    engine->PushNull();
    return 0;
}

#pragma push
#pragma opt_dead_assignments off
int DescribeStage(NPpu::CEngine* engine) {
    int stage = engine->PopInt();
    int area = engine->PopInt();
    int mode = engine->PopInt();
    MapIndex index = {mode, area, stage, 0};
    static_cast<CPpuEngine*>(engine)->SetDescIndex(index);
    engine->PushZero();
    return 0;
}
#pragma pop

int SetStageParams(NPpu::CEngine* engine) {
    int count = engine->FetchArgumentCount();
    StageDesc* desc =
        IGameSession::GetInstance()->GetStageDesc(static_cast<CPpuEngine*>(engine)->GetDescIndex());
    desc->params.Reserve(count);
    for (int i = 0; i < count; ++i) {
        NPpu::CValue value;
        engine->GetArgument(-1 - (i - count), value);
        desc->params.Set(i, value);
    }
    engine->Drop(count);
    engine->PushNull();
    return 0;
}

int GetStageParam(NPpu::CEngine* engine) {
    int index = engine->PopInt();
    StageDesc* desc =
        IGameSession::GetInstance()->GetStageDesc(static_cast<CPpuEngine*>(engine)->GetDescIndex());
    engine->Push(desc->params.Get(index));
    return 0;
}

int DescribeCurrentMap(NPpu::CEngine* engine) {
    MapIndex index = GetGameMap()->GetMapDesc().index;
    static_cast<CPpuEngine*>(engine)->SetDescIndex(index);
    engine->PushNull();
    return 0;
}

int DescribeMap(NPpu::CEngine* engine) {
    int map = engine->PopInt();
    MapIndex index = static_cast<CPpuEngine*>(engine)->GetDescIndex();
    index.map = map;
    static_cast<CPpuEngine*>(engine)->SetDescIndex(index);
    engine->PushNull();
    return 0;
}

int SetMapParams(NPpu::CEngine* engine) {
    int count = engine->FetchArgumentCount();
    MapDesc* desc =
        IGameSession::GetInstance()->CreateMapDesc(static_cast<CPpuEngine*>(engine)->GetDescIndex());
    desc->params.Reserve(count);
    for (int i = 0; i < count; ++i) {
        NPpu::CValue value;
        engine->GetArgument(-1 - (i - count), value);
        desc->params.Set(i, value);
    }
    engine->Drop(count);
    engine->PushNull();
    return 0;
}

int GetMapParam(NPpu::CEngine* engine) {
    int index = engine->PopInt();
    MapDesc* desc =
        IGameSession::GetInstance()->GetMapDesc(static_cast<CPpuEngine*>(engine)->GetDescIndex());
    if (desc != NULL) {
        engine->Push(desc->params.Get(index));
    } else {
        engine->PushNull();
    }
    return 0;
}

int SetMapEnemyCount(NPpu::CEngine* engine) {
    int columnCount = engine->PopInt();
    int rowCount = engine->PopInt();
    MapDesc* desc =
        IGameSession::GetInstance()->CreateMapDesc(static_cast<CPpuEngine*>(engine)->GetDescIndex());
    desc->enemies.SetSize(rowCount, columnCount);
    engine->PushNull();
    return 0;
}

int SetMapEnemies(NPpu::CEngine* engine) {
    int count = engine->FetchArgumentCount();
    MapDesc* desc =
        IGameSession::GetInstance()->CreateMapDesc(static_cast<CPpuEngine*>(engine)->GetDescIndex());
    NPpu::CValue value;
    engine->GetArgument(count - 1, value);
    int last;
    int row = value.ToInt();
    last = count - 2;
    for (int i = 0; i < count - 1; ++i) {
        engine->GetArgument(last - i, value);
        desc->enemies.Set(row, i, value, engine);
    }
    engine->Drop(count);
    engine->PushNull();
    return 0;
}

int GetMapEnemy(NPpu::CEngine* engine) {
    int column = engine->PopInt();
    int row = engine->PopInt();
    MapDesc* desc =
        IGameSession::GetInstance()->GetMapDesc(static_cast<CPpuEngine*>(engine)->GetDescIndex());
    if (desc != NULL) {
        engine->Push(*desc->enemies.Get(row, column));
    } else {
        engine->PushNull();
    }
    return 0;
}

int GetMapEnemyRowCount(NPpu::CEngine* engine) {
    MapDesc* desc =
        IGameSession::GetInstance()->GetMapDesc(static_cast<CPpuEngine*>(engine)->GetDescIndex());
    if (desc != NULL) {
        engine->PushInt(desc->enemies.GetRowCount());
    } else {
        engine->PushNull();
    }
    return 0;
}

int GetAreaName(NPpu::CEngine* engine) {
    engine->PushWString(GetMessageOrEmpty(gStageAreas[engine->PopInt()].message));
    return 0;
}

// Returns 1 to stop the script until the next frame
int FinishScriptInit(NPpu::CEngine* engine) {
    static_cast<CPpuEngine*>(engine)->FinishInit();
    engine->PushNull();
    return 1;
}

int AddScriptCallback(NPpu::CEngine* engine) {
    int position = engine->PopInt();
    int function = engine->PopInt();
    int message = engine->PopInt();
    engine->PushInt(static_cast<CPpuEngine*>(engine)->AddCallback(message, function, position));
    return 0;
}

int RemoveScriptCallback(NPpu::CEngine* engine) {
    int function = engine->PopInt();
    engine->PopInt();
    int message = engine->PopInt();
    engine->PushInt(static_cast<CPpuEngine*>(engine)->RemoveCallback(message, function));
    return 0;
}

int SendScriptMessage(NPpu::CEngine* engine) {
    CPpuEngine::Message message;
    NPpu::CValue sender;
    engine->GetThis(sender);
    message.sender = sender.ToInt();
    engine->Pop(message.argument);
    message.id = engine->PopInt();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (object != NULL) {
        CPpuEngine* target = object->GetEngine();
        if (target != NULL && target->SendMessage(message)) {
            engine->PushInt(1);
            return 0;
        }
    }
    engine->PushNull();
    return 0;
}

int SetWorldCalcEnabled(NPpu::CEngine* engine) {
    int isEnabled = engine->PopInt();
    GetGameMap()->GetWorld()->SetCalcEnabled(isEnabled != 0);
    engine->PushNull();
    return 0;
}

// It has a mistake: the script gets the 0 that it adds after the result
int IsWorldCalcEnabled(NPpu::CEngine* engine) {
    engine->PushInt(GetGameMap()->GetWorld()->IsCalcEnabled());
    engine->PushNull();
    return 0;
}

int StartScriptFade(NPpu::CEngine* engine) {
    int frames = engine->PopInt();
    int type = engine->PopInt();
    IGameSession::GetInstance()->SetFade(type, frames);
    engine->PushNull();
    return 0;
}

int GetScriptFadeFrames(NPpu::CEngine* engine) {
    engine->PushInt(IGameSession::GetInstance()->GetFadeFrames());
    return 0;
}

int IgnoreScriptTime(NPpu::CEngine* engine) {
    gIgnoreLateFrame = true;
    engine->PushNull();
    return 0;
}

void InitAttack(CWaza* attack, int id, std::tr1::shared_ptr<BWorldObj> toy);

int NewAttack(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    BWorldObj* toy = game->PopWorldObj();
    int id = game->PopInt();
    std::tr1::shared_ptr<CWaza> attack(new CWaza(CWaza::TYPE));
    attack->SwapRegister(game->GetRegister());
    if (toy) {
        InitAttack(attack.get(), id, toy->shared_from_this());
    } else {
        InitAttack(attack.get(), id, std::tr1::shared_ptr<BWorldObj>());
    }
    if (game->GetWorld()->Add(attack)) {
        attack->LoadScript(0, std::tr1::shared_ptr<CPpuEnv>());
        game->PushInt(attack->GetID());
    } else {
        game->PushNull();
    }
    return 0;
}

void InitAttack(CWaza* attack, int id, std::tr1::shared_ptr<BWorldObj> toy) {
    attack->Init(id, toy);
}

int GetAttackID(NPpu::CEngine* engine) {
    CWaza* attack = DynamicCast<CWaza>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (attack) {
        engine->PushInt(attack->GetAttack());
    } else {
        engine->PushNull();
    }
    return 0;
}

int SetAttackCount(NPpu::CEngine* engine) {
    AttackData* data = IGameSession::GetInstance()->GetAttackData();
    int columnCount = engine->PopInt();
    int rowCount = engine->PopInt();
    data->SetSize(rowCount, columnCount);
    engine->PushNull();
    return 0;
}

int SetAttackValue(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    AttackData* data = IGameSession::GetInstance()->GetAttackData();
    NPpu::CValue value;
    game->Pop(value);
    int column = game->PopInt();
    int row = game->PopInt();
    data->Set(row, column, value, game);
    game->PushNull();
    return 0;
}

int SetAttackValues(NPpu::CEngine* engine) {
    AttackData* data = IGameSession::GetInstance()->GetAttackData();
    int count = engine->FetchArgumentCount() - 1;
    NPpu::CValue argument;
    engine->GetArgument(count, argument);
    int row = argument.ToInt();
    for (int column = count - 1; column >= 0; --column) {
        NPpu::CValue value;
        engine->Pop(value);
        data->Set(row, column, value, engine);
    }
    engine->Pop(argument);
    engine->PushNull();
    return 0;
}

int GetAttackValue(NPpu::CEngine* engine) {
    AttackData* data = IGameSession::GetInstance()->GetAttackData();
    int column = engine->PopInt();
    int row = engine->PopInt();
    NPpu::CValue value = *data->Get(row, column);
    engine->Push(value);
    return 0;
}

int ClearAttackThrows(NPpu::CEngine* engine) {
    CWaza* attack = DynamicCast<CWaza>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (attack) {
        attack->ClearThrowCounts();
    }
    engine->PushNull();
    return 0;
}

int GetAttackThrowCount(NPpu::CEngine* engine) {
    int id = engine->PopInt();
    CWaza* attack = DynamicCast<CWaza>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (attack) {
        engine->PushInt(attack->GetThrowCount(id));
    } else {
        engine->PushNull();
    }
    return 0;
}

int AddAttackThrow(NPpu::CEngine* engine) {
    int id = engine->PopInt();
    CWaza* attack = DynamicCast<CWaza>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (attack) {
        attack->AddThrow(id);
    }
    engine->PushNull();
    return 0;
}

