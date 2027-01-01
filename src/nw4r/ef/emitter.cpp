#include <stddef.h>

#include "nw4r/ef.h"
#include "nw4r/ef_animcurve.h"

namespace nw4r {
namespace ef {

Emitter::Emitter() : activityList(offsetof(ParticleManager, activityLink)) {}

Emitter::~Emitter() {}

u32 Emitter::RetireParticleAll() {
    u32 result = 0;
    void* managers[MAX_OBJECTS];
    u16 count = UtlistToArray(&activityList.active, managers, UtlistSize(&activityList.active));
    for (u16 i = 0; i < count; i++) {
        ParticleManager* manager = reinterpret_cast<ParticleManager*>(managers[i]);
        result += manager->RetireParticleAll();
    }
    return result;
}

void Emitter::SendClosing() {
    effect->Closing(this);
}

void Emitter::DestroyFunc() {
    void* emitters[MAX_OBJECTS];

    if (form != NULL) {
        form = NULL;
    }
    if (parameter.commonFlags & EmitterDesc::SYNC_LIFE) {
        RetireParticleAll();
    }
    RetireParticleManagerAll();

    // The same for the emitters that came from this one
    if (parameter.commonFlags & EmitterDesc::SYNC_LIFE) {
        u16 count = UtlistToArray(&effect->activityList.active, emitters, UtlistSize(&effect->activityList.active));
        for (u16 i = 0; i < count; i++) {
            Emitter* emitter = reinterpret_cast<Emitter*>(emitters[i]);
            for (Emitter* ancestor = emitter->parent; ancestor != NULL; ancestor = ancestor->parent) {
                if (ancestor != this) {
                    continue;
                }
                emitter->RetireParticleAll();
                if (emitter->lifeStatus == LIFE_ACTIVE) {
                    effect->RetireEmitter(emitter);
                }
                break;
            }
        }
    }
}

bool Emitter::Closing(ParticleManager* manager) {
    effect->ParticleManagerRemove(manager);
    manager->emitter->UnRef();
    activityList.ToClosing(manager);
    manager->ChangeLifeStatus(LIFE_CLOSING);
    return true;
}

u32 Emitter::RetireParticleManager(ParticleManager* manager) {
    if (manager->GetLifeStatus() != LIFE_ACTIVE) {
        return 0;
    }
    activityList.ToWait(manager);
    manager->Destroy();
    return 1;
}

u32 Emitter::RetireParticleManagerAll() {
    u32 result = 0;
    void* managers[MAX_OBJECTS];
    u16 count = UtlistToArray(&activityList.active, managers, UtlistSize(&activityList.active));
    for (u16 i = 0; i < count; i++) {
        ParticleManager* manager = reinterpret_cast<ParticleManager*>(managers[i]);
        if (manager->GetLifeStatus() != LIFE_ACTIVE) {
            continue;
        }
        result += RetireParticleManager(manager);
    }
    return result;
}

bool Emitter::InitializeDatas(EmitterResource* resource, Effect* effect) {
    tick = 0;
    lifeStatus = LIFE_ACTIVE;
    this->resource = resource;
    EmitterDesc* desc = resource->GetEmitterDesc();
    evaluateStatus = EVALUATE_WAIT;
    remainingCalcs = desc->emitPast;
    parameter.commonFlags = desc->commonFlags;
    parameter.emitFlags = desc->emitFlags;
    parameter.life = desc->emitterLife;
    waitTime = desc->emitStart;
    remainingInterval = 0;
    parameter.lodFar = desc->lodFar / 100.0f;
    parameter.lodNear = desc->lodNear / 100.0f;
    parameter.lodMinEmit = desc->lodMinEmit / 100.0f;
    parameter.emitRatio = desc->emitCount;
    parameter.emitRandom = desc->emitCountRandom / 100.0f;
    parameter.emitInterval = desc->emitInterval;
    parameter.emitDivision = desc->emitDivision;
    parameter.emitIntervalRandom = desc->emitIntervalRandom / 100.0f;
    parameter.emitCount = 0.0f;
    isFirstEmission = true;
    parameter.translation = desc->translation;
    parameter.scale = desc->scale;
    parameter.rotation = desc->rotation;
    parameter.inheritFlags = EmitterParameter::INHERIT_SCALE | EmitterParameter::INHERIT_ROTATION;
    parameter.inheritTranslation = 100;
    parameter.velocityRandom = desc->velocityRandom;
    parameter.momentumRandom = desc->momentumRandom;
    parameter.speedFromOrigin = desc->speedFromOrigin;
    parameter.speedFromYAxis = desc->speedFromYAxis;
    parameter.speedRandom = desc->speedRandom;
    parameter.speedNormal = desc->speedNormal;
    parameter.normalDiffusion = desc->normalDiffusion;
    parameter.speedDirection = desc->speedDirection;
    parameter.directionDiffusion = desc->directionDiffusion;
    parameter.direction = desc->direction;

    Resource::GetInstance();
    randomSeed = desc->randomSeed;
    if (randomSeed == 0) {
        randomSeed = effect->system->random.Rand();
    }
    random.Srand(randomSeed);

    for (int i = 0; i < FORM_PARAMETER_COUNT; i++) {
        parameter.formParameters[i] = desc->formParameters[i];
    }

    isMtxDirty = true;
    referenceParticle = NULL;
    form = effect->system->emitFormBuilder->Create(desc->GetFormType());
    parent = NULL;
    this->effect = NULL;
    previousGlobalTranslation.z = EF_NAN;
    previousGlobalTranslation.y = EF_NAN;
    previousGlobalTranslation.x = EF_NAN;
    globalTranslation.z = EF_NAN;
    globalTranslation.y = EF_NAN;
    globalTranslation.x = EF_NAN;
    return true;
}

bool Emitter::Initialize(Effect* effect, EmitterResource* resource, u8 weight) {
    resource->GetEmitterDesc();
    ReferencedObject::Initialize();
    activityList.Initialize();
    InitializeDatas(resource, effect);
    this->effect = effect;

    ParticleManager* manager = effect->system->GetMemoryManager()->AllocParticleManager();
    if (manager == NULL) {
        return false;
    }
    if (!manager->Initialize(this, resource)) {
        return false;
    }

    this->effect->Ref();
    activityList.ToActive(manager);
    manager->ChangeLifeStatus(LIFE_ACTIVE);
    manager->flags = 0;
    if (resource->GetEmitterDesc()->commonFlags & EmitterDesc::PARTICLE_INHERIT_SCALE) {
        manager->flags |= ParticleManager::INHERIT_SCALE;
    }
    if (resource->GetEmitterDesc()->commonFlags & EmitterDesc::PARTICLE_INHERIT_ROTATION) {
        manager->flags |= ParticleManager::INHERIT_ROTATION;
    }
    manager->inheritTranslation = resource->GetEmitterDesc()->particleInheritTranslation;
    if (resource->GetEmitterDesc()->commonFlags & EmitterDesc::PARTICLE_INHERIT_PIVOT) {
        manager->flags |= ParticleManager::INHERIT_PIVOT;
    }
    manager->weight = weight;
    this->effect->ParticleManagerAdd(manager);
    return true;
}

Emitter* Emitter::CreateEmitter(EmitterResource* resource, EmitterInheritSetting* inherit, Particle* particle,
                                u16 remainingCalcs, math::VEC3* translation) {
    if ((resource->GetEmitterDesc()->commonFlags & EmitterDesc::RELOCATED) == 0) {
        return NULL;
    }

    Emitter* emitter = effect->CreateEmitter(resource, inherit->weight, 0);
    if (emitter == NULL) {
        return NULL;
    }

    emitter->remainingCalcs += remainingCalcs;
    emitter->parent = this;
    emitter->parent->Ref();
    emitter->parameter.inheritFlags = 0;
    if (parameter.commonFlags & EmitterDesc::CHILD_INHERIT_SCALE) {
        emitter->parameter.inheritFlags |= EmitterParameter::INHERIT_SCALE;
    }
    if (parameter.commonFlags & EmitterDesc::CHILD_INHERIT_ROTATION) {
        emitter->parameter.inheritFlags |= EmitterParameter::INHERIT_ROTATION;
    }
    emitter->parameter.inheritTranslation = this->resource->GetEmitterDesc()->childInheritTranslation;
    if (parameter.commonFlags & EmitterDesc::CHILD_INHERIT_PIVOT) {
        emitter->parameter.inheritFlags |= EmitterParameter::INHERIT_PIVOT;
    }

    // The translation must be in the space of the new emitter
    math::VEC3 translationOffset = emitter->parameter.translation;
    emitter->parameter.translation.x = 0.0f;
    emitter->parameter.translation.y = 0.0f;
    emitter->parameter.translation.z = 0.0f;
    emitter->SetMtxDirty();

    math::MTX34 mtx;
    math::MTX34 other;
    math::MTX34Identity(&mtx);
    PSMTX34RotXYZRad(&mtx, emitter->parameter.rotation.x, emitter->parameter.rotation.y,
                     emitter->parameter.rotation.z);
    MTX34ScaleNonZero(&mtx, &mtx, &emitter->parameter.scale);
    emitter->CalcGlobalMtx(&other);
    math::MTX34Inv(&other, &other);
    math::MTX34Mult(&mtx, &mtx, &other);
    if (particle != NULL) {
        particle->manager->CalcGlobalMtx(&other);
        math::MTX34Mult(&mtx, &mtx, &other);
    }
    if (translation == NULL) {
        if (particle != NULL) {
            math::MTX34Trans(&mtx, &mtx, &particle->parameter.position);
        }
    } else {
        math::MTX34Trans(&mtx, &mtx, translation);
    }
    PSMTX34RotXYZRad(&other, emitter->parameter.rotation.x, emitter->parameter.rotation.y,
                     emitter->parameter.rotation.z);
    MTX34ScaleNonZero(&other, &other, &emitter->parameter.scale);
    math::MTX34Inv(&other, &other);
    math::MTX34Mult(&mtx, &mtx, &other);

    emitter->parameter.translation.x = translationOffset.x + mtx.m[0][3];
    emitter->parameter.translation.y = translationOffset.y + mtx.m[1][3];
    emitter->parameter.translation.z = translationOffset.z + mtx.m[2][3];
    emitter->SetMtxDirty();

    if (inherit->speed != 0 || inherit->scale != 0 || inherit->alpha != 0 || inherit->color != 0 ||
        (inherit->flags & EmitterInheritSetting::INHERIT_ROTATION)) {
        emitter->referenceParticle = particle;
        particle->Ref();
        emitter->inherit = *inherit;
    }
    return emitter;
}

// Emits particles as another emitter, which does not stay
bool Emitter::CreateEmitterTmp(EmitterResource* resource, EmitterInheritSetting* inherit, Particle* particle,
                               u16 remainingCalcs, math::VEC3* translation) {
    if ((resource->GetEmitterDesc()->commonFlags & EmitterDesc::RELOCATED) == 0) {
        return false;
    }

    Emitter local;
    Emitter* emitter;
    if (effect->system->temporaryEmitter) {
        emitter = effect->system->temporaryEmitter;
    } else {
        emitter = &local;
    }

    emitter->InitializeDatas(resource, effect);
    emitter->remainingCalcs += remainingCalcs;
    emitter->effect = effect;
    emitter->parent = this;
    emitter->parameter.inheritFlags = 0;
    if (parameter.commonFlags & EmitterDesc::CHILD_PARTICLE_INHERIT_SCALE) {
        emitter->parameter.inheritFlags |= EmitterParameter::INHERIT_SCALE;
    }
    if (parameter.commonFlags & EmitterDesc::CHILD_PARTICLE_INHERIT_ROTATION) {
        emitter->parameter.inheritFlags |= EmitterParameter::INHERIT_ROTATION;
    }
    emitter->parameter.inheritTranslation = this->resource->GetEmitterDesc()->childParticleInheritTranslation;
    if (emitter->parameter.inheritTranslation != 0) {
        emitter->parameter.inheritTranslation = 100;
    }
    if (parameter.commonFlags & EmitterDesc::CHILD_INHERIT_PIVOT) {
        emitter->parameter.inheritFlags |= EmitterParameter::INHERIT_PIVOT;
    }

    if ((inherit->flags & EmitterInheritSetting::FOLLOW_DIRECTION) && inherit->speed != 0) {
        math::VEC3 direction;
        math::MTX34 directionMtx;
        math::MTX34 mtx;
        particle->manager->CalcGlobalMtx(&mtx);
        mtx.m[2][3] = 0.0f;
        mtx.m[1][3] = 0.0f;
        mtx.m[0][3] = 0.0f;
        particle->GetMoveDir(&direction);
        math::VEC3Transform(&direction, &mtx, &direction);
        if (Normalize(&direction, &direction)) {
            if (inherit->speed < 0) {
                math::VEC3Scale(&direction, &direction, -1.0f);
            }
            GetDirMtxY(&directionMtx, direction);
            PSMTX34RotXYZRad(&mtx, emitter->parameter.rotation.x, emitter->parameter.rotation.y,
                             emitter->parameter.rotation.z);
            math::MTX34Mult(&directionMtx, &directionMtx, &mtx);
            MtxGetRotation(directionMtx, &emitter->parameter.rotation);
        }
    }

    // The translation must be in the space of the new emitter
    math::VEC3 translationOffset = emitter->parameter.translation;
    emitter->parameter.translation.x = 0.0f;
    emitter->parameter.translation.y = 0.0f;
    emitter->parameter.translation.z = 0.0f;
    emitter->SetMtxDirty();

    math::MTX34 mtx;
    math::MTX34 other;
    math::MTX34Identity(&mtx);
    PSMTX34RotXYZRad(&mtx, emitter->parameter.rotation.x, emitter->parameter.rotation.y,
                     emitter->parameter.rotation.z);
    MTX34ScaleNonZero(&mtx, &mtx, &emitter->parameter.scale);
    emitter->CalcGlobalMtx(&other);
    math::MTX34Inv(&other, &other);
    math::MTX34Mult(&mtx, &mtx, &other);
    if (particle != NULL) {
        particle->manager->CalcGlobalMtx(&other);
        math::MTX34Mult(&mtx, &mtx, &other);
    }
    if (translation == NULL) {
        if (particle != NULL) {
            math::MTX34Trans(&mtx, &mtx, &particle->parameter.position);
        }
    } else {
        math::MTX34Trans(&mtx, &mtx, translation);
    }
    PSMTX34RotXYZRad(&other, emitter->parameter.rotation.x, emitter->parameter.rotation.y,
                     emitter->parameter.rotation.z);
    MTX34ScaleNonZero(&other, &other, &emitter->parameter.scale);
    math::MTX34Inv(&other, &other);
    math::MTX34Mult(&mtx, &mtx, &other);

    emitter->parameter.translation.x = translationOffset.x + mtx.m[0][3];
    emitter->parameter.translation.y = translationOffset.y + mtx.m[1][3];
    emitter->parameter.translation.z = translationOffset.z + mtx.m[2][3];
    emitter->SetMtxDirty();

    emitter->CalcEmitter();
    emitter->CalcBillboard();

    bool inheritScale = (parameter.commonFlags & EmitterDesc::CHILD_PARTICLE_INHERIT_SCALE) &&
                        (resource->GetEmitterDesc()->commonFlags & EmitterDesc::PARTICLE_INHERIT_SCALE);
    bool inheritRotation = (parameter.commonFlags & EmitterDesc::CHILD_PARTICLE_INHERIT_ROTATION) &&
                           (resource->GetEmitterDesc()->commonFlags & EmitterDesc::PARTICLE_INHERIT_ROTATION);
    bool inheritPivot = (parameter.commonFlags & EmitterDesc::CHILD_INHERIT_PIVOT) ||
                        (resource->GetEmitterDesc()->commonFlags & EmitterDesc::PARTICLE_INHERIT_PIVOT);

    s8 inheritTranslation;
    const s8 fromParent = this->resource->GetEmitterDesc()->childParticleInheritTranslation;
    const s8 fromEmitter = resource->GetEmitterDesc()->particleInheritTranslation;
    if (fromParent == 0 || fromEmitter == 0) {
        inheritTranslation = 0;
    } else if (fromParent == 100) {
        inheritTranslation = fromEmitter;
    } else if (fromEmitter == 100) {
        inheritTranslation = fromParent;
    } else {
        inheritTranslation = this->resource->GetEmitterDesc()->childParticleInheritTranslation *
                             resource->GetEmitterDesc()->particleInheritTranslation / 100;
    }

    ParticleManager* manager =
        FindParticleManager(resource, inheritScale, inheritRotation, inheritTranslation, inheritPivot, inherit->weight);
    if (manager == NULL) {
        manager = effect->system->GetMemoryManager()->AllocParticleManager();
        if (manager == NULL) {
            return false;
        }
        if (!manager->Initialize(this, resource)) {
            return false;
        }

        activityList.ToActive(manager);
        manager->ChangeLifeStatus(LIFE_ACTIVE);
        manager->flags = 0;
        if (inheritScale) {
            manager->flags |= ParticleManager::INHERIT_SCALE;
        }
        if (inheritRotation) {
            manager->flags |= ParticleManager::INHERIT_ROTATION;
        }
        manager->inheritTranslation = inheritTranslation;
        if (inheritPivot) {
            manager->flags |= ParticleManager::INHERIT_PIVOT;
        }
        manager->weight = inherit->weight;
        effect->ParticleManagerAdd(manager);
    }

    if (inherit->speed != 0 || inherit->scale != 0 || inherit->alpha != 0 || inherit->color != 0 ||
        (inherit->flags & EmitterInheritSetting::INHERIT_ROTATION)) {
        emitter->referenceParticle = particle;
        particle->Ref();
        emitter->inherit = *inherit;
    } else {
        emitter->referenceParticle = NULL;
    }

    math::MTX34 space;
    math::MTX34 managerMtx;
    manager->CalcGlobalMtx(&managerMtx);
    math::MTX34Inv(&managerMtx, &managerMtx);
    emitter->CalcGlobalMtx(&space);
    math::MTX34Mult(&space, &managerMtx, &space);
    emitter->Emission(manager, &space);

    emitter->parent = NULL;
    emitter->effect = NULL;
    if (emitter->referenceParticle != NULL) {
        particle->UnRef();
        emitter->referenceParticle = NULL;
    }
    if (lifeStatus != LIFE_ACTIVE && manager->GetLifeStatus() == LIFE_ACTIVE) {
        RetireParticleManager(manager);
    }
    return true;
}

ParticleManager* Emitter::FindParticleManager(EmitterResource* resource, bool inheritScale, bool inheritRotation,
                                              s8 inheritTranslation, bool inheritPivot, u8 weight) {
    ParticleManager* manager = static_cast<ParticleManager*>(ut::List_GetFirst(&activityList.active));
    for (; manager != NULL; manager = static_cast<ParticleManager*>(ut::List_GetNext(&activityList.active, manager))) {
        if (manager->resource != resource) {
            continue;
        }
        if (((manager->flags & ParticleManager::INHERIT_SCALE) != 0) != inheritScale ||
            ((manager->flags & ParticleManager::INHERIT_ROTATION) != 0) != inheritRotation) {
            continue;
        }
        if (manager->inheritTranslation != inheritTranslation) {
            continue;
        }
        if (((manager->flags & ParticleManager::INHERIT_PIVOT) != 0) != inheritPivot) {
            continue;
        }
        if (manager->weight != weight) {
            continue;
        }
        return manager;
    }
    return NULL;
}

// From 1 (near the camera) to 0
static float GetLODratio(math::VEC3& position, math::VEC3& cameraPosition, float cameraFar, float cameraNear,
                         float lodFar, float lodNear) {
    float distance, range, near, far;
    float ratio;
    float length;

    range = cameraFar - cameraNear;
    distance = math::FSqrt(VEC3DistSq(&cameraPosition, &position)) - cameraNear;
    near = range * lodNear;
    far = range * lodFar;

    if (near > distance) {
        ratio = 1.0f;
    } else if (far < distance) {
        ratio = 0.0f;
    } else {
        length = far - near;
        if (length == 0.0f) {
            ratio = 0.0f;
        } else {
            ratio = 1.0f - (distance - near) / length;
        }
    }
    return ratio;
}

void Emitter::Emission(ParticleManager* manager, const math::MTX34* space) {
    if (remainingInterval > 0) {
        remainingInterval--;
        return;
    }

    remainingInterval = parameter.emitInterval;
    if (parameter.emitIntervalRandom != 0.0f) {
        remainingInterval += static_cast<u16>(
            math::FCeil((parameter.emitInterval * parameter.emitIntervalRandom - 1.0f) * random.RandFloat()));
    }

    if (parameter.emitFlags & EmitterDesc::EMIT_REGULAR) {
        parameter.emitCount = parameter.emitDivision;
    } else {
        float count;
        if (parameter.emitRandom == 0.0f) {
            count = parameter.emitRatio;
        } else {
            count = parameter.emitRatio +
                    parameter.emitRatio * parameter.emitRandom * (2.0f * random.RandFloat() - 1.0f);
        }

        if (parameter.emitFlags & EmitterDesc::EMIT_LOD) {
            EffectSystem* system = effect->system;
            math::VEC3 position;
            PSMTXMultVec(*CalcGlobalMtx(NULL), parameter.translation, position);
            float ratio = GetLODratio(position, system->cameraPosition, system->cameraFar, system->cameraNear,
                                      parameter.lodFar, parameter.lodNear);
            count *= parameter.lodMinEmit + (1.0f - parameter.lodMinEmit) * ratio;
        }

        parameter.emitCount += count;
        if (isFirstEmission && parameter.emitRatio != 0.0f && parameter.emitCount < 1.0f) {
            parameter.emitCount = 1.0f;
        }
    }

    if (parameter.emitCount >= 1.0f) {
        Resource::GetInstance();
        EmitterDesc* desc = resource->GetEmitterDesc();
        if (form != NULL) {
            if (effect->callbacks.previousEmission != NULL) {
                int count = static_cast<int>(parameter.emitCount);
                u32 flags = parameter.emitFlags;
                float parameters[FORM_PARAMETER_COUNT];
                for (int i = 0; i < FORM_PARAMETER_COUNT; i++) {
                    parameters[i] = parameter.formParameters[i];
                }
                u16 life = desc->particleLife;
                float lifeRandom = desc->particleLifeRandom / 100.0f;
                math::MTX34 newSpace = *space;
                effect->callbacks.previousEmission(this, manager, &count, &flags, &parameters, &life, &lifeRandom,
                                                   &newSpace);
                form->Emission(this, manager, count, flags, parameters, life, lifeRandom, &newSpace);
            } else {
                form->Emission(this, manager, static_cast<int>(parameter.emitCount), parameter.emitFlags,
                               parameter.formParameters, desc->particleLife, desc->particleLifeRandom / 100.0f, space);
            }
        }
        parameter.emitCount -= static_cast<int>(parameter.emitCount);
    }

    if (isFirstEmission) {
        isFirstEmission = false;
    }
}

void Emitter::CalcEmitter() {
    if (GetFlagDisableCalc()) {
        return;
    }
    if (lifeStatus != LIFE_ACTIVE) {
        return;
    }
    if (evaluateStatus != EVALUATE_WAIT) {
        return;
    }
    if (waitTime > 0) {
        return;
    }

    if (!(parameter.commonFlags & EmitterDesc::INFINITE_LIFE)) {
        if (tick >= parameter.life) {
            effect->RetireEmitter(this);
            return;
        }
    } else if (tick == 0xFFFFFFFF) {
        effect->RetireEmitter(this);
        return;
    }

    u32 time = tick;
    u32 life = (parameter.commonFlags & EmitterDesc::INFINITE_LIFE) ? 0xFFFFFFFF : parameter.life;
    bool hasNewMtx = false;
    for (u16 i = tick == 0 ? 0 : resource->GetEmitterStartTrackCount(); i < resource->GetEmitterTrackCount(); i++) {
        u8* track = resource->GetEmitterTrack(i);
        CurveHeader* header = reinterpret_cast<CurveHeader*>(track);
        if (header->processFlags & CurveHeader::PROCESS_STOP) {
            continue;
        }
        if (!(header->magic >= CURVE_MAGIC_BAKED && header->magic <= CURVE_MAGIC)) {
            continue;
        }

        u8 target = header->target;
        AnimCurveExecuteF32(track, reinterpret_cast<float*>(reinterpret_cast<u8*>(&parameter) + target), time,
                            randomSeed, life);
        if (target >= offsetof(EmitterParameter, translation)) {
            hasNewMtx = true;
        }
    }
    if (hasNewMtx) {
        SetMtxDirty();
    }
}

void Emitter::CalcParticle() {
    void* managers[MAX_OBJECTS];
    if (GetFlagDisableCalc()) {
        return;
    }

    u16 count = UtlistToArray(&activityList.active, managers, UtlistSize(&activityList.active));
    for (u16 i = 0; i < count; i++) {
        ParticleManager* manager = reinterpret_cast<ParticleManager*>(managers[i]);
        manager->Calc();
    }
}

void Emitter::CalcEmission() {
    if (GetFlagDisableCalc()) {
        return;
    }
    if (evaluateStatus != EVALUATE_WAIT) {
        return;
    }

    evaluateStatus = EVALUATE_DONE;
    if (remainingCalcs > 0) {
        effect->SetFlagExistCalcRemain(true);
    }

    if (lifeStatus == LIFE_ACTIVE) {
        ParticleManager* manager = reinterpret_cast<ParticleManager*>(ut::List_GetFirst(&activityList.active));
        math::MTX34 space;
        math::MTX34 managerMtx;
        manager->CalcGlobalMtx(&managerMtx);
        math::MTX34Inv(&managerMtx, &managerMtx);
        CalcGlobalMtx(&space);
        math::MTX34Mult(&space, &managerMtx, &space);

        if (waitTime > 0) {
            waitTime--;
        } else {
            Emission(manager, &space);
            tick++;
        }
    } else {
        if (waitTime > 0) {
            waitTime--;
        } else {
            tick++;
        }
    }
}

// Changes the rotation so that the emitter looks to the camera
void Emitter::CalcBillboard() {
    if (lifeStatus != LIFE_ACTIVE && lifeStatus != LIFE_WAIT) {
        return;
    }
    if (!(parameter.emitFlags & EmitterDesc::EMIT_BILLBOARD) &&
        !(parameter.emitFlags & EmitterDesc::EMIT_BILLBOARD_Y)) {
        return;
    }

    math::MTX34 globalMtx;
    parameter.rotation.z = 0.0f;
    parameter.rotation.y = 0.0f;
    parameter.rotation.x = 0.0f;
    isMtxDirty = true;
    CalcGlobalMtx(&globalMtx);

    math::MTX34 mtx;
    math::MTX34Mult(&mtx, &effect->system->cameraMtx, &globalMtx);

    // Only the scale and the position
    math::MTX34 facing = mtx;
    facing.m[0][0] = MTXColLen(&facing, 0);
    facing.m[1][0] = facing.m[2][0] = 0.0f;
    facing.m[1][1] = MTXColLen(&facing, 1);
    facing.m[0][1] = facing.m[2][1] = 0.0f;
    facing.m[2][2] = MTXColLen(&facing, 2);
    facing.m[0][2] = facing.m[1][2] = 0.0f;
    if ((parameter.emitFlags & EmitterDesc::EMIT_BILLBOARD_Y)) {
        math::MTX34 base;
        PSMTX34RotXYZRad(&base, EF_PI / 2.0f, 0.0f, 0.0f);
        math::MTX34Mult(&facing, &facing, &base);
    }

    math::MTX34Inv(&mtx, &mtx);
    math::MTX34Mult(&mtx, &mtx, &facing);
    MTX34ScaleInv(&mtx, &mtx, &parameter.rotation);
    MTX34ScaleNonZero(&mtx, &parameter.scale, &mtx);
    MtxGetRotation(mtx, &parameter.rotation);
    SetMtxDirty();
}

// Keeps only the parts of a matrix that the child inherits
math::MTX34* Emitter::RestructMatrix(math::MTX34* result, math::MTX34* original, bool inheritScale,
                                     bool inheritRotation, s8 inheritTranslation, bool inheritPivot) {
    if (inheritScale && inheritRotation && inheritTranslation == 100) {
        *result = *original;
        return result;
    }
    if (!inheritScale && !inheritRotation && inheritTranslation == 0) {
        math::MTX34Identity(result);
        return result;
    }

    math::MTX34Identity(result);
    math::VEC3 translation;
    MtxGetTranslate(*original, &translation);
    if (inheritTranslation == 100) {
        math::MTX34Trans(result, result, &translation);
    } else if (inheritTranslation != 0) {
        math::VEC3 part;
        math::VEC3Scale(&part, &translation, static_cast<float>(inheritTranslation) / 100.0f);
        math::MTX34Trans(result, result, &part);
    }

    if (inheritRotation || inheritScale) {
        if (inheritPivot && inheritTranslation != 100) {
            math::MTX34Trans(result, result, &translation);
        }
        if (inheritRotation) {
            math::MTX34 rotation;
            MtxGetRotationMtx(*original, &rotation);
            math::MTX34Mult(result, result, &rotation);
        }
        if (inheritScale) {
            math::VEC3 scale;
            MtxGetScale(*original, &scale);
            MTX34ScaleNonZero(result, result, &scale);
        }
        if (inheritPivot && inheritTranslation != 100) {
            math::VEC3 back;
            math::VEC3Scale(&back, &translation, -1.0f);
            math::MTX34Trans(result, result, &back);
        }
    }
    return result;
}

math::MTX34* Emitter::CalcGlobalMtx(math::MTX34* result) {
    if (isMtxDirty) {
        math::MTX34 rotation;
        if (!parent) {
            math::MTX34Copy(&mtx, effect->GetRootMtx());
        } else {
            math::MTX34 parentMtx;
            parent->CalcGlobalMtx(&parentMtx);
            RestructMatrix(&mtx, &parentMtx, parameter.inheritFlags & EmitterParameter::INHERIT_SCALE,
                           parameter.inheritFlags & EmitterParameter::INHERIT_ROTATION, parameter.inheritTranslation,
                           parameter.inheritFlags & EmitterParameter::INHERIT_PIVOT);
        }

        math::MTX34Trans(&mtx, &mtx, &parameter.translation);
        PSMTX34RotXYZRad(&rotation, parameter.rotation.x, parameter.rotation.y, parameter.rotation.z);
        math::MTX34Mult(&mtx, &mtx, &rotation);
        MTX34ScaleNonZero(&mtx, &mtx, &parameter.scale);
        isMtxDirty = false;
    }

    if (result != NULL) {
        *result = mtx;
        return result;
    }
    return &mtx;
}

// Also for everything that comes from this emitter
void Emitter::SetMtxDirty() {
    isMtxDirty = true;

    ParticleManager* manager = NULL;
    while ((manager = reinterpret_cast<ParticleManager*>(ut::List_GetNext(&activityList.active, manager))) != NULL) {
        manager->SetMtxDirty();
    }

    if (effect == NULL) {
        return;
    }

    Emitter* emitter = NULL;
    while ((emitter = reinterpret_cast<Emitter*>(ut::List_GetNext(&effect->activityList.active, emitter))) != NULL) {
        if (emitter->isMtxDirty) {
            continue;
        }
        for (Emitter* ancestor = emitter->parent; ancestor; ancestor = ancestor->parent) {
            if (ancestor != this) {
                continue;
            }
            emitter->isMtxDirty = true;
            ParticleManager* manager = NULL;
            while ((manager = reinterpret_cast<ParticleManager*>(
                        ut::List_GetNext(&emitter->activityList.active, manager))) != NULL) {
                manager->SetMtxDirty();
            }
        }
    }
}

} // namespace ef
} // namespace nw4r
