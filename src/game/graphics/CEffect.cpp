#include "game/graphics/CEffect.h"

#include <new>
#include <string.h>
#include <vector>

#include "game/core/Math.h"
#include "game/core/Memory.h"
#include "game/core/Random.h"
#include "game/graphics/EffectGroupID.h"
#include "game/world/BModelObj.h"
#include "game/world/BWorld.h"

namespace {

inline bool StartsWith(const char* text, const char* prefix, size_t length) {
    return strncmp(text, prefix, length) == 0;
}

// An emitter that gives the parameters of the effect to the ones that it creates
class EmitterWithParam : public nw4r::ef::Emitter {
public:
    EmitterWithParam() {
        param.info = NULL;
        param.isCustom = false;
    }

    virtual bool Initialize(nw4r::ef::Effect* effect, nw4r::ef::EmitterResource* resource, u8 weight) {
        bool result = nw4r::ef::Emitter::Initialize(effect, resource, weight);
        param.info = NULL;
        param.isCustom = false;
        return result;
    }

    virtual nw4r::ef::Emitter* CreateEmitter(nw4r::ef::EmitterResource* resource,
                                             nw4r::ef::EmitterInheritSetting* inherit, nw4r::ef::Particle* particle,
                                             u16 remainingCalcs, nw4r::math::VEC3* translation) {
        nw4r::ef::Emitter* emitter =
            nw4r::ef::Emitter::CreateEmitter(resource, inherit, particle, remainingCalcs, translation);
        if (emitter != NULL && param.isCustom) {
            switch (param.info->shape) {
            case CEffect::SHAPE_SHOT:
                SetUpShot(emitter);
                break;
            case CEffect::SHAPE_FAN:
                SetUpFan(emitter);
                break;
            }
        }
        return emitter;
    }

    // The emitter "main" has the particles that move, and "sub" the ones at the end of the way

    void SetUpShot(nw4r::ef::Emitter* emitter) {
        if (emitter->resource->GetEmitterDesc()->GetFormType() != nw4r::ef::EMIT_FORM_CUBE) {
            return;
        }

        nw4r::math::VEC3 scale(static_cast<const nw4r::math::_VEC3&>(emitter->parameter.scale));
        const char* name = emitter->resource->name;
        if (StartsWith(name, "main", 4)) {
            float halfSpread = param.emitter.spread;
            halfSpread *= 0.5f;
            emitter->parameter.formParameters[0] = halfSpread / scale.x;
            emitter->parameter.translation = nw4r::math::VEC3(0.0f, 0.0f, 0.0f);
            emitter->SetMtxDirty();
            emitter->parameter.directionDiffusion = 0.0f;
            emitter->parameter.speedDirection = param.emitter.size / scale.x;
            emitter->waitTime = 1;
            emitter->parameter.life = param.emitter.emitFrames;
            static_cast<EmitterWithParam*>(emitter)->param = param;
        } else if (StartsWith(name, "sub", 3)) {
            emitter->waitTime = param.emitter.lifeFrames + 1;
            float spread = param.emitter.spread;
            float halfSpread = spread;
            halfSpread *= 0.5f;
            emitter->parameter.formParameters[0] = halfSpread / scale.x;
            emitter->parameter.translation =
                nw4r::math::VEC3(0.0f, 0.0f, param.emitter.size * param.emitter.lifeFrames);
            emitter->SetMtxDirty();
        }
    }

    void SetUpFan(nw4r::ef::Emitter* emitter) {
        if (emitter->resource->GetEmitterDesc()->GetFormType() != nw4r::ef::EMIT_FORM_CYLINDER) {
            return;
        }

        float start = -param.emitter.spread;
        start *= 0.5f;
        emitter->parameter.formParameters[2] = EF_PI + start;
        float end = param.emitter.spread;
        end *= 0.5f;
        emitter->parameter.formParameters[3] = EF_PI + end;
        nw4r::math::VEC3 scale(static_cast<const nw4r::math::_VEC3&>(emitter->parameter.scale));
        emitter->parameter.translation = nw4r::math::VEC3(0.0f, 0.0f, 0.0f);
        emitter->SetMtxDirty();

        const char* name = emitter->resource->name;
        if (StartsWith(name, "main", 4)) {
            emitter->parameter.formParameters[0] = emitter->parameter.formParameters[5] = 0.01f;
            emitter->parameter.speedFromOrigin = param.emitter.size / scale.x;
            emitter->waitTime = 1;
            emitter->parameter.life = param.emitter.emitFrames;
            static_cast<EmitterWithParam*>(emitter)->param = param;
        } else if (StartsWith(name, "sub", 3)) {
            emitter->waitTime = param.emitter.lifeFrames + 1;
            float radius = param.emitter.size * param.emitter.lifeFrames;
            emitter->parameter.formParameters[0] = radius / scale.x;
            emitter->parameter.formParameters[5] = radius / scale.z;
        }
    }

