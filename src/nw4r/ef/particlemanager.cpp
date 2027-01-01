#include <stddef.h>
#include <string.h>

#define EF_PARTICLE_MANAGER // For another code of some functions of EmitterResource

#include "nw4r/ef.h"
#include "nw4r/ef_animcurve.h"
#include "nw4r/ef_field.h"

namespace nw4r {
namespace ef {

// The next one in the list, without a check for the end
#define NEXT_PARTICLE(particle)                                                                                        \
    static_cast<Particle*>(                                                                                            \
        reinterpret_cast<ut::Link*>(reinterpret_cast<u8*>(particle) + activityList.active.offset)->next)

// Another type for the sizes, for the same order of the sums
enum CurveOffset {
    CURVE_OFFSET_MIN = 0,
    CURVE_OFFSET_MAX = 0xFFFFFFFF,
};

inline CurveNameTable* GetPostFieldNames(CurveHeader* header, CurveOffset& rangeSize, CurveOffset& randomSize) {
    u8* cursor = reinterpret_cast<u8*>(header);
    cursor += header->keyTableSize;
    cursor = reinterpret_cast<u8*>(reinterpret_cast<u32>(cursor) + sizeof(CurveHeader));
    rangeSize = static_cast<CurveOffset>(header->rangeTableSize);
    cursor += rangeSize;
    randomSize = static_cast<CurveOffset>(header->randomTableSize);
    return reinterpret_cast<CurveNameTable*>(reinterpret_cast<u32>(cursor) + randomSize);
}

inline void GetPostFieldNameSize(CurveHeader* header, CurveOffset& nameSize) {
    nameSize = static_cast<CurveOffset>(header->nameTableSize);
}

math::MTX34 ParticleManager::smDrawMtxPMtoEM;
s32 ParticleManager::smMtxInvId = 0;

ParticleManager::ParticleManager() : activityList(offsetof(Particle, activityLink)) {}

void ParticleManager::SendClosing() {
    emitter->Closing(this);
}

void ParticleManager::DestroyFunc() {}

bool ParticleManager::Closing(Particle* particle) {
    particle->manager->UnRef();
    activityList.ToClosing(particle);
    particle->lifeStatus = LIFE_CLOSING;
    return true;
}

int ParticleManager::RetireParticle(Particle* particle) {
    if (particle->lifeStatus != LIFE_ACTIVE) {
        return 0;
    }
    activityList.ToWait(particle);
    particle->Destroy();
    return 1;
}

int ParticleManager::RetireParticleAll() {
    int result = 0;
    Particle* particle;
    Particle* next;
    for (particle = static_cast<Particle*>(activityList.active.first); particle != NULL; particle = next) {
        next = NEXT_PARTICLE(particle);
        if (particle->lifeStatus == LIFE_ACTIVE) {
            result += RetireParticle(particle);
        }
    }
    return result;
}

bool ParticleManager::Initialize(Emitter* emitter, EmitterResource* resource) {
    ReferencedObject::Initialize();
    activityList.Initialize();

    modifier.scale.x = 1.0f;
    modifier.scale.y = 1.0f;
    modifier.rotation.x = 0.0f;
    modifier.rotation.y = 0.0f;
    modifier.rotation.z = 0.0f;
    this->emitter = emitter;
    emitter->Ref();
    this->resource = resource;
    flags = 0;
    SetMtxDirty();

    EmitterDesc* desc = this->resource->GetEmitterDesc();
    drawStrategy = this->emitter->effect->system->drawStrategyBuilder->Create(desc->drawSetting.particleType);
    lastCalculated = NULL;
    Modifier_SetSimpleLightParameter(desc->drawSetting);
    return true;
}

ParticleManager::~ParticleManager() {}

Particle* ParticleManager::CreateParticle(u16 life, math::VEC3 position, math::VEC3 velocity, const math::MTX34* space,
                                          float momentum, const EmitterInheritSetting* inherit, Particle* reference,
                                          u16 remainingCalcs) {
    Particle* particle = emitter->effect->system->GetMemoryManager()->AllocParticle();
    if (particle == NULL) {
        return NULL;
    }
    if (!particle->Initialize(life, position, velocity, this, space, momentum, inherit, reference)) {
        return NULL;
    }

    particle->remainingCalcs += remainingCalcs;
    activityList.ToActive(particle);
    particle->lifeStatus = LIFE_ACTIVE;
    return particle;
}

void ParticleManager::Calc() {
    Particle* first = static_cast<Particle*>(ut::List_GetNext(&activityList.active, lastCalculated));
    if (first == NULL) {
        return;
    }
    Particle* particle = first;

    if (emitter->effect->callbacks.previousParticleCalc != NULL) {
        emitter->effect->callbacks.previousParticleCalc(this, &activityList.active, first);
    }

    math::MTX34 localToGlobal;
    CalcGlobalMtx(&localToGlobal);
    math::MTX34 globalToLocal;
    math::MTX34Inv(&globalToLocal, &localToGlobal);
    math::MTX34 emitterToGlobal;
    emitter->CalcGlobalMtx(&emitterToGlobal);

    math::VEC3 axes((emitterToGlobal.m[0][0] + emitterToGlobal.m[0][1]) + emitterToGlobal.m[0][2],
                    (emitterToGlobal.m[1][0] + emitterToGlobal.m[1][1]) + emitterToGlobal.m[1][2],
                    (emitterToGlobal.m[2][0] + emitterToGlobal.m[2][1]) + emitterToGlobal.m[2][2]);
    float emitterScale = 0.57735026f * math::VEC3Len(&axes);

    math::MTX34 emitterToLocal;
    math::MTX34Mult(&emitterToLocal, &globalToLocal, &emitterToGlobal);
    math::MTX34 localToEmitter;
    math::MTX34Inv(&localToEmitter, &emitterToLocal);

    // The same ones, for directions
    math::MTX34 globalToLocalDirection = globalToLocal;
    globalToLocalDirection.m[0][3] = 0.0f;
    globalToLocalDirection.m[1][3] = 0.0f;
    globalToLocalDirection.m[2][3] = 0.0f;
    math::MTX34 localToGlobalDirection;
    math::MTX34Inv(&localToGlobalDirection, &globalToLocalDirection);
    math::MTX34 localToEmitterDirection = localToEmitter;
    localToEmitterDirection.m[0][3] = 0.0f;
    localToEmitterDirection.m[1][3] = 0.0f;
    localToEmitterDirection.m[2][3] = 0.0f;
    math::MTX34 emitterToLocalDirection = emitterToLocal;
    emitterToLocalDirection.m[0][3] = 0.0f;
    emitterToLocalDirection.m[1][3] = 0.0f;
    emitterToLocalDirection.m[2][3] = 0.0f;

    Particle* next;
    for (; particle != NULL; particle = next) {
        next = NEXT_PARTICLE(particle);

        if (particle->lifeStatus != LIFE_ACTIVE) {
            continue;
        }
        if (particle->evaluateStatus != EVALUATE_WAIT) {
            continue;
        }
        particle->evaluateStatus = EVALUATE_DONE;
        if (particle->remainingCalcs != 0) {
            emitter->effect->SetFlagExistCalcRemain(true);
        }

        math::VEC3 previousPosition = particle->parameter.position;
        math::VEC3 previousVelocity = particle->parameter.velocity;
        math::VEC3 previousDirection;
        particle->GetMoveDir(&previousDirection);
        particle->parameter.previousPosition = particle->parameter.position;

        if (particle->life <= particle->tick) {
            RetireParticle(particle);
            continue;
        }

        math::VEC3 velocityChange(0.0f, 0.0f, 0.0f);
        math::VEC3 positionChange(0.0f, 0.0f, 0.0f);
        BOOL hasPostField = false;
        PostFieldTransform postTransform;
        u16 i;
        PostFieldInfo* postField;
        EmitterResource* postResource = NULL;

        for (i = particle->tick == 0 ? 0 : resource->GetParticleStartTrackCount(); i < resource->GetParticleTrackCount();
             i++) {
            u8* track = resource->GetParticleTrack(i);
            CurveHeader* header = reinterpret_cast<CurveHeader*>(track);
            if (header->processFlags & CurveHeader::PROCESS_STOP) {
                continue;
            }

            u32 tick;
            u32 life;
            u16 seed;
            if (header->processFlags & CurveHeader::PROCESS_TIMING) {
                // With the time of the emitter
                Emitter* emitter = particle->manager->emitter;
                tick = emitter->tick;
                if (emitter->parameter.commonFlags & EmitterDesc::INFINITE_LIFE) {
                    life = 0xFFFFFFFF;
                } else {
                    life = emitter->parameter.life;
                }
                seed = emitter->randomSeed;
            } else {
                tick = particle->tick;
                life = particle->life;
                seed = particle->randomSeed;
            }

            if (static_cast<u8>(header->magic + 0x55) > 1) { // Not one of the two
                continue;
            }

            const u8 target = header->target;
            switch (header->type) {
            case CURVE_TYPE_TEXTURE:
                AnimCurveExecuteTexture(track, particle, tick, seed, life);
                break;
            case CURVE_TYPE_CHILD:
                AnimCurveExecuteChild(track, particle, tick, seed, life);
                break;
            case CURVE_TYPE_ROTATION:
                AnimCurveExecuteRotate(track, &particle->parameter.rotation.x, tick, seed, life);
                break;
            case CURVE_TYPE_U8:
                AnimCurveExecuteU8(track, reinterpret_cast<u8*>(&particle->parameter) + target, tick, seed, life);
                break;
            case CURVE_TYPE_FLOAT:
                AnimCurveExecuteF32(track,
                                    reinterpret_cast<float*>(reinterpret_cast<u8*>(&particle->parameter) + target),
                                    tick, seed, life);
                break;

            case CURVE_TYPE_FIELD: {
                Field field;
                memcpy(&field,
                       track + header->keyTableSize + sizeof(CurveHeader) + header->rangeTableSize +
                           header->randomTableSize + header->nameTableSize,
                       sizeof(field));
                if (header->keyTableSize != 0) {
                    AnimCurveExecuteF32(track, &field.power, tick, seed, life);
                }

                math::VEC3 position;
                if (target == Field::SPIN || static_cast<u8>(target + 0xFE) <= 2) { // Or MAGNET, NEWTON and VORTEX
                    position = CalcFieldPosition(field.space == Field::SPACE_EMITTER, &localToEmitter, &localToGlobal,
                                                 &emitterToGlobal, &previousPosition);
                }

                math::VEC3 change(0.0f, 0.0f, 0.0f);
                switch (target) {
                case Field::SPEED:
                    CalcFieldSpeed(&change, &field, &previousVelocity);
                    break;
                case Field::GRAVITY:
                    CalcFieldGravity(&change, &field);
                    break;
                case Field::RANDOM:
                    CalcFieldRandom(&change, &field, header, particle, tick, seed, &previousVelocity,
                                    &previousDirection, &localToEmitterDirection);
                    break;
                case Field::SPIN:
                    CalcFieldSpin(&change, &field, &position);
                    break;
                case Field::MAGNET:
                    CalcFieldMagnet(&change, &field, &position);
                    break;
                case Field::NEWTON:
                    CalcFieldNewton(&change, &field, &position);
                    break;
                case Field::VORTEX:
                    CalcFieldVortex(&change, &field, &position);
                    break;
                case Field::TAIL:
                    if (__fpclassifyf(emitter->previousGlobalTranslation.x) != FP_NAN) {
                        math::MTX34 mtx;
                        emitter->CalcGlobalMtx(&mtx);
                        math::VEC3 origin(mtx.m[0][3], mtx.m[1][3], mtx.m[2][3]);
                        math::VEC3Sub(&change, &origin, &emitter->previousGlobalTranslation);
                        math::VEC3Scale(&change, &change, field.power);
                    }
                    break;
                }

                switch (field.space) {
                case Field::SPACE_EMITTER:
                    math::VEC3Transform(&change, &emitterToLocalDirection, &change);
                    break;
                case Field::SPACE_GLOBAL:
                    math::VEC3Transform(&change, &globalToLocalDirection, &change);
                    break;
                case Field::SPACE_GLOBAL_SCALED:
                    change *= emitterScale;
                    math::VEC3Transform(&change, &globalToLocalDirection, &change);
                    break;
                }

                switch (field.output) {
                case Field::OUTPUT_VELOCITY:
                    velocityChange += change;
                    break;
                case Field::OUTPUT_POSITION:
                    positionChange += change;
                    break;
                }
                break;
            }

            case CURVE_TYPE_POST_FIELD:
                if (header->infoTableSize != 0) {
                    CurveOffset nameSize;
                    CurveOffset rangeSize;
                    CurveOffset randomSize;
                    CurveNameTable* names = GetPostFieldNames(header, rangeSize, randomSize);
                    GetPostFieldNameSize(header, nameSize);
                    postField = reinterpret_cast<PostFieldInfo*>(reinterpret_cast<u8*>(names) + nameSize);
                    memcpy(&postTransform, postField, sizeof(postTransform));
                    if (header->nameTableSize > 4) {
                        postResource = reinterpret_cast<EmitterResource*>(names->pointers[postField->effectIndex]);
                    }
                }
                if (header->keyTableSize != 0) {
                    AnimCurveExecuteF32(track, reinterpret_cast<float*>(reinterpret_cast<u8*>(&postTransform) + target),
                                        tick, seed, life);
                }
                hasPostField = true;
                break;
            }
        }

        if (hasPostField) {
            math::VEC3 velocity = particle->parameter.velocity;
            velocity += velocityChange;
            bool isKilled = false;
            int hasMoved =
                CalcPostFieldParticle(particle, &postTransform, postField, postResource, &emitterToGlobal,
                                      &globalToLocal, &previousPosition, positionChange, &velocity, &isKilled);
            if (isKilled) {
                RetireParticle(particle);
                continue;
            }
            if (hasMoved) {
                particle->parameter.velocity = velocity;
                particle->AddPosition(&positionChange);
                particle->AddPosition(&particle->parameter.velocity);
            }

            // A box: what goes out from one side comes back from the other
            if (postField->wrapFlags & PostFieldInfo::WRAP) {
                math::MTX34 box;
                math::MTX34Identity(&box);
                MTX34ScaleNonZero(&box, &postField->wrapScale, &box);
                math::MTX34 rotation;
                PSMTX34RotXYZRad(&rotation, postField->wrapRotation.x, postField->wrapRotation.y,
                                 postField->wrapRotation.z);
                math::MTX34Mult(&box, &rotation, &box);
                math::MTX34Trans(&box, &postField->wrapTranslation, &box);
                if (postField->wrapFlags & PostFieldInfo::WRAP_FOLLOW_EMITTER) {
                    math::VEC3 origin(emitterToGlobal.m[0][3], emitterToGlobal.m[1][3], emitterToGlobal.m[2][3]);
                    math::MTX34Trans(&box, &origin, &box);
                }
                math::MTX34Mult(&box, &globalToLocal, &box);

                math::MTX34 inverse;
                math::MTX34Inv(&inverse, &box);
                math::VEC3 position;
                math::VEC3Transform(&position, &inverse, &particle->parameter.position);

                BOOL isOutside = false;
                if (position.x > 1.0f) {
                    position.x = math::FMod(1.0f + position.x, 2.0f) - 1.0f;
                    isOutside = true;
                } else if (position.x < -1.0f) {
                    position.x = 1.0f + math::FMod(position.x - 1.0f, 2.0f);
                    isOutside = true;
                }
                if (position.y > 1.0f) {
                    position.y = math::FMod(1.0f + position.y, 2.0f) - 1.0f;
                    isOutside = true;
                } else if (position.y < -1.0f) {
                    position.y = 1.0f + math::FMod(position.y - 1.0f, 2.0f);
                    isOutside = true;
                }
                if (position.z > 1.0f) {
                    position.z = math::FMod(1.0f + position.z, 2.0f) - 1.0f;
                    isOutside = true;
                } else if (position.z < -1.0f) {
                    position.z = 1.0f + math::FMod(position.z - 1.0f, 2.0f);
                    isOutside = true;
                }
                if (isOutside) {
                    math::VEC3Transform(&particle->parameter.position, &box, &position);
                }
            }
        } else {
            particle->parameter.velocity += velocityChange;
            particle->AddPosition(&positionChange);
            particle->AddPosition(&particle->parameter.velocity);
        }
        particle->tick++;
    }

    lastCalculated = static_cast<Particle*>(ut::List_GetLast(&activityList.active));
    if (emitter->effect->callbacks.postParticleCalc != NULL) {
        emitter->effect->callbacks.postParticleCalc(this, &activityList.active, first);
    }
}

void ParticleManager::Draw(const DrawInfo& info) {
    const EmitterDesc* desc = resource->GetEmitterDesc();
    if ((desc->drawSetting.flags & EmitterDrawSetting::HIDDEN) ||
        (emitter->parameter.commonFlags & EmitterDesc::DISABLE_DRAW)) {
        return;
    }

    DrawInfo managerInfo(info);
    float depthOffset = desc->drawSetting.depthOffset;
    if (depthOffset != 0.0f) {
        math::MTX34 mtx;
        emitter->CalcGlobalMtx(&mtx);
        math::VEC3 position(mtx.m[0][3], mtx.m[1][3], mtx.m[2][3]);
        managerInfo.SetZOffset(depthOffset, position);
    }
    drawStrategy->Draw(managerInfo, this);
}

math::MTX34* ParticleManager::CalcGlobalMtx(math::MTX34* result) {
    if (isMtxDirty) {
        math::MTX34 original;
        emitter->CalcGlobalMtx(&original);
        emitter->RestructMatrix(&mtx, &original, flags & INHERIT_SCALE, flags & INHERIT_ROTATION, inheritTranslation,
                                flags & INHERIT_PIVOT);
        isMtxDirty = false;
    }
    *result = mtx;
    return result;
}

void ParticleManager::BeginCalc(bool remainingOnly) {
    lastCalculated = NULL;

    Particle* particle = static_cast<Particle*>(activityList.active.first);
    for (; particle != NULL; particle = NEXT_PARTICLE(particle)) {
        if (!remainingOnly || particle->remainingCalcs != 0) {
            if (particle->remainingCalcs != 0) {
                particle->remainingCalcs--;
            }
            if (particle->GetLifeStatus() == LIFE_ACTIVE && particle->evaluateStatus == EVALUATE_DONE) {
                particle->evaluateStatus = EVALUATE_WAIT;
            }
        }
    }
}

void ParticleManager::EndCalc() {
    Particle* particle = static_cast<Particle*>(activityList.active.first);
    for (; particle != NULL; particle = NEXT_PARTICLE(particle)) {
        if (particle->GetLifeStatus() == LIFE_ACTIVE && particle->evaluateStatus == EVALUATE_SKIP) {
            particle->evaluateStatus = EVALUATE_DONE;
        }
    }
}

void ParticleManager::BeginDraw() {
    math::MTX34 emitterMtx;
    math::MTX34 managerMtx;
    emitter->CalcGlobalMtx(&emitterMtx);
    CalcGlobalMtx(&managerMtx);
    math::MTX34Inv(&emitterMtx, &emitterMtx);
    math::MTX34Mult(&smDrawMtxPMtoEM, &emitterMtx, &managerMtx);
}

const math::MTX34* ParticleManager::Draw_GetMtxPMtoEM() const {
    return &smDrawMtxPMtoEM;
}

void ParticleManager::EndDraw() {}

// The light of the library, without the one of the hardware
void ParticleManager::Draw_ModifyColor(Particle* particle, GXColor* primary, GXColor* secondary) {
    switch (modifier.light.type) {
    case Lighting::TYPE_AMBIENT:
        primary->r = (primary->r * modifier.light.ambient.r + 128) >> 8;
        primary->g = (primary->g * modifier.light.ambient.g + 128) >> 8;
        primary->b = (primary->b * modifier.light.ambient.b + 128) >> 8;
        primary->a = (primary->a * modifier.light.ambient.a + 128) >> 8;
        secondary->r = (secondary->r * modifier.light.ambient.r + 128) >> 8;
        secondary->g = (secondary->g * modifier.light.ambient.g + 128) >> 8;
        secondary->b = (secondary->b * modifier.light.ambient.b + 128) >> 8;
        secondary->a = (secondary->a * modifier.light.ambient.a + 128) >> 8;
        break;

    case Lighting::TYPE_POINT:
        if (modifier.light.radius < EF_EPSILON) {
            primary->r = (primary->r * modifier.light.ambient.r + 128) >> 8;
            primary->g = (primary->g * modifier.light.ambient.g + 128) >> 8;
            primary->b = (primary->b * modifier.light.ambient.b + 128) >> 8;
            primary->a = (primary->a * modifier.light.ambient.a + 128) >> 8;
            secondary->r = (secondary->r * modifier.light.ambient.r + 128) >> 8;
            secondary->g = (secondary->g * modifier.light.ambient.g + 128) >> 8;
            secondary->b = (secondary->b * modifier.light.ambient.b + 128) >> 8;
            secondary->a = (secondary->a * modifier.light.ambient.a + 128) >> 8;
        } else {
            const math::MTX34* toEmitter = Draw_GetMtxPMtoEM();
            math::VEC3 position;
            math::VEC3Transform(&position, toEmitter, &particle->parameter.position);
            math::VEC3Sub(&position, &position, &modifier.light.position);
            float distance = math::VEC3Len(&position);

            if (distance > modifier.light.radius) {
                primary->r = (primary->r * modifier.light.ambient.r + 128) >> 8;
                primary->g = (primary->g * modifier.light.ambient.g + 128) >> 8;
                primary->b = (primary->b * modifier.light.ambient.b + 128) >> 8;
                primary->a = (primary->a * modifier.light.ambient.a + 128) >> 8;
                secondary->r = (secondary->r * modifier.light.ambient.r + 128) >> 8;
                secondary->g = (secondary->g * modifier.light.ambient.g + 128) >> 8;
                secondary->b = (secondary->b * modifier.light.ambient.b + 128) >> 8;
                secondary->a = (secondary->a * modifier.light.ambient.a + 128) >> 8;
            } else {
                // From the diffuse color in the center to the ambient one
                s32 ratio = (256 * distance) / modifier.light.radius;
                u16 red = modifier.light.diffuse.r * 256 +
                          ratio * (modifier.light.ambient.r - modifier.light.diffuse.r);
                u16 green = modifier.light.diffuse.g * 256 +
                            ratio * (modifier.light.ambient.g - modifier.light.diffuse.g);
                u16 blue = modifier.light.diffuse.b * 256 +
                           ratio * (modifier.light.ambient.b - modifier.light.diffuse.b);
                u16 alpha = modifier.light.diffuse.a * 256 +
                            ratio * (modifier.light.ambient.a - modifier.light.diffuse.a);
                primary->r = (primary->r * red + 128) >> 16;
                primary->g = (primary->g * green + 128) >> 16;
                primary->b = (primary->b * blue + 128) >> 16;
                primary->a = (primary->a * alpha + 128) >> 16;
                secondary->r = (secondary->r * red + 128) >> 16;
                secondary->g = (secondary->g * green + 128) >> 16;
                secondary->b = (secondary->b * blue + 128) >> 16;
                secondary->a = (secondary->a * alpha + 128) >> 16;
            }
        }
        break;

    default:
        break;
    }
}

} // namespace ef
} // namespace nw4r
