// The functions that the scripts use for the effects
#include <math.h>

#include "game/graphics/CEffect.h"
#include "game/graphics/EffectInfo.h"
#include "game/script/CPpuEngine.h"
#include "game/session/AttackData.h"
#include "game/session/IGameSession.h"
#include "game/world/BWorld.h"
#include "game/world/BWorldObj.h"
#include "game/world/IGameMap.h"

// Shows the area of an attack
const int EFFECT_ATTACK_CIRCLE = 686;

// Makes the effect of an attack as big and as long as the attack. False when the effect has only one size.
bool GetAttackEffect(int attack, CEffect::Param& param) {
    AttackData* data = IGameSession::GetInstance()->GetAttackData();
    param.info = &gEffectInfos[data->Get(attack, AttackColumn::COLUMN_EFFECT)->ToInt()];
    float frames = data->Get(attack, AttackColumn::COLUMN_FRAMES)->ToFloat();
    int kind = data->Get(attack, AttackColumn::COLUMN_KIND)->ToInt();
    float range = data->Get(attack, AttackColumn::COLUMN_RANGE)->ToFloat();
    float length = data->Get(attack, AttackColumn::COLUMN_LENGTH)->ToFloat();
    float size = data->Get(attack, AttackColumn::COLUMN_SIZE)->ToFloat();
    float speed = data->Get(attack, AttackColumn::COLUMN_SPEED)->ToFloat();
    switch (kind) {
        case 16:
        case 17:
        case 18:
        case 0:
        case 2:
            if (frames > (range + length) / speed) {
                length = frames * speed - range;
            } else {
                frames = ceil((range + length) / speed);
            }
            break;
        case 5:
            if (frames > ceil(range / speed)) {
                frames = ceil(range / speed);
            }
            break;
        case 6:
            if (frames > (range + length) / speed) {
                frames = ceil((range + length) / speed);
            }
            break;
    }
    switch (param.info->shape) {
        case CEffect::SHAPE_LINE:
            param.isCustom = true;
            param.emitter.emitFrames = ceil(frames);
            param.emitter.lifeFrames = ceil(range / speed);
            param.emitter.size = range;
            return true;
        case CEffect::SHAPE_CIRCLE:
            param.isCustom = true;
            param.emitter.emitFrames = ceil(frames);
            param.emitter.size = size;
            return true;
        case CEffect::SHAPE_SHOT:
            param.isCustom = true;
            param.emitter.emitFrames = ceil(length / speed);
            param.emitter.lifeFrames = ceil(range / speed);
            param.emitter.size = speed;
            param.emitter.spread = size;
            return true;
        case CEffect::SHAPE_FAN:
            param.isCustom = true;
            param.emitter.emitFrames = ceil(length / speed);
            param.emitter.lifeFrames = ceil(range / speed);
            param.emitter.size = speed;
            param.emitter.spread = size * (3.1415927f / 180.0f);
            return true;
        case CEffect::SHAPE_SCALED:
            param.isCustom = true;
            param.scale = size;
            return true;
        case CEffect::SHAPE_LONG_FAN:
            param.isCustom = true;
            param.emitter.emitFrames = ceil((range + length) / speed);
            param.emitter.lifeFrames = ceil(range / speed);
            param.emitter.size = speed;
            param.emitter.spread = size * (3.1415927f / 180.0f);
            return true;
    }
    param.isCustom = false;
    return false;
}

int GetLiveEffect(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    CEffect* effect = game->PopEffect();
    game->PushInt(effect ? effect->GetID() : 0);
    return 0;
}

static inline CEffect::Param GetEffect(int id) {
    CEffect::Param param;
    param.info = &gEffectInfos[id];
    param.isCustom = false;
    return param;
}

int NewEffect(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int id = game->PopInt();
    BWorldObj* object = game->PopWorldObj();
    CEffect* effect = game->GetWorld()->AddEffect(GetEffect(id), object);
    game->PushInt(effect ? effect->GetID() : 0);
    return 0;
}