    EffectParam param;
};

void SetShotLife(nw4r::ef::Emitter* emitter, nw4r::ef::ParticleManager* manager, int* count, u32* flags,
                 float (*parameters)[nw4r::ef::FORM_PARAMETER_COUNT], u16* life, float* lifeRandom,
                 nw4r::math::MTX34* space);
void SetFanLife(nw4r::ef::Emitter* emitter, nw4r::ef::ParticleManager* manager, int* count, u32* flags,
                float (*parameters)[nw4r::ef::FORM_PARAMETER_COUNT], u16* life, float* lifeRandom,
                nw4r::math::MTX34* space);

// Where the emitter of a long fan is in each frame. X is a part of the angle.
const nw4r::math::_VEC3 sLongFanOffsets[] = {
    {0.5f, 0.7f, 0.3f},  {0.25f, 0.525f, 0.475f},  {0.0f, 0.35f, 0.65f}, {-0.25f, 0.175f, 0.825f}, {-0.5f, 0.0f, 1.0f},
    {-0.5f, 0.7f, 0.3f}, {-0.25f, 0.525f, 0.475f}, {0.0f, 0.35f, 0.65f}, {0.25f, 0.175f, 0.825f},  {0.5f, 0.0f, 1.0f},
};

std::tr1::shared_ptr<std::vector<bool> > sUsedGroups;
int sUsedGroupCount;

const u32 EFFECT_ALIGNMENT = 32;

inline u32 AlignSize(u32 size) {
    return (size + (EFFECT_ALIGNMENT - 1)) & ~(EFFECT_ALIGNMENT - 1);
}

} // namespace

namespace nw4r {
namespace ef {

// Takes an object from the list of its owner

inline void RemoveFromOwner(ParticleManager* manager) {
    manager->emitter->activityList.ToFree(manager);
}

inline void RemoveFromOwner(Emitter* emitter) {
    emitter->effect->activityList.ToFree(emitter);
}

inline void RemoveFromOwner(Effect* effect) {
    effect->system->activityLists[effect->group].ToFree(effect);
}

// The objects of one type. They all exist from the start, and the lists tell which ones are in use.
template <typename T> class MemoryManagerTmp {
private:
    T* objects_;
    ut::List freeList_;
    ut::List activeList_;
    u32 objectSize_;

public:
    MemoryManagerTmp(int count, T* objects) {
        ut::List_Init(&freeList_, 0);
        ut::List_Init(&activeList_, 0);
        objectSize_ = sizeof(T);
        objects_ = objects;

        for (u32 i = 0; i < count; i++) {
            objects[i].id = i;
            ut::List_Append(&freeList_, &objects[i]);
        }
    }

    // The low half of the number is the position, and the high one is for the old references
    virtual void UpdateObjectID(T* object);

    T* Alloc() {
        T* object = static_cast<T*>(ut::List_GetFirst(&freeList_));
        if (object == NULL) {
            return NULL;
        }
        UpdateObjectID(object);
        ut::List_Remove(&freeList_, object);
        ut::List_Append(&activeList_, object);
        return object;
    }

    void Free(void* object) {
        ut::List_Remove(&activeList_, object);
        ut::List_Append(&freeList_, object);
    }

    void GarbageCollection() {
        T* object = static_cast<T*>(ut::List_GetFirst(&activeList_));
        if (object == NULL) {
            return;
        }
        T* next = static_cast<T*>(ut::List_GetNext(&activeList_, object));
        while (object != NULL) {
            if (object->GetLifeStatus() == ReferencedObject::LIFE_CLOSING && object->referenceCount == 0) {
                RemoveFromOwner(object);
                Free(object);
            }
            object = next;
            next = static_cast<T*>(ut::List_GetNext(&activeList_, next));
        }
    }

    u32 GetAllocCount() const { return activeList_.count + freeList_.count; }
    u32 GetActiveCount() const { return activeList_.count; }
    u32 GetFreeCount() const { return freeList_.count; }

    ut::List* GetFreeList() { return &freeList_; }
    ut::List* GetActiveList() { return &activeList_; }
};

template <> inline void MemoryManagerTmp<Effect>::UpdateObjectID(Effect* object) {
    object->id += 0x10000;
}

template <> inline void MemoryManagerTmp<EmitterWithParam>::UpdateObjectID(EmitterWithParam* object) {
    object->id += 0x10000;
}

template <> inline void MemoryManagerTmp<ParticleManager>::UpdateObjectID(ParticleManager* object) {
    object->id += 0x10000;
}

template <> inline void MemoryManagerTmp<Particle>::UpdateObjectID(Particle* object) {
    object->id += 0x10000;
}

// The memory of the library, with emitters that have parameters
class MemoryManager : public MemoryManagerBase {
public:
    MemoryManager(void* memory, u32 size, u16 effectCount, u16 emitterCount, u16 particleManagerCount,
                  u16 particleCount) {
        effectCount_ = effectCount;
        emitterCount_ = emitterCount;
        particleManagerCount_ = particleManagerCount;
        particleCount_ = particleCount;
        effects_ = NULL;
        emitters_ = NULL;
        particleManagers_ = NULL;
        particles_ = NULL;
        usedBlocks_ = NULL;
        unk34_ = NULL;
        firstBlock_ = NULL;
        heapEnd_ = static_cast<u8*>(memory) + size;
        heapStart_ = reinterpret_cast<u8*>(AlignSize(reinterpret_cast<u32>(memory)));

        freeBlocks_ = reinterpret_cast<Block*>(heapStart_);
        freeBlocks_->previous = NULL;
        freeBlocks_->next = NULL;
        freeBlocks_->before = NULL;
        freeBlocks_->after = NULL;
        freeBlocks_->isUsed = false;
        freeBlocks_->size = heapEnd_ - heapStart_ - AlignSize(sizeof(Block));
        firstBlock_ = freeBlocks_;
        usedBlocks_ = NULL;

        CreateObjects();
    }

