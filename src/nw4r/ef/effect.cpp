#include <stddef.h>

#include "nw4r/ef.h"

namespace nw4r {
namespace ef {

// An emitter that turns to the camera
#define IS_BILLBOARD(emitter)                                                                                          \
    (((emitter)->parameter.emitFlags & EmitterDesc::EMIT_BILLBOARD) ||                                                 \
     ((emitter)->parameter.emitFlags & EmitterDesc::EMIT_BILLBOARD_Y))

Effect::Effect() : activityList(offsetof(Emitter, activityLink)) {
    ut::List_Init(&particleManagers, offsetof(ParticleManager, drawOrderLink));
}

Effect::~Effect() {
    RetireEmitterAll();
}

bool Effect::Initialize(EffectSystem* system, EmitterResource* resource, u16 remainingCalcs) {
    ReferencedObject::Initialize();
    activityList.Initialize();

    drawOrder = system->drawOrder;
    math::MTX34Identity(&rootMtx);
    this->system = system;
    callbacks.previousEmission = NULL;
    callbacks.previousParticleCalc = NULL;
    callbacks.postParticleCalc = NULL;
    flags = 0;
    velocity.x = 0.0f;
    velocity.y = 0.0f;
    velocity.z = 0.0f;

    Emitter* emitter = system->GetMemoryManager()->AllocEmitter();
    if (emitter == NULL) {
        return false;
    }
    if (!emitter->Initialize(this, resource, 128)) {
        system->GetMemoryManager()->FreeEmitter(emitter);
        return false;
    }

    activityList.ToActive(emitter);
    emitter->lifeStatus = LIFE_ACTIVE;
    emitter->remainingCalcs += remainingCalcs;
    return true;
}

void Effect::SendClosing() {
    system->Closing(this);
}

void Effect::DestroyFunc() {
    RetireEmitterAll();
}

bool Effect::Closing(Emitter* emitter) {
    if (emitter->parent != NULL) {
        emitter->parent->UnRef();
    }
    if (emitter->referenceParticle != NULL) {
        emitter->referenceParticle->UnRef();
        emitter->referenceParticle = NULL;
    }
    emitter->effect->UnRef();
    activityList.ToClosing(emitter);
    emitter->lifeStatus = LIFE_CLOSING;
    return true;
}

Emitter* Effect::CreateEmitter(EmitterResource* resource, u8 weight, u16 remainingCalcs) {
    if (!(resource->GetEmitterDesc()->commonFlags & EmitterDesc::RELOCATED)) {
        return NULL;
    }

    Emitter* emitter = system->GetMemoryManager()->AllocEmitter();
    if (emitter == NULL) {
        return NULL;
    }
    if (!emitter->Initialize(this, resource, weight)) {
        system->GetMemoryManager()->FreeEmitter(emitter);
        return NULL;
    }

    activityList.ToActive(emitter);
    emitter->lifeStatus = LIFE_ACTIVE;
    emitter->remainingCalcs += remainingCalcs;
    return emitter;
}

u32 Effect::RetireEmitter(Emitter* emitter) {
    if (emitter->lifeStatus != LIFE_ACTIVE) {
        return 0;
    }
    activityList.ToWait(emitter);
    emitter->Destroy();
    return 1;
}

u32 Effect::RetireEmitterAll() {
    u32 result = 0;
    void* emitters[MAX_OBJECTS];
    u16 count = UtlistToArray(&activityList.active, emitters, UtlistSize(&activityList.active));
    for (u16 i = 0; i < count; i++) {
        Emitter* emitter = static_cast<Emitter*>(emitters[i]);
        if (emitter->lifeStatus == LIFE_ACTIVE) {
            result += RetireEmitter(emitter);
        }
    }
    return result;
}

u32 Effect::RetireParticleAll() {
    u32 result = 0;
    void* emitters[MAX_OBJECTS];
    u16 count = UtlistToArray(&activityList.active, emitters, UtlistSize(&activityList.active));
    for (u16 i = 0; i < count; i++) {
        result += static_cast<Emitter*>(emitters[i])->RetireParticleAll();
    }
    return result;
}

void Effect::Calc(u32 calcFlags) {
    if (calcFlags & CALC_ONLY_BILLBOARD) {
        Emitter* emitter = NULL;
        while ((emitter = static_cast<Emitter*>(ut::List_GetNext(&activityList.active, emitter))) != NULL) {
            if (emitter->lifeStatus == LIFE_ACTIVE || emitter->lifeStatus == LIFE_WAIT) {
                if (!IS_BILLBOARD(emitter)) {
                    continue;
                }
                emitter->CalcBillboard();
            }
        }
        return;
    }

    if (GetFlagDisableCalc()) {
        return;
    }

    if (!(calcFlags & CALC_SKIP_PREPARE)) {
        Emitter* emitter = NULL;
        while ((emitter = static_cast<Emitter*>(ut::List_GetNext(&activityList.active, emitter))) != NULL) {
            if (emitter->lifeStatus == LIFE_ACTIVE || emitter->lifeStatus == LIFE_WAIT) {
                if (emitter->evaluateStatus == EVALUATE_DONE) {
                    emitter->evaluateStatus = EVALUATE_WAIT;
                }
            }
            emitter->previousGlobalTranslation = emitter->globalTranslation;

            ParticleManager* manager = NULL;
            while ((manager = static_cast<ParticleManager*>(
                        ut::List_GetNext(&emitter->activityList.active, manager))) != NULL) {
                manager->BeginCalc(false);
            }
        }
    }

    // Once more for each past frame that the new objects must run
    SetFlagExistCalcRemain(true);
    while (GetFlagExistCalcRemain()) {
        void* emitters[MAX_OBJECTS];
        SetFlagExistCalcRemain(false);

        // Once more when there are new objects
        while (true) {
            {
                u16 count = UtlistToArray(&activityList.active, emitters, UtlistSize(&activityList.active));
                for (u16 i = 0; i < count; i++) {
                    static_cast<Emitter*>(emitters[i])->CalcEmitter();
                }
            }

            {
                Emitter* emitter = NULL;
                while ((emitter = static_cast<Emitter*>(ut::List_GetNext(&activityList.active, emitter))) != NULL) {
                    if (emitter->lifeStatus == LIFE_ACTIVE || emitter->lifeStatus == LIFE_WAIT) {
                        if (!IS_BILLBOARD(emitter)) {
                            continue;
                        }
                        emitter->CalcBillboard();
                    }
                }
            }

            {
                u16 count = UtlistToArray(&activityList.active, emitters, UtlistSize(&activityList.active));
                for (u16 i = 0; i < count; i++) {
                    Emitter* emitter = static_cast<Emitter*>(emitters[i]);
                    if (emitter->evaluateStatus == EVALUATE_WAIT) {
                        emitter->tick++;
                    }
                    emitter->CalcParticle();
                    if (emitter->evaluateStatus == EVALUATE_WAIT) {
                        emitter->tick--;
                    }
                }
            }

            {
                u16 count = UtlistToArray(&activityList.active, emitters, UtlistSize(&activityList.active));
                for (u16 i = 0; i < count; i++) {
                    static_cast<Emitter*>(emitters[i])->CalcEmission();
                }
            }

            {
                u16 count = UtlistToArray(&activityList.active, emitters, UtlistSize(&activityList.active));
                for (u16 i = 0; i < count; i++) {
                    static_cast<Emitter*>(emitters[i])->CalcParticle();
                }
            }

            if (system->creationQueue.IsEmpty()) {
                break;
            }
            system->creationQueue.Execute();
        }

        if (GetFlagExistCalcRemain()) {
            Emitter* emitter = NULL;
            while ((emitter = static_cast<Emitter*>(ut::List_GetNext(&activityList.active, emitter))) != NULL) {
                if (emitter->lifeStatus == LIFE_ACTIVE && emitter->remainingCalcs != 0) {
                    if (emitter->remainingCalcs != 0) {
                        emitter->remainingCalcs--;
                    }
                    if (emitter->evaluateStatus == EVALUATE_DONE) {
                        emitter->evaluateStatus = EVALUATE_WAIT;
                    }
                }

                ParticleManager* manager = NULL;
                while ((manager = static_cast<ParticleManager*>(
                            ut::List_GetNext(&emitter->activityList.active, manager))) != NULL) {
                    manager->BeginCalc(true);
                }
            }
        }
    }

    Emitter* emitter = NULL;
    while ((emitter = static_cast<Emitter*>(ut::List_GetNext(&activityList.active, emitter))) != NULL) {
        if (emitter->lifeStatus == LIFE_ACTIVE || emitter->lifeStatus == LIFE_WAIT) {
            if (emitter->evaluateStatus == EVALUATE_SKIP) {
                emitter->evaluateStatus = EVALUATE_DONE;
            }
        }

        ParticleManager* manager = NULL;
        while ((manager = static_cast<ParticleManager*>(ut::List_GetNext(&emitter->activityList.active, manager))) !=
               NULL) {
            manager->EndCalc();
        }

        math::MTX34 mtx;
        emitter->CalcGlobalMtx(&mtx);
        emitter->globalTranslation.x = mtx.m[0][3];
        emitter->globalTranslation.y = mtx.m[1][3];
        emitter->globalTranslation.z = mtx.m[2][3];
    }
}

void Effect::Draw(const DrawInfo& info) {
    if (GetFlagDisableDraw()) {
        return;
    }
    drawOrder->Draw(this, info);
}

Emitter* Effect::GetFirstEmitter() {
    return static_cast<Emitter*>(activityList.active.first);
}

void Effect::SetRootMtx(const math::MTX34& mtx) {
    math::MTX34Copy(&rootMtx, &mtx);

    Emitter* emitter = NULL;
    while ((emitter = static_cast<Emitter*>(ut::List_GetNext(&activityList.active, emitter))) != NULL) {
        if (emitter->parent == NULL) {
            emitter->SetMtxDirty();
        }
    }
}

} // namespace ef
} // namespace nw4r
