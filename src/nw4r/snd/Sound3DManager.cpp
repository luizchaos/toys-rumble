#include "nw4r/snd_sound3d.h"

namespace nw4r {
namespace snd {

Sound3DEngine sDefaultEngine;

Sound3DManager::Sound3DManager()
    : engine_(&sDefaultEngine), maxPriorityReduction_(32), panRange_(0.9f), sonicVelocity_(0.0f),
      biquadFilterType_(0) {}

u32 Sound3DManager::GetRequiredMemSize(const SoundArchive* archive) {
    u32 count = 0;
    SoundArchive::SoundArchivePlayerInfo info;
    if (archive->ReadSoundArchivePlayerInfo(&info)) {
        count += info.seqSoundCount;
        count += info.strmSoundCount;
        count += info.waveSoundCount;
    }
    return count * sizeof(Sound3DParam);
}

bool Sound3DManager::Setup(const SoundArchive*, void* memory, u32 size) {
    params_.Create(memory, size);
    return true;
}

void Sound3DManager::detail_UpdateAmbientParam(const void* arg, u32 id, int outCount,
                                               detail::SoundAmbientParam* ambientParam) {
    const Sound3DParam* param = static_cast<const Sound3DParam*>(arg);
    if (engine_ != NULL) {
        engine_->UpdateAmbientParam(this, param, id, outCount, ambientParam);
    }
}

int Sound3DManager::detail_GetAmbientPriority(const void* arg, u32 id) {
    const Sound3DParam* param = static_cast<const Sound3DParam*>(arg);
    int priority = 0;
    if (engine_ != NULL) {
        priority = engine_->GetAmbientPriority(this, param, id);
    }
    return priority;
}

int Sound3DManager::detail_GetRequiredVoiceOutCount(const void* arg, u32 id) {
    const Sound3DParam* param = static_cast<const Sound3DParam*>(arg);
    int count = 1;
    if (engine_ != NULL) {
        count = engine_->GetRequiredVoiceOutCount(this, param, id);
    }
    return count;
}

void* Sound3DManager::detail_AllocAmbientArg(u32 size) {
    if (size != sizeof(Sound3DParam)) {
        return NULL;
    }
    return params_.Alloc();
}

void Sound3DManager::detail_FreeAmbientArg(void* arg, const detail::BasicSound*) {
    params_.Free(static_cast<Sound3DParam*>(arg));
}

Sound3DParam::Sound3DParam()
    : flags(0), decayCurve(DECAY_CURVE_LOGARITHMIC), decayRatio(128), dopplerFactor(0), actorUserParam(0),
      soundUserParam(0) {}

} // namespace snd
} // namespace nw4r