    virtual ~MemoryManager() {}

    virtual void GarbageCollection() {
        ParticleManager* manager = static_cast<ParticleManager*>(ut::List_GetFirst(particleManagers_->GetActiveList()));
        while (manager != NULL) {
            ParticleManager* nextManager =
                static_cast<ParticleManager*>(ut::List_GetNext(particleManagers_->GetActiveList(), manager));
            Particle* particle = static_cast<Particle*>(manager->activityList.closing.first);
            while (particle != NULL) {
                Particle* nextParticle = static_cast<Particle*>(
                    reinterpret_cast<ut::Link*>(reinterpret_cast<u8*>(particle) + manager->activityList.closing.offset)
                        ->next);
                particle->manager->activityList.ToFree(particle);
                ut::List_Remove(particles_->GetActiveList(), particle);
                ut::List_Append(particles_->GetFreeList(), particle);
                particle = nextParticle;
            }
            manager = nextManager;
        }

        if (particleManagers_ != NULL) {
            particleManagers_->GarbageCollection();
        }
        if (emitters_ != NULL) {
            emitters_->GarbageCollection();
        }
        if (effects_ != NULL) {
            effects_->GarbageCollection();
        }
    }

#define OBJECT_FUNCTIONS(Type, pool)                                                                                   \
    virtual Type* Alloc##Type() {                                                                                      \
        if (pool == NULL) {                                                                                            \
            return NULL;                                                                                               \
        }                                                                                                              \
        return pool->Alloc();                                                                                          \
    }                                                                                                                  \
    virtual void Free##Type(void* object) {                                                                            \
        if (pool != NULL) {                                                                                            \
            pool->Free(object);                                                                                        \
        }                                                                                                              \
    }                                                                                                                  \
    virtual u32 GetNumAlloc##Type() const { return pool == NULL ? 0 : pool->GetAllocCount(); }                         \
    virtual u32 GetNumActive##Type() const { return pool == NULL ? 0 : pool->GetActiveCount(); }                       \
    virtual u32 GetNumFree##Type() const { return pool == NULL ? 0 : pool->GetFreeCount(); }

    OBJECT_FUNCTIONS(Effect, effects_)
    OBJECT_FUNCTIONS(Emitter, emitters_)
    OBJECT_FUNCTIONS(ParticleManager, particleManagers_)
    OBJECT_FUNCTIONS(Particle, particles_)

#undef OBJECT_FUNCTIONS

