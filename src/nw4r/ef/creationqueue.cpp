#include "nw4r/ef.h"

namespace nw4r {
namespace ef {

CreationQueue::CreationQueue() : count_(0) {}

void CreationQueue::AddParticleCreation(const EmitterInheritSetting* inherit, Particle* particle,
                                        EmitterResource* resource, u16 remainingCalcs, const math::VEC3* translation,
                                        const math::VEC3* extraTranslation) {
    if (count_ >= MAX_OBJECTS) {
        return;
    }

    entries_[count_].type = Entry::PARTICLE;
    entries_[count_].flags = 0;
    entries_[count_].remainingCalcs = remainingCalcs;
    entries_[count_].inherit = *inherit;
    entries_[count_].particle = particle;
    particle->Ref();
    entries_[count_].resource = resource;
    if (translation != NULL) {
        entries_[count_].flags |= Entry::HAS_TRANSLATION;
        entries_[count_].translation = *translation;
    }
    if (extraTranslation != NULL) {
        entries_[count_].flags |= Entry::HAS_EXTRA_TRANSLATION;
        entries_[count_].extraTranslation = *extraTranslation;
    }
    count_++;
}

void CreationQueue::AddEmitterCreation(const EmitterInheritSetting* inherit, Particle* particle,
                                       EmitterResource* resource, u16 remainingCalcs, const math::VEC3* translation,
                                       const math::VEC3* extraTranslation) {
    if (count_ >= MAX_OBJECTS) {
        return;
    }

    entries_[count_].type = Entry::EMITTER;
    entries_[count_].flags = 0;
    entries_[count_].remainingCalcs = remainingCalcs;
    entries_[count_].inherit = *inherit;
    entries_[count_].particle = particle;
    particle->Ref();
    entries_[count_].resource = resource;
    if (translation != NULL) {
        entries_[count_].flags |= Entry::HAS_TRANSLATION;
        entries_[count_].translation = *translation;
    }
    if (extraTranslation != NULL) {
        entries_[count_].flags |= Entry::HAS_EXTRA_TRANSLATION;
        entries_[count_].extraTranslation = *extraTranslation;
    }
    count_++;
}

void CreationQueue::Execute() {
    for (int i = 0; i < count_; i++) {
        Entry& entry = entries_[i];

        math::VEC3* translation = NULL;
        if (entry.flags & Entry::HAS_TRANSLATION) {
            translation = &entry.translation;
        }

        switch (entry.type) {
        case Entry::PARTICLE:
            entry.particle->manager->emitter->CreateEmitterTmp(entry.resource, &entry.inherit, entry.particle,
                                                               entry.remainingCalcs, translation);
            entry.particle->UnRef();
            break;
        case Entry::EMITTER:
            entry.particle->manager->emitter->CreateEmitter(entry.resource, &entry.inherit, entry.particle,
                                                            entry.remainingCalcs, translation);
            entry.particle->UnRef();
            break;
        }
    }
    count_ = 0;
}

} // namespace ef
} // namespace nw4r
