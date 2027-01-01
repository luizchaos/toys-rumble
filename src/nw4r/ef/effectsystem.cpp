#include <stddef.h>

#include "nw4r/ef.h"
#include "revolution/os/OSBoot.h"

inline void* operator new[](size_t, void* memory) {
    return memory;
}

namespace {

const char* sVersion = "<< NW4R    - EF \tfinal   build: Sep 24 2009 16:53:09 (0x4302_151) >>";

} // namespace

namespace nw4r {
namespace ef {

static DrawOrder sDrawOrder;
static DrawStrategyBuilder sDrawStrategyBuilder;
static EmitFormBuilder sEmitFormBuilder;

DrawInfo EffectSystem::mSortEffectOperatorZDrawInfo;
s32 EffectSystem::mDisplayVersion;
EffectSystem EffectSystem::instance;

EffectSystem::EffectSystem() {
    if (mDisplayVersion == 0) {
        mDisplayVersion = 1;
        OSRegisterVersion(sVersion);
    }
    memoryManager_ = NULL;
    groupCount = 0;
    temporaryEmitter = NULL;
    canFlushVertices = false;
}

EffectSystem::~EffectSystem() {
    for (u32 i = 0; i < groupCount; i++) {
        RetireEffectAll(i);
    }
}

EffectSystem* EffectSystem::GetInstance() {
    return &instance;
}

bool EffectSystem::Initialize(u32 groupCount) {
    this->groupCount = groupCount;
    activityLists =
        new (memoryManager_->AllocHeap(this->groupCount * sizeof(ActivityList) + 32)) ActivityList[this->groupCount];
    for (int i = 0; i < this->groupCount; i++) {
        activityLists[i].SetOffset(offsetof(Effect, activityLink));
        activityLists[i].Initialize();
    }

    random.Srand(0);
    drawOrder = &sDrawOrder;
    drawStrategyBuilder = &sDrawStrategyBuilder;
    emitFormBuilder = &sEmitFormBuilder;
    return true;
}

bool EffectSystem::Closing(Effect* effect) {
    activityLists[effect->group].ToClosing(effect);
    effect->lifeStatus = ReferencedObject::LIFE_CLOSING;
    return true;
}

Effect* EffectSystem::CreateEffect(const char* name, u32 group, u16 remainingCalcs) {
    EmitterResource* resource = Resource::GetInstance()->_FindEmitter(name, NULL);
    return CreateEffect(resource, group, remainingCalcs);
}

Effect* EffectSystem::CreateEffect(EmitterResource* resource, u32 group, u16 remainingCalcs) {
    if (resource == NULL) {
        return NULL;
    }
    if (!(resource->GetEmitterDesc()->commonFlags & EmitterDesc::RELOCATED)) {
        return NULL;
    }

    Effect* effect = GetMemoryManager()->AllocEffect();
    if (effect == NULL) {
        return NULL;
    }
    if (!effect->Initialize(this, resource, remainingCalcs)) {
        GetMemoryManager()->FreeEffect(effect);
        return NULL;
    }

    effect->group = group;
    activityLists[group].ToActive(effect);
    effect->lifeStatus = ReferencedObject::LIFE_ACTIVE;
    activityLists[group].ToWait(effect);
    effect->lifeStatus = ReferencedObject::LIFE_WAIT;
    return effect;
}

u32 EffectSystem::RetireEffect(Effect* effect) {
    if (effect->lifeStatus != ReferencedObject::LIFE_ACTIVE) {
        return 0;
    }
    activityLists[effect->group].ToWait(effect);
    effect->Destroy();
    return 1;
}

u32 EffectSystem::RetireEffectAll(u32 group) {
    u32 result = 0;
    void* effects[MAX_OBJECTS];
    u16 count = UtlistToArray(&activityLists[group].active, effects, UtlistSize(&activityLists[group].active));
    for (u16 i = 0; i < count; i++) {
        Effect* effect = static_cast<Effect*>(effects[i]);
        if (effect->lifeStatus == ReferencedObject::LIFE_ACTIVE) {
            result += RetireEffect(effect);
        }
    }
    return result;
}

u32 EffectSystem::RetireEmitterAll(u32 group) {
    u32 result = 0;
    void* effects[MAX_OBJECTS];
    u16 count = UtlistToArray(&activityLists[group].active, effects, UtlistSize(&activityLists[group].active));
    for (u16 i = 0; i < count; i++) {
        Effect* effect = static_cast<Effect*>(effects[i]);
        result += effect->RetireEmitterAll();
    }
    return result;
}

u32 EffectSystem::RetireParticleAll(u32 group) {
    u32 result = 0;
    void* effects[MAX_OBJECTS];
    u16 count = UtlistToArray(&activityLists[group].active, effects, UtlistSize(&activityLists[group].active));
    for (u16 i = 0; i < count; i++) {
        Effect* effect = static_cast<Effect*>(effects[i]);
        result += effect->RetireParticleAll();
    }
    return result;
}

void EffectSystem::Calc(u32 group, u32 flags) {
    void* effects[MAX_OBJECTS];
    u16 count = UtlistToArray(&activityLists[group].active, effects, UtlistSize(&activityLists[group].active));
    for (u16 i = 0; i < count; i++) {
        Effect* effect = static_cast<Effect*>(effects[i]);
        effect->Calc(flags);
    }
    memoryManager_->GarbageCollection();
}

void EffectSystem::Draw(const DrawInfo& info, u32 group) {
    Effect* effect = NULL;
    while ((effect = static_cast<Effect*>(ut::List_GetNext(&activityLists[group].active, effect))) != NULL) {
        effect->Draw(info);
    }
}

void EffectSystem::SetProcessCamera(const math::VEC3& position, const math::MTX34& mtx, float near, float far) {
    cameraPosition = position;
    PSMTXCopy(mtx, cameraMtx);
    cameraNear = near;
    cameraFar = far;
}

} // namespace ef
} // namespace nw4r