    virtual void* AllocHeap(u32 size) {
        u32 blockSize = AlignSize(size);

        for (Block* block = freeBlocks_; block != NULL; block = block->next) {
            if (block->size < blockSize) {
                continue;
            }

            if (block->size < blockSize + 2 * AlignSize(sizeof(Block))) {
                    if (block->previous != NULL) {
                    block->previous->next = block->next;
                } else {
                    freeBlocks_ = block->next;
                }
                if (block->next != NULL) {
                    block->next->previous = block->previous;
                }

                if (usedBlocks_ != NULL) {
                    usedBlocks_->previous = block;
                }
                block->next = usedBlocks_;
                block->previous = NULL;
                block->isUsed = true;
                usedBlocks_ = block;
            } else {
                // The rest is another free block
                Block* rest = reinterpret_cast<Block*>(reinterpret_cast<u8*>(block) + AlignSize(sizeof(Block)) +
                                                       blockSize);
                rest->previous = block->previous;
                rest->next = block->next;
                rest->size = block->size - blockSize - AlignSize(sizeof(Block));
                rest->isUsed = false;

                rest->after = block->after;
                if (block->after != NULL) {
                    block->after->before = rest;
                }
                rest->before = block;
                block->after = rest;

                if (block->previous != NULL) {
                    block->previous->next = rest;
                } else {
                    freeBlocks_ = rest;
                }
                if (block->next != NULL) {
                    rest->next->previous = rest;
                }

                if (usedBlocks_ != NULL) {
                    usedBlocks_->previous = block;
                }
                block->next = usedBlocks_;
                block->previous = NULL;
                block->size = blockSize;
                block->isUsed = true;
                usedBlocks_ = block;
            }

            return reinterpret_cast<u8*>(block) + AlignSize(sizeof(Block));
        }

        return NULL;
    }

    virtual void FreeHeap(void* memory) {
        Block* block = reinterpret_cast<Block*>(static_cast<u8*>(memory) - AlignSize(sizeof(Block)));

        if (block->previous != NULL) {
            block->previous->next = block->next;
        } else {
            usedBlocks_ = block->next;
        }
        if (block->next != NULL) {
            block->next->previous = block->previous;
        }

        // Joins it with the free blocks beside it
        Block* before = NULL;
        if (block->before != NULL && !block->before->isUsed) {
            before = block->before;
        }
        Block* after = NULL;
        if (block->after != NULL && !block->after->isUsed) {
            after = block->after;
        }

        if (before != NULL) {
            if (after != NULL) {
                if (after->previous != NULL) {
                    after->previous->next = after->next;
                } else {
                    freeBlocks_ = after->next;
                }
                if (after->next != NULL) {
                    after->next->previous = after->previous;
                }

                before->size += block->size + after->size + 2 * AlignSize(sizeof(Block));
                before->after = after->after;
                if (after->after != NULL) {
                    after->after->before = before;
                }
            } else {
                before->size += block->size + AlignSize(sizeof(Block));
                before->after = block->after;
                if (block->after != NULL) {
                    block->after->before = before;
                }
            }
        } else if (after != NULL) {
            if (after->previous != NULL) {
                after->previous->next = block;
            } else {
                freeBlocks_ = block;
            }
            if (after->next != NULL) {
                after->next->previous = block;
            }

            block->previous = after->previous;
            block->next = after->next;
            block->size += after->size + AlignSize(sizeof(Block));
            block->isUsed = false;
            block->after = after->after;
            if (after->after != NULL) {
                after->after->before = before; // An error of the original: it is always NULL
            }
        } else {
            if (freeBlocks_ != NULL) {
                freeBlocks_->previous = block;
            }
            block->next = freeBlocks_;
            block->previous = NULL;
            block->isUsed = false;
            freeBlocks_ = block;
        }
    }

private:
    struct Block {
        Block* previous; // In the list of the free blocks, or of the used ones
        Block* next;
        Block* before; // In the memory
        Block* after;
        u32 size; // Without this header
        bool isUsed;
    };

    void CreateObjects() { CreateObjectsNow(); }
    void CreateObjectsNow();

    int effectCount_;
    MemoryManagerTmp<Effect>* effects_;
    int emitterCount_;
    MemoryManagerTmp<EmitterWithParam>* emitters_;
    int particleManagerCount_;
    MemoryManagerTmp<ParticleManager>* particleManagers_;
    int particleCount_;
    MemoryManagerTmp<Particle>* particles_;
    u8* heapStart_;
    u8* heapEnd_;
    Block* usedBlocks_;
    Block* freeBlocks_;
    Block* unk34_;
    Block* firstBlock_;
};

