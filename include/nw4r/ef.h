#ifndef NW4R_EF_H
#define NW4R_EF_H

#include "nw4r/ef_base.h"
#include "nw4r/ef_draw.h"
#include "nw4r/ef_effect.h"
#include "nw4r/ef_emitform.h"
#include "nw4r/ef_res.h"

// The library that draws particles

namespace nw4r {
namespace ef {

// Who gives the memory for the objects
class MemoryManagerBase {
public:
    MemoryManagerBase() {}
    virtual ~MemoryManagerBase() {}

    virtual void GarbageCollection() = 0;

    virtual Effect* AllocEffect() = 0;
    virtual void FreeEffect(void* object) = 0;
    virtual u32 GetNumAllocEffect() const = 0;
    virtual u32 GetNumActiveEffect() const = 0;
    virtual u32 GetNumFreeEffect() const = 0;

    virtual Emitter* AllocEmitter() = 0;
    virtual void FreeEmitter(void* object) = 0;
    virtual u32 GetNumAllocEmitter() const = 0;
    virtual u32 GetNumActiveEmitter() const = 0;
    virtual u32 GetNumFreeEmitter() const = 0;

    virtual ParticleManager* AllocParticleManager() = 0;
    virtual void FreeParticleManager(void* object) = 0;
    virtual u32 GetNumAllocParticleManager() const = 0;
    virtual u32 GetNumActiveParticleManager() const = 0;
    virtual u32 GetNumFreeParticleManager() const = 0;

    virtual Particle* AllocParticle() = 0;
    virtual void FreeParticle(void* object) = 0;
    virtual u32 GetNumAllocParticle() const = 0;
    virtual u32 GetNumActiveParticle() const = 0;
    virtual u32 GetNumFreeParticle() const = 0;

    virtual void* AllocHeap(u32 size) = 0;
    virtual void FreeHeap(void* memory) = 0;
};

// What the particles want to create. It can't happen while the lists are in use.
class CreationQueue {
public:
    CreationQueue();

    void AddParticleCreation(const EmitterInheritSetting* inherit, Particle* particle, EmitterResource* resource,
                             u16 remainingCalcs, const math::VEC3* translation, const math::VEC3* extraTranslation);
    void AddEmitterCreation(const EmitterInheritSetting* inherit, Particle* particle, EmitterResource* resource,
                            u16 remainingCalcs, const math::VEC3* translation, const math::VEC3* extraTranslation);
    void Execute();

    bool IsEmpty() { return count_ == 0; }

private:
    struct Entry {
        enum Type {
            PARTICLE,
            EMITTER,
        };

        enum Flag {
            HAS_TRANSLATION = 1 << 0,
            HAS_EXTRA_TRANSLATION = 1 << 1,
        };

        u8 type;
        u8 flags;
        u16 remainingCalcs;
        EmitterInheritSetting inherit;
        Particle* particle;
        EmitterResource* resource;
        math::VEC3 translation;
        math::VEC3 extraTranslation;
    };

    int count_;
    Entry entries_[MAX_OBJECTS];
};

// Everything that the particles need. The effects are in groups, which run and draw apart.
class EffectSystem {
public:
    static EffectSystem* GetInstance();

    EffectSystem();
    ~EffectSystem();

    bool Initialize(u32 groupCount);
    bool Closing(Effect* effect);
    Effect* CreateEffect(const char* name, u32 group, u16 remainingCalcs);
    Effect* CreateEffect(EmitterResource* resource, u32 group, u16 remainingCalcs);

    // How many were destroyed
    u32 RetireEffect(Effect* effect);
    u32 RetireEffectAll(u32 group);
    u32 RetireEmitterAll(u32 group);
    u32 RetireParticleAll(u32 group);

    void Calc(u32 group, u32 flags);
    void Draw(const DrawInfo& info, u32 group);
    void SetProcessCamera(const math::VEC3& position, const math::MTX34& mtx, float near, float far);

    MemoryManagerBase* GetMemoryManager() const { return memoryManager_; }

    void SetMemoryManager(MemoryManagerBase* memoryManager, u32 count) {
        memoryManager_ = memoryManager;
        if (memoryManager != NULL) {
            Initialize(count);
        } else {
            groupCount = 0;
            activityLists = NULL;
        }
    }

private:
    MemoryManagerBase* memoryManager_;

public:
    DrawOrderBase* drawOrder;
    DrawStrategyBuilder* drawStrategyBuilder;
    EmitFormBuilder* emitFormBuilder;
    CreationQueue creationQueue;
    u32 groupCount;
    ActivityList* activityLists; // One for each group
    Random random;
    math::VEC3 cameraPosition;
    math::MTX34 cameraMtx;
    float cameraFar;
    float cameraNear;
    bool canFlushVertices;
    Emitter* temporaryEmitter;

    static s32 mDisplayVersion;
    static EffectSystem instance;
    static DrawInfo mSortEffectOperatorZDrawInfo;
};

} // namespace ef
} // namespace nw4r

#endif
