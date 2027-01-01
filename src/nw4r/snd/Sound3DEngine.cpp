#include "nw4r/snd_sound3d.h"

namespace nw4r {
namespace snd {

Sound3DEngine::Sound3DEngine() {}

void Sound3DEngine::UpdateAmbientParam(const Sound3DManager* manager, const Sound3DParam* param, u32, u32 flags,
                                       detail::SoundAmbientParam* ambientParam) {
    if (flags & UPDATE_VOLUME) {
        ambientParam->volume = 0.0f;
    }
    if (flags & UPDATE_PRIORITY) {
        ambientParam->priority = -manager->GetMaxPriorityReduction();
    }

    // With more than one listener there is no direction
    const Sound3DManager::ListenerList& listeners = manager->GetListenerList();
    if (listeners.GetSize() > 1) {
        flags &= ~(UPDATE_PAN | UPDATE_SURROUND_PAN | UPDATE_PITCH);
    }

    for (Sound3DManager::ListenerList::ConstIterator it = listeners.GetBeginIter(); it != listeners.GetEndIter();
         ++it) {
        const Sound3DListener& listener = *it;
        if (flags & (UPDATE_VOLUME | UPDATE_PRIORITY)) {
            float volume;
            int priority;
            Sound3DCalculator::CalcVolumeAndPriority(*manager, listener, *param, &volume, &priority);
            if (flags & UPDATE_VOLUME) {
                ambientParam->volume = ut::Max(volume, ambientParam->volume);
            }
            if (flags & UPDATE_PRIORITY) {
                ambientParam->priority = ut::Max(priority, ambientParam->priority);
            }
        }
        if (flags & (UPDATE_PAN | UPDATE_SURROUND_PAN)) {
            float pan;
            float surroundPan;
            Sound3DCalculator::CalcPan(*manager, listener, *param, panParam_, &pan, &surroundPan);
            if (flags & UPDATE_PAN) {
                ambientParam->pan = pan;
            }
            if (flags & UPDATE_SURROUND_PAN) {
                ambientParam->surroundPan = surroundPan;
            }
        }
        if (flags & UPDATE_PITCH) {
            float pitch;
            Sound3DCalculator::CalcPitch(*manager, listener, *param, &pitch);
            ambientParam->pitch = pitch;
        }
        if (flags & UPDATE_BIQUAD_FILTER) {
            float value;
            Sound3DCalculator::CalcBiquadFilterValue(*manager, listener, *param, &value);
            ambientParam->biquadType = manager->GetBiquadFilterType();
            ambientParam->biquadValue = ut::Min(value, ambientParam->biquadValue);
        }
    }
}

void Sound3DEngine::UpdateAmbientParam(const Sound3DManager* manager, const Sound3DParam* param, u32 id, int,
                                       detail::SoundAmbientParam* ambientParam) {
    u32 flags = UPDATE_VOLUME | UPDATE_PAN | UPDATE_SURROUND_PAN | UPDATE_PRIORITY | UPDATE_PITCH;
    if (param->flags & Sound3DParam::FLAG_NO_VOLUME) {
        flags &= ~UPDATE_VOLUME;
    }
    if (param->flags & Sound3DParam::FLAG_NO_PAN) {
        flags &= ~UPDATE_PAN;
    }
    if (param->flags & Sound3DParam::FLAG_NO_SURROUND_PAN) {
        flags &= ~UPDATE_SURROUND_PAN;
    }
    if (param->flags & Sound3DParam::FLAG_NO_PRIORITY) {
        flags &= ~UPDATE_PRIORITY;
    }
    if (param->dopplerFactor == 0) {
        flags &= ~UPDATE_PITCH;
    }
    if (param->flags & Sound3DParam::FLAG_BIQUAD_FILTER) {
        flags |= UPDATE_BIQUAD_FILTER;
    }
    UpdateAmbientParam(manager, param, id, flags, ambientParam);
}

int Sound3DEngine::GetAmbientPriority(const Sound3DManager* manager, const Sound3DParam* param, u32 id) {
    u32 flags = UPDATE_START_PRIORITY | UPDATE_PRIORITY;
    if (param->flags & Sound3DParam::FLAG_NO_PRIORITY) {
        flags &= ~UPDATE_PRIORITY;
    }
    detail::SoundAmbientParam ambientParam;
    UpdateAmbientParam(manager, param, id, flags, &ambientParam);
    return ambientParam.priority;
}

int Sound3DEngine::GetRequiredVoiceOutCount(const Sound3DManager*, const Sound3DParam*, u32) {
    return 1;
}

} // namespace snd
} // namespace nw4r