inline void MemoryManager::CreateObjectsNow() {
    Effect* effects = NULL;
    if (effectCount_ > 0) {
        effects = new (AllocHeap(sizeof(Effect) * effectCount_ + EFFECT_ALIGNMENT)) Effect[effectCount_];
    }
    effects_ = new (AllocHeap(sizeof(MemoryManagerTmp<Effect>))) MemoryManagerTmp<Effect>(effectCount_, effects);

    EmitterWithParam* emitters = NULL;
    if (emitterCount_ > 0) {
        emitters = new (AllocHeap(sizeof(EmitterWithParam) * emitterCount_ + EFFECT_ALIGNMENT))
            EmitterWithParam[emitterCount_];
    }
    emitters_ = new (AllocHeap(sizeof(MemoryManagerTmp<EmitterWithParam>)))
        MemoryManagerTmp<EmitterWithParam>(emitterCount_, emitters);

    ParticleManager* particleManagers = NULL;
    if (particleManagerCount_ > 0) {
        particleManagers = new (AllocHeap(sizeof(ParticleManager) * particleManagerCount_ + EFFECT_ALIGNMENT))
            ParticleManager[particleManagerCount_];
    }
    particleManagers_ = new (AllocHeap(sizeof(MemoryManagerTmp<ParticleManager>)))
        MemoryManagerTmp<ParticleManager>(particleManagerCount_, particleManagers);

    Particle* particles = NULL;
    if (particleCount_ > 0) {
        particles = new (AllocHeap(sizeof(Particle) * particleCount_ + EFFECT_ALIGNMENT)) Particle[particleCount_];
    }
    particles_ =
        new (AllocHeap(sizeof(MemoryManagerTmp<Particle>))) MemoryManagerTmp<Particle>(particleCount_, particles);
}

} // namespace ef
} // namespace nw4r

static inline u32 GetMemorySize(u32 effectCount, u32 emitterCount, u32 particleManagerCount, u32 particleCount,
                                u32 groupCount) {
    return 0x220 + AlignSize(sizeof(nw4r::ef::Effect) * effectCount + EFFECT_ALIGNMENT) +
           AlignSize(sizeof(EmitterWithParam) * emitterCount + EFFECT_ALIGNMENT) +
           AlignSize(sizeof(nw4r::ef::ParticleManager) * particleManagerCount + EFFECT_ALIGNMENT) +
           AlignSize(sizeof(nw4r::ef::Particle) * particleCount + EFFECT_ALIGNMENT) +
           AlignSize(sizeof(nw4r::ef::ActivityList) * groupCount + EFFECT_ALIGNMENT);
}

void InitEffects(u32 effectCount, u16 emitterCount, u16 particleManagerCount, u32 particleCount, u32 groupCount) {
    u32 size = GetMemorySize(effectCount, emitterCount, particleManagerCount, particleCount, groupCount);
    void* memory = Memory::Alloc(size);
    nw4r::ef::EffectSystem::GetInstance()->SetMemoryManager(
        new nw4r::ef::MemoryManager(memory, size, effectCount, emitterCount, particleManagerCount, particleCount),
        groupCount);
}

void QuitEffects() {}

u32 AllocEffectGroupID() {
    nw4r::ef::EffectSystem* system = nw4r::ef::EffectSystem::GetInstance();
    if (sUsedGroupCount == 0) {
        sUsedGroups.reset(new std::vector<bool>(system->groupCount, false));
        (*sUsedGroups)[0] = true;
        sUsedGroupCount++;
        return 0;
    }

    for (u32 i = 0; i < sUsedGroups->size(); i++) {
        if (!(*sUsedGroups)[i]) {
            (*sUsedGroups)[i] = true;
            sUsedGroupCount++;
            return i;
        }
    }
    return NO_EFFECT_GROUP;
}

void FreeEffectGroupID(u32 id) {
    if (sUsedGroupCount == 0 || id >= sUsedGroups->size()) {
        return;
    }
    if ((*sUsedGroups)[id]) {
        (*sUsedGroups)[id] = false;
        if (--sUsedGroupCount == 0) {
            sUsedGroups.reset();
        }
    }
}

CEffect::CEffect() : flags_(0), world_(NULL), id_(0) {
    param_.info = NULL;
}

// The curves with these targets change formParameters[0], formParameters[4] and the translation
static const u8 CURVE_FORM_PARAMETER_0 = 0x2C;
static const u8 CURVE_FORM_PARAMETER_4 = 0x3C;
static const u8 CURVE_TRANSLATION = 0x70;