int NewEffectWithAngle(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    float angle = game->PopFloat();
    int id = game->PopInt();
    BWorldObj* object = game->PopWorldObj();
    CEffect* effect = game->GetWorld()->AddEffect(GetEffect(id), object, angle);
    game->PushInt(effect ? effect->GetID() : 0);
    return 0;
}

int NewEffectWithObjectAngle(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    float angle = game->PopFloat();
    int id = game->PopInt();
    BWorldObj* object = game->PopWorldObj();
    CEffect* effect = game->GetWorld()->AddEffectWithObjectAngle(GetEffect(id), object, angle);
    game->PushInt(effect ? effect->GetID() : 0);
    return 0;
}

int NewEffectToTarget(NPpu::CEngine* engine) {
    BWorldObj* target = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int id = game->PopInt();
    BWorldObj* object = game->PopWorldObj();
    CEffect* effect = game->GetWorld()->AddEffect(GetEffect(id), object, target);
    game->PushInt(effect ? effect->GetID() : 0);
    return 0;
}

int NewEffectAtPosition(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    float angle = game->PopFloat();
    float z = game->PopFloat();
    float y = game->PopFloat();
    float x = game->PopFloat();
    int id = game->PopInt();
    CEffect* effect = game->GetWorld()->AddEffect(GetEffect(id), nw4r::math::VEC3(x, y, z), angle);
    game->PushInt(effect ? effect->GetID() : 0);
    return 0;
}

int NewAttackEffect(NPpu::CEngine* engine) {
    int id = engine->PopInt();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    CEffect::Param param;
    GetAttackEffect(id, param);
    CEffect* effect = static_cast<CPpuEngine*>(engine)->GetWorld()->AddEffect(param, object);
    engine->PushInt(effect ? effect->GetID() : 0);
    return 0;
}

int NewAttackEffectWithAngle(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    float angle = game->PopFloat();
    int id = game->PopInt();
    BWorldObj* object = game->PopWorldObj();
    CEffect::Param param;
    GetAttackEffect(id, param);
    CEffect* effect = game->GetWorld()->AddEffect(param, object, angle);
    game->PushInt(effect ? effect->GetID() : 0);
    return 0;
}

int NewAttackEffectWithObjectAngle(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    float angle = game->PopFloat();
    int id = game->PopInt();
    BWorldObj* object = game->PopWorldObj();
    CEffect::Param param;
    GetAttackEffect(id, param);
    CEffect* effect = game->GetWorld()->AddEffectWithObjectAngle(param, object, angle);
    game->PushInt(effect ? effect->GetID() : 0);
    return 0;
}

int NewAttackEffectToTarget(NPpu::CEngine* engine) {
    BWorldObj* target = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int id = game->PopInt();
    BWorldObj* object = game->PopWorldObj();
    CEffect::Param param;
    GetAttackEffect(id, param);
    CEffect* effect = game->GetWorld()->AddEffect(param, object, target);
    game->PushInt(effect ? effect->GetID() : 0);
    return 0;
}

int NewAttackEffectAtPosition(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    float angle = game->PopFloat();
    float z = game->PopFloat();
    float y = game->PopFloat();
    float x = game->PopFloat();
    int id = game->PopInt();
    CEffect::Param param;
    GetAttackEffect(id, param);
    CEffect* effect = game->GetWorld()->AddEffect(param, nw4r::math::VEC3(x, y, z), angle);
    game->PushInt(effect ? effect->GetID() : 0);
    return 0;
}

static inline int CeilFrames(float frames) {
    return ceil(frames);
}