bool CEffect::Create(BWorld* world, const EffectParam& param) {
    param_ = param;
    world_ = world;
    u32 group = param_.info->usesCapture ? world->GetCaptureEffectGroup() : world->GetEffectGroup();

    while (true) {
        nw4r::ef::EffectSystem* system = nw4r::ef::EffectSystem::GetInstance();
        effect_ = system->CreateEffect(param_.info->name, group, 0);
        if (effect_.IsValid()) {
            break;
        }
        if (!world->FinishOldestEffect(false)) {
            flags_ |= FLAG_FINISHED;
            return false;
        }
        system->GetMemoryManager()->GarbageCollection();
    }

    if (std::tr1::shared_ptr<BWorldObj> object = LockInWorld(object_)) {
        flags_ |= FLAG_HAS_OBJECT;
    }
    if (std::tr1::shared_ptr<BWorldObj> target = LockInWorld(target_)) {
        flags_ |= FLAG_HAS_TARGET;
    }

    if (param_.isCustom) {
        param_.isCustom = false;
        nw4r::ef::Emitter* emitter = effect_.GetPtr()->GetFirstEmitter();
        if (emitter != NULL) {
            nw4r::ef::EmitterResource* resource = emitter->resource;

            switch (param_.info->shape) {
            case SHAPE_LINE:
                if (resource->GetEmitterDesc()->GetFormType() == nw4r::ef::EMIT_FORM_DISC) {
                    for (u16 i = resource->GetEmitterStartTrackCount(); i < resource->GetEmitterTrackCount(); i++) {
                        nw4r::ef::CurveHeader* curve =
                            reinterpret_cast<nw4r::ef::CurveHeader*>(resource->GetEmitterTrack(i));
                        if (curve->target == CURVE_FORM_PARAMETER_0 || curve->target == CURVE_FORM_PARAMETER_4) {
                            curve->processFlags |= nw4r::ef::CurveHeader::PROCESS_STOP;
                        }
                    }
                    emitter->parameter.life = param_.emitter.emitFrames;
                    param_.isCustom = true;
                }
                break;
            case SHAPE_CIRCLE:
                if (resource->GetEmitterDesc()->GetFormType() == nw4r::ef::EMIT_FORM_SPHERE) {
                    nw4r::math::VEC3 scale(static_cast<const nw4r::math::_VEC3&>(emitter->parameter.scale));
                    emitter->parameter.formParameters[0] = param_.emitter.size / scale.x;
                    emitter->parameter.formParameters[5] = param_.emitter.size / scale.z;
                    emitter->parameter.life = param_.emitter.emitFrames;
                    param_.isCustom = true;
                }
                break;
            case SHAPE_SHOT: {
                EmitterWithParam* custom = dynamic_cast<EmitterWithParam*>(emitter);
                param_.isCustom = true;
                custom->param = param_;
                effect_.GetPtr()->callbacks.previousEmission = SetShotLife;
                break;
            }
            case SHAPE_FAN: {
                EmitterWithParam* custom = dynamic_cast<EmitterWithParam*>(emitter);
                param_.isCustom = true;
                custom->param = param_;
                effect_.GetPtr()->callbacks.previousEmission = SetFanLife;
                break;
            }
            case SHAPE_SCALED:
                emitter->parameter.scale = nw4r::math::VEC3(param_.scale, param_.scale, param_.scale);
                emitter->SetMtxDirty();
                param_.isCustom = false;
                break;
            case SHAPE_LONG_FAN:
                for (u16 i = resource->GetEmitterStartTrackCount(); i < resource->GetEmitterTrackCount(); i++) {
                    nw4r::ef::CurveHeader* curve =
                        reinterpret_cast<nw4r::ef::CurveHeader*>(resource->GetEmitterTrack(i));
                    if (curve->target == CURVE_TRANSLATION) {
                        curve->processFlags |= nw4r::ef::CurveHeader::PROCESS_STOP;
                    }
                }
                if (emitter->parameter.life < param_.emitter.emitFrames) {
                    emitter->parameter.life = param_.emitter.emitFrames;
                }
                param_.isCustom = true;
                break;
            }
        }
    }
    return true;
}

namespace {

void SetShotLife(nw4r::ef::Emitter* emitter, nw4r::ef::ParticleManager*, int*, u32*,
                 float (*)[nw4r::ef::FORM_PARAMETER_COUNT], u16* life, float*, nw4r::math::MTX34*) {
    EmitterWithParam* custom = dynamic_cast<EmitterWithParam*>(emitter);
    if (custom != NULL && custom->param.isCustom) {
        *life = custom->param.emitter.lifeFrames;
    }
}

void SetFanLife(nw4r::ef::Emitter* emitter, nw4r::ef::ParticleManager*, int*, u32*,
                float (*)[nw4r::ef::FORM_PARAMETER_COUNT], u16* life, float*, nw4r::math::MTX34*) {
    EmitterWithParam* custom = dynamic_cast<EmitterWithParam*>(emitter);
    if (custom != NULL && custom->param.isCustom) {
        *life = custom->param.emitter.lifeFrames;
    }
}

inline nw4r::math::MTX34 MakeTranslation(const nw4r::math::VEC3& translation) {
    return nw4r::math::MTX34(1.0f, 0.0f, 0.0f, translation.x, 0.0f, 1.0f, 0.0f, translation.y, 0.0f, 0.0f, 1.0f,
                             translation.z);
}

inline nw4r::math::MTX34 MakeRotationY(float angle) {
    float sin;
    float cos;
    nw4r::math::SinCosDeg(&sin, &cos, angle);
    return nw4r::math::MTX34(cos, 0.0f, sin, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, -sin, 0.0f, cos, 0.0f);
}

inline nw4r::math::MTX34 Multiply(const nw4r::math::MTX34& a, const nw4r::math::MTX34& b) {
    nw4r::math::MTX34 result;
    nw4r::math::MTX34Mult(&result, &a, &b);
    return result;
}

} // namespace

float GetRandomAngle() {
    return Random::GetFloat(0.0f, 360.0f);
}

bool CEffect::Create(BWorld* world, const EffectParam& param, const nw4r::math::VEC3& position, float angle) {
    position_ = position;
    flags_ |= FLAG_HAS_MTX;
    SetAngle(angle);
    return Create(world, param);
}

bool CEffect::Create(BWorld* world, const EffectParam& param, BWorldObj* object) {
    if (object != NULL) {
        object_ = object->shared_from_this();
    }
    flags_ |= FLAG_HAS_MTX;
    SetAngle(GetRandomAngle());
    return Create(world, param);
}

bool CEffect::Create(BWorld* world, const EffectParam& param, BWorldObj* object, float angle) {
    if (object != NULL) {
        object_ = object->shared_from_this();
    }
    flags_ |= FLAG_HAS_MTX;
    SetAngle(angle);
    return Create(world, param);
}

bool CEffect::CreateWithObjectAngle(BWorld* world, const EffectParam& param, BWorldObj* object, float angle) {
    if (object != NULL) {
        object_ = object->shared_from_this();
    }
    flags_ |= FLAG_HAS_MTX | FLAG_USES_OBJECT_ANGLE;
    SetAngle(angle);
    return Create(world, param);
}

bool CEffect::Create(BWorld* world, const EffectParam& param, BWorldObj* object, BWorldObj* target) {
    if (object != NULL) {
        object_ = object->shared_from_this();
    }
    if (target != NULL) {
        target_ = target->shared_from_this();
    }
    return Create(world, param);
}

CEffect::~CEffect() {
    Finish(FALSE);
}

void CEffect::Finish(BOOL now) {
    if (flags_ & FLAG_FINISHED) {
        return;
    }

    if (effect_.IsAlive()) {
        nw4r::ef::Effect* effect = effect_.GetPtr();
        if (now == TRUE) {
            effect->RetireParticleAll();
        }
        // These ones have emitters that wait for the end of the way
        if (!param_.isCustom || (param_.info->shape != SHAPE_SHOT && param_.info->shape != SHAPE_FAN)) {
            effect->RetireEmitterAll();
        }
        nw4r::ef::EffectSystem::GetInstance()->RetireEffect(effect);
    }

    effect_ = nw4r::ef::Handle<nw4r::ef::Effect>();
    flags_ |= FLAG_FINISHED;
}

void CEffect::Calc() {}