// Only the attacks that hit in a circle have this effect
static inline bool GetAttackAreaEffect(int attack, CEffect::Param& param) {
    AttackData* data = IGameSession::GetInstance()->GetAttackData();
    param.info = &gEffectInfos[data->Get(attack, AttackColumn::COLUMN_EFFECT)->ToInt()];
    if (param.info->shape == CEffect::SHAPE_CIRCLE) {
        param.info = &gEffectInfos[EFFECT_ATTACK_CIRCLE];
        float frames = data->Get(attack, AttackColumn::COLUMN_FRAMES)->ToFloat();
        float size = data->Get(attack, AttackColumn::COLUMN_SIZE)->ToFloat();
        param.isCustom = true;
        param.emitter.emitFrames = CeilFrames(frames);
        param.emitter.size = size;
        return true;
    }
    param.isCustom = false;
    return false;
}

int NewAttackAreaEffect(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int id = game->PopInt();
    BWorldObj* object = game->PopWorldObj();
    CEffect::Param param;
    bool hasEffect = GetAttackAreaEffect(id, param);
    if (hasEffect) {
        CEffect* effect = game->GetWorld()->AddEffect(param, object);
        game->PushInt(effect ? effect->GetID() : 0);
    } else {
        game->PushInt(0);
    }
    return 0;
}

int NewAttackAreaEffectWithAngle(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    float angle = game->PopFloat();
    int id = game->PopInt();
    BWorldObj* object = game->PopWorldObj();
    CEffect::Param param;
    bool hasEffect = GetAttackAreaEffect(id, param);
    if (hasEffect) {
        CEffect* effect = game->GetWorld()->AddEffect(param, object, angle);
        game->PushInt(effect ? effect->GetID() : 0);
    } else {
        game->PushInt(0);
    }
    return 0;
}

int NewAttackAreaEffectWithObjectAngle(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    float angle = game->PopFloat();
    int id = game->PopInt();
    BWorldObj* object = game->PopWorldObj();
    CEffect::Param param;
    bool hasEffect = GetAttackAreaEffect(id, param);
    if (hasEffect) {
        CEffect* effect = game->GetWorld()->AddEffectWithObjectAngle(param, object, angle);
        game->PushInt(effect ? effect->GetID() : 0);
    } else {
        game->PushInt(0);
    }
    return 0;
}

int NewAttackAreaEffectToTarget(NPpu::CEngine* engine) {
    BWorldObj* target = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int id = game->PopInt();
    BWorldObj* object = game->PopWorldObj();
    CEffect::Param param;
    bool hasEffect = GetAttackAreaEffect(id, param);
    if (hasEffect) {
        CEffect* effect = game->GetWorld()->AddEffect(param, object, target);
        game->PushInt(effect ? effect->GetID() : 0);
    } else {
        game->PushInt(0);
    }
    return 0;
}

int NewAttackAreaEffectAtPosition(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    float angle = game->PopFloat();
    float z = game->PopFloat();
    float y = game->PopFloat();
    float x = game->PopFloat();
    int id = game->PopInt();
    CEffect::Param param;
    bool hasEffect = GetAttackAreaEffect(id, param);
    if (hasEffect) {
        CEffect* effect = game->GetWorld()->AddEffect(param, nw4r::math::VEC3(x, y, z), angle);
        game->PushInt(effect ? effect->GetID() : 0);
    } else {
        game->PushInt(0);
    }
    return 0;
}

int FinishEffect(NPpu::CEngine* engine) {
    CEffect* effect = static_cast<CPpuEngine*>(engine)->PopEffect();
    if (effect) {
        effect->Finish(false);
    }
    engine->PushNull();
    return 0;
}

int RemoveEffect(NPpu::CEngine* engine) {
    CEffect* effect = static_cast<CPpuEngine*>(engine)->PopEffect();
    if (effect) {
        effect->Finish(true);
    }
    engine->PushNull();
    return 0;
}

int FinishAllEffects(NPpu::CEngine* engine) {
    GetGameMap()->GetWorld()->FinishEffects(false);
    engine->PushNull();
    return 0;
}

int RemoveAllEffects(NPpu::CEngine* engine) {
    GetGameMap()->GetWorld()->FinishEffects(true);
    engine->PushNull();
    return 0;
}