void CEffect::CalcMtx() {
    if (!effect_.IsAlive()) {
        Finish(FALSE);
        return;
    }

    float angle = 0.0f;
    if (std::tr1::shared_ptr<BWorldObj> object = LockInWorld(object_)) {
        BModelObj* modelObject = DynamicCast<BModelObj>(object.get());
        if (modelObject != NULL && modelObject->GetModel()) {
            nw4r::g3d::ScnMdlSimple* model = modelObject->GetModel()->GetSceneObject();
            u32 nodeID = 0xFFFFFFFF;
            if (param_.info->nodeName != NULL) {
                nw4r::g3d::ResNode node = model->GetResMdl().GetResNode(param_.info->nodeName);
                if (node.IsValid()) {
                    nodeID = node.GetID();
                }
            }

            if (nodeID == 0xFFFFFFFF) {
                nw4r::math::MTX34 mtx;
                model->GetScnMtxPos(&mtx, nw4r::g3d::ScnObj::MTX_WORLD, 0);
                nw4r::math::VEC3 position(0.0f, modelObject->GetSize().y, 0.0f);
                nw4r::math::VEC3Transform(&position, &mtx, &position);
                position_ = position;
            } else {
                nw4r::math::MTX34 mtx;
                model->GetScnMtxPos(&mtx, nw4r::g3d::ScnObj::MTX_WORLD, nodeID);
                position_ = nw4r::math::VEC3(mtx.m[0][3], mtx.m[1][3], mtx.m[2][3]);
            }
        } else {
            position_ = object->GetCurrentPosition();
        }

        effect_.GetPtr()->SetFlagDisableDraw(!object->IsVisible());
        angle = object->GetRotation();
    } else {
        if (flags_ & FLAG_HAS_OBJECT) {
            Finish(FALSE);
            return;
        }
        effect_.GetPtr()->SetFlagDisableDraw(false);
    }

    if (flags_ & FLAG_HAS_MTX) {
        if (flags_ & FLAG_USES_OBJECT_ANGLE) {
            effect_.GetPtr()->SetRootMtx(Multiply(Multiply(MakeTranslation(position_), MakeRotationY(angle)), mtx_));
        } else {
            effect_.GetPtr()->SetRootMtx(Multiply(MakeTranslation(position_), mtx_));
        }
    } else {
        if (std::tr1::shared_ptr<BWorldObj> target = LockInWorld(target_)) {
            BModelObj* modelObject = DynamicCast<BModelObj>(target.get());
            if (modelObject != NULL && modelObject->GetModel()) {
                u32 nodeID = 0xFFFFFFFF;
                nw4r::g3d::ScnMdlSimple* model = modelObject->GetModel()->GetSceneObject();
                if (param_.info->targetNodeName != NULL) {
                    nw4r::g3d::ResNode node = model->GetResMdl().GetResNode(param_.info->targetNodeName);
                    if (node.IsValid()) {
                        nodeID = node.GetID();
                    }
                }

                if (nodeID == 0xFFFFFFFF) {
                    nw4r::math::MTX34 mtx;
                    model->GetScnMtxPos(&mtx, nw4r::g3d::ScnObj::MTX_WORLD, 0);
                    nw4r::math::VEC3 position(0.0f, modelObject->GetSize().y, 0.0f);
                    nw4r::math::VEC3Transform(&position, &mtx, &position);
                    targetPosition_ = position;
                } else {
                    nw4r::math::MTX34 mtx;
                    model->GetScnMtxPos(&mtx, nw4r::g3d::ScnObj::MTX_WORLD, nodeID);
                    targetPosition_ = nw4r::math::VEC3(mtx.m[0][3], mtx.m[1][3], mtx.m[2][3]);
                }
            } else {
                targetPosition_ = target->GetCurrentPosition();
            }
        } else if (flags_ & FLAG_HAS_TARGET) {
            Finish(FALSE);
            return;
        }

        // The Z axis points to the target
        nw4r::math::VEC3 front = targetPosition_ - position_;
        float lengthSquared = front.LenSq();
        if (lengthSquared < 0.0001f) {
            mtx_ = nw4r::math::MTX34(1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
        } else {
            front = front * nw4r::math::FrSqrt(lengthSquared);
            nw4r::math::VEC3 side = Cross(nw4r::math::VEC3(0.0f, 1.0f, 0.0f), front);
            lengthSquared = side.LenSq();
            if (0.0001f < lengthSquared) {
                side = side * nw4r::math::FrSqrt(lengthSquared);
                nw4r::math::VEC3 up = Cross(front, side);
                mtx_ = nw4r::math::MTX34(side.x, up.x, front.x, 0.0f, side.y, up.y, front.y, 0.0f, side.z, up.z,
                                         front.z, 0.0f);
            } else {
                mtx_ = nw4r::math::MTX34(1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f);
            }
        }
        effect_.GetPtr()->SetRootMtx(Multiply(MakeTranslation(position_), mtx_));
    }

    if (!param_.isCustom) {
        return;
    }

    switch (param_.info->shape) {
    case SHAPE_LINE: {
        nw4r::ef::Emitter* emitter = effect_.GetPtr()->GetFirstEmitter();
        if (emitter == NULL) {
            param_.isCustom = false;
            break;
        }

        // Grows until the end
        u32 tick = emitter->tick;
        if (param_.emitter.lifeFrames <= tick) {
            emitter->parameter.formParameters[0] = emitter->parameter.formParameters[4] = param_.emitter.size;
        } else {
            float size = static_cast<float>(tick) / param_.emitter.lifeFrames;
            size = size * param_.emitter.size;
            emitter->parameter.formParameters[0] = emitter->parameter.formParameters[4] = size;
        }
        break;
    }
    case SHAPE_LONG_FAN: {
        nw4r::ef::Emitter* emitter = effect_.GetPtr()->GetFirstEmitter();
        if (emitter == NULL) {
            param_.isCustom = false;
            break;
        }

        float length = param_.emitter.size * param_.emitter.lifeFrames;
        u32 index = emitter->tick % 10;
        float sin;
        float cos;
        nw4r::math::SinCosRad(&sin, &cos, param_.emitter.spread * sLongFanOffsets[index].x);
        emitter->parameter.translation.x = (GetID() & 1) ? sin * length : -sin * length;
        emitter->parameter.translation.y = sLongFanOffsets[index].y;
        emitter->parameter.translation.z = cos * length + (sLongFanOffsets[index].z - 1.0f);
        emitter->SetMtxDirty();
        break;
    }
    }
}
